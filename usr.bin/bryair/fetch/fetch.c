/* SPDX-License-Identifier: 0BSD */
/* fetch: gets files from web servers */
#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <inttypes.h>
#include <limits.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "base.h"
#include "cert.h"
#include "http.h"

static struct http_want want;
static bool one, retry, mirror, resume, force, no_time, quiet, keep, only_size, link_it,
    has_size, tty;
static int loud, pause_s = 1;
static uint64_t need_size;
static const char *newer, *output;
static volatile sig_atomic_t asked, stop;

static void
on_signal(int s)
{
	if (s == SIGINT || s == SIGTERM)
		stop = s;
	else
		asked = 1;
}

/* ---- How far it is ---- */

struct progress {
	const char *name;
	uint64_t from, now, size;	/* size is 0 if it's not known */
	int64_t start, last;
};

static const char *
amount(double n, char buf[16])
{
	static const char *const units[] = { "B", "kB", "MB", "GB", "TB" };
	int i = 0;

	for (; n >= 1000 && i < 4; i++)
		n /= 1000;
	snprintf(buf, 16, i == 0 || n >= 100 ? "%.0f %s" : "%.1f %s", n, units[i]);
	return buf;
}

static void
show(struct progress *p, bool end)
{
	char size[16], speed[16], line[200];
	int64_t now = now_ms(), took = now - p->start;
	double rate = took > 0 ? (double)(p->now - p->from) * 1000 / (double)took : 0;
	struct winsize w;
	int width = 80, left, n;

	if (!end && !asked && (!tty || quiet || now - p->last < 250))
		return;
	p->last = now;
	if (ioctl(STDERR_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col >= 40)
		width = w.ws_col;
	n = snprintf(line, sizeof(line), "%8s  %8s/s", amount((double)p->now, size),
	    amount(rate, speed));
	if (!end && p->size > 0) {
		n += snprintf(line + n, sizeof(line) - (size_t)n, "  %3d%%",
		    (int)(p->now * 100 / p->size));
		if (rate > 0 && p->size >= p->now) {
			left = (int)((double)(p->size - p->now) / rate);
			if (left < 360000)
				n += snprintf(line + n, sizeof(line) - (size_t)n,
				    "  %02d:%02d left", left / 60, left % 60);
		}
	}
	fprintf(stderr, "%s%-*.*s %s%s", tty ? "\r\033[K" : "", width - n - 2 > 40 ? 40 :
	    width - n - 2, width - n - 2, p->name, line, tty && !end && !asked ? "" :
	    "\n");
	asked = 0;
}

/* ---- One file ---- */

enum result { GOOD, BAD, AGAIN };

static void __attribute__((format(printf, 1, 2)))
say(const char *fmt, ...)
{
	va_list ap;

	if (loud < 1)
		return;
	va_start(ap, fmt);
	vfprintf(stderr, fmt, ap);
	va_end(ap);
	fputc('\n', stderr);
}

static bool
put(int fd, const char *p, size_t n)
{
	ssize_t did;

	for (; n > 0; p += did, n -= (size_t)did)
		if ((did = write(fd, p, n)) < 0) {
			if (errno != EINTR)
				return false;
			did = 0;
		}
	return true;
}

/* What the file is called here, from the last part of its address */
static char *
name_for(const char *url, const char *path, size_t n)
{
	size_t from = 0, i;
	char *name, *at;
	struct stat st;

	if (output && strcmp(output, "-") && (stat(output, &st) < 0 ||
	    !S_ISDIR(st.st_mode)))
		return xstrdup(output);
	if (output && !strcmp(output, "-"))
		return xstrdup("/dev/stdout");
	n = strcspn(path, "?#") < n ? strcspn(path, "?#") : n;
	for (i = 0; i < n; i++)
		if (path[i] == '/')
			from = i + 1;
	name = url_unescape(path + from, n - from, NULL);
	for (at = name; *at; at++)
		if (*at == '/' || (unsigned char)*at < ' ')
			*at = '_';
	if (!*name || !strcmp(name, ".") || !strcmp(name, "..")) {
		free(name);
		name = xstrdup("fetch.out");
		if (!output && loud >= 0 && !quiet)
			warnx("%s has no name for the file, so it's fetch.out", url);
	}
	if (output) {
		at = xprintf("%s/%s", output, name);
		free(name);
		name = at;
	}
	return name;
}

static enum result
finish(int fd, const char *name, int64_t when, struct progress *p, bool usual)
{
	struct timeval t[2];

	if (usual && !no_time && when > 0) {
		t[0].tv_sec = t[1].tv_sec = (time_t)when;
		t[0].tv_usec = t[1].tv_usec = 0;
		if (futimes(fd, t) < 0)
			warn("%s", name);
	}
	if (close(fd) < 0) {
		warn("%s", name);
		return BAD;
	}
	if (!quiet)
		show(p, true);
	return GOOD;
}

static enum result
from_disk(const char *url, const char *path)
{
	char *file = url_unescape(path, strlen(path), NULL), *name, buf[65536];
	struct progress p = { .start = now_ms() };
	struct stat st, to;
	int in, out;
	ssize_t n;

	if ((in = open(file, O_RDONLY)) < 0 || fstat(in, &st) < 0) {
		warn("%s", file);
		return BAD;
	}
	if (only_size) {
		printf("%jd\n", (intmax_t)st.st_size);
		close(in);
		return GOOD;
	}
	name = name_for(url, path, strlen(path));
	if (stat(name, &to) == 0 && to.st_dev == st.st_dev && to.st_ino == st.st_ino) {
		warnx("%s is the same file", name);
		return BAD;
	}
	if (link_it) {
		close(in);
		if (symlink(file, name) < 0) {
			warn("%s", name);
			return BAD;
		}
		return GOOD;
	}
	if ((out = open(name, O_WRONLY | O_CREAT | O_TRUNC, 0666)) < 0) {
		warn("%s", name);
		return BAD;
	}
	p.name = name;
	while ((n = read(in, buf, sizeof(buf))) > 0 && put(out, buf, (size_t)n))
		p.now += (uint64_t)n;
	if (n != 0) {
		warn("%s", name);
		return BAD;
	}
	close(in);
	return finish(out, name, st.st_mtime, &p, S_ISREG(st.st_mode));
}

static enum result
get(const char *url)
{
	static char buf[65536];
	struct http_want w = want;
	struct http_info info;
	struct progress p = { .start = now_ms() };
	struct stat st, other;
	struct http *h;
	struct url u;
	const char *why;
	char *name, *full;
	bool there, usual, made;
	ssize_t n = 0;
	int fd, err_;

	if (starts(url, "file:")) {
		url += 5;
		return from_disk(url, url + (starts(url, "//localhost/") ? 11 :
		    !strncmp(url, "//", 2) ? 2 : 0));
	}
	if (starts(url, "ftp:") || starts(url, "ftps:")) {
		warnx("%s: this only knows http, https and file", url);
		return BAD;
	}
	full = strstr(url, "://") ? xstrdup(url) : xprintf("http://%s", url);
	if (!url_split(full, &u) || !*u.host) {
		warnx("%s: that address makes no sense", url);
		free(full);
		return BAD;
	}
	name = name_for(url, u.path, u.path_len);
	there = stat(name, &st) == 0;
	usual = !there || S_ISREG(st.st_mode);
	if (newer) {
		if (stat(newer, &other) == 0)
			w.since = other.st_mtime;
		else
			warn("%s", newer);
	}
	if (only_size || (mirror && there && usual)) {
		w.head = true;
		say("asking about %s", full);
		if (!(h = http_ask(full, &w, &info, &why)))
			goto failed;
		http_close(h);
		if (only_size) {
			if (info.sized)
				printf("%ju\n", (uintmax_t)info.size);
			else
				printf("Unknown\n");
			goto good;
		}
		if (info.status == 304 || (info.sized && info.size ==
		    (uint64_t)st.st_size && info.time == st.st_mtime)) {
			say("%s is the same as there", name);
			goto good;
		}
		w.head = false;
	}
	if (resume && there && usual)
		w.offset = (uint64_t)st.st_size;
	say("asking for %s", full);
	h = http_ask(full, &w, &info, &why);
	if (w.offset > 0 && ((!h && info.status == 416) || (h && !force && info.time != 0 &&
	    info.time != st.st_mtime && !no_time))) {
		/* All of it is here, or it's another one by now. */
		if (!h && info.sized && info.size == (uint64_t)st.st_size && (force ||
		    info.time == 0 || info.time == st.st_mtime))
			goto good;
		say("starting over");
		http_close(h);
		w.offset = 0;
		h = http_ask(full, &w, &info, &why);
	}
	if (!h)
		goto failed;
	if (info.status == 304) {
		say("it isn't newer");
		http_close(h);
		goto good;
	}
	if (has_size && info.sized && info.size != need_size) {
		warnx("%s: size mismatch: expected %ju, actual %ju", url,
		    (uintmax_t)need_size, (uintmax_t)info.size);
		http_close(h);
		goto bad;
	}
	made = !there;
	if ((fd = open(name, O_WRONLY | O_CREAT | (w.offset > 0 ? O_APPEND : O_TRUNC),
	    0666)) < 0) {
		warn("%s", name);
		http_close(h);
		goto bad;
	}
	if (loud > 0)
		fprintf(stderr, "%s: %s%ju bytes\n", name, info.sized ? "" : "maybe ",
		    (uintmax_t)info.size);
	p.name = name;
	p.from = p.now = w.offset;
	p.size = info.sized ? info.size : 0;
	while (!stop && (n = http_read(h, buf, sizeof(buf))) > 0) {
		if (!put(fd, buf, (size_t)n)) {
			err_ = errno;
			if (tty && !quiet)
				fputs("\r\033[K", stderr);
			errno = err_;
			warn("%s", name);
			http_close(h);
			close(fd);
			goto drop;
		}
		p.now += (uint64_t)n;
		show(&p, false);
	}
	http_close(h);
	if (stop || n < 0) {
		if (tty && !quiet)
			fputs("\r\033[K", stderr);
		warnx("%s: %s", url, stop ? "stopped" : "the connection broke");
		close(fd);
drop:
		/* What's there of it would only look like the file. */
		if (usual && !keep && !resume && (made || w.offset == 0))
			unlink(name);
		if (stop) {
			signal(stop, SIG_DFL);
			raise(stop);
		}
		free(name);
		free(full);
		return AGAIN;
	}
	free(full);
	{
		enum result r = finish(fd, name, info.time, &p, usual);

		free(name);
		return r;
	}
good:
	free(name);
	free(full);
	return GOOD;
failed:
	if (info.status >= 400 || (info.status >= 300 && w.stay))
		warnx("%s: %s", url, info.status == 404 || info.status == 410 ?
		    "Not Found" : info.status == 403 ? "Forbidden" : info.status == 401 ?
		    "Unauthorized" : info.status >= 500 ?
		    "the server has trouble" : why);
	else
		warnx("%s: %s", url, why);
	free(name);
	free(full);
	return info.status == 0 || info.status >= 500 ? AGAIN : BAD;
bad:
	free(name);
	free(full);
	return BAD;
}

/* ---- What's wanted ---- */

static void
trust(const char *path)
{
	struct buf b = { 0 };
	char part[4096];
	FILE *f = fopen(path, "r");
	size_t n;

	if (!f)
		err(1, "%s", path);
	while ((n = fread(part, 1, sizeof(part), f)) > 0)
		buf_add(&b, part, n);
	fclose(f);
	if (b.n == 0 || cert_trust(b.p, b.n) == 0)
		errx(1, "%s has no certificate in it", path);
	buf_free(&b);
}

static uint64_t
number(const char *s, uint64_t most, const char *what)
{
	char *end;
	uintmax_t v;

	errno = 0;
	v = strtoumax(s, &end, 10);
	if (errno || end == s || *end || *s == '-' || v > most)
		errx(1, "%s: that's no %s", s, what);
	return v;
}

static void __attribute__((noreturn))
usage(void)
{
	fprintf(stderr, "usage: fetch [-146AadFlmnqRrsv] [-i file] [-o file] [-S bytes]\n"
	    "             [-T seconds] [-w seconds] [--ca-cert=file] [--referer=URL]\n"
	    "             [--user-agent=text] URL ...\n");
	exit(1);
}

enum { CA_CERT = 256, REFERER, AGENT, NO_PROXY, FTP_ONLY, WITH_FTP, NEVER, OLD_TLS };

static const struct option longs[] = {
	{ "one-file", 0, NULL, '1' },
	{ "ipv4-only", 0, NULL, '4' },
	{ "ipv6-only", 0, NULL, '6' },
	{ "no-redirect", 0, NULL, 'A' },
	{ "retry", 0, NULL, 'a' },
	{ "buffer-size", 1, NULL, 'B' },
	{ "ca-cert", 1, NULL, CA_CERT },
	{ "direct", 0, NULL, 'd' },
	{ "force-restart", 0, NULL, 'F' },
	{ "if-modified-since", 1, NULL, 'i' },
	{ "symlink", 0, NULL, 'l' },
	{ "mirror", 0, NULL, 'm' },
	{ "no-mtime", 0, NULL, 'n' },
	{ "no-proxy", 1, NULL, NO_PROXY },
	{ "no-sslv3", 0, NULL, OLD_TLS },
	{ "no-tlsv1", 0, NULL, OLD_TLS },
	{ "output", 1, NULL, 'o' },
	{ "referer", 1, NULL, REFERER },
	{ "quiet", 0, NULL, 'q' },
	{ "keep-output", 0, NULL, 'R' },
	{ "restart", 0, NULL, 'r' },
	{ "require-size", 1, NULL, 'S' },
	{ "print-size", 0, NULL, 's' },
	{ "timeout", 1, NULL, 'T' },
	{ "user-agent", 1, NULL, AGENT },
	{ "verbose", 0, NULL, 'v' },
	{ "retry-delay", 1, NULL, 'w' },
	/* About FTP, which isn't here */
	{ "netrc", 1, NULL, WITH_FTP },
	{ "no-passive", 0, NULL, FTP_ONLY },
	{ "passive", 0, NULL, 'p' },
	{ "passive-portrange-default", 0, NULL, 'U' },
	/* It says so, instead of doing something else than was asked for. */
	{ "bind-address", 1, NULL, NEVER },
	{ "ca-path", 1, NULL, NEVER },
	{ "cert", 1, NULL, NEVER },
	{ "crl", 1, NULL, NEVER },
	{ "key", 1, NULL, NEVER },
	{ "no-verify-hostname", 0, NULL, NEVER },
	{ "no-verify-peer", 0, NULL, NEVER },
	{ NULL, 0, NULL, 0 }
};

int
main(int argc, char **argv)
{
	struct sigaction sa = { .sa_handler = on_signal };
	const char *s;
	int c, at = 0, status = 0;
	enum result r;

	want.agent = getenv("HTTP_USER_AGENT");
	want.from = getenv("HTTP_REFERER");
	if ((s = getenv("HTTP_TIMEOUT")) && *s)
		want.wait = (int)number(s, 1000000, "time");
	if ((s = getenv("SSL_CA_CERT_FILE")) && *s)
		trust(s);
	while ((c = getopt_long(argc, argv, "146AaB:dFi:lMmN:no:PpqRrS:sT:Uvw:", longs,
	    &at)) != -1)
		switch (c) {
		case '1': one = true; break;
		case '4': want.family = AF_INET; break;
		case '6': want.family = AF_INET6; break;
		case 'A': want.stay = true; break;
		case 'a': retry = true; break;
		case 'd': want.direct = true; break;
		case 'F': force = resume = true; break;
		case 'i': newer = optarg; break;
		case 'l': link_it = true; break;
		case 'M': case 'm': mirror = true; break;
		case 'n': no_time = true; break;
		case 'o': output = optarg; break;
		case 'q': quiet = true; break;
		case 'R': keep = true; break;
		case 'r': resume = true; break;
		case 'S':
			need_size = number(optarg, INT64_MAX, "size");
			has_size = true;
			break;
		case 's': only_size = true; break;
		case 'T': want.wait = (int)number(optarg, 1000000, "time"); break;
		case 'v': loud++; break;
		case 'w': pause_s = (int)number(optarg, 1000000, "time"); break;
		case 'B': case 'N': case 'P': case 'p': case 'U':
		case FTP_ONLY: case WITH_FTP: case OLD_TLS:
			break;			/* It makes no difference here. */
		case CA_CERT: trust(optarg); break;
		case REFERER: want.from = optarg; break;
		case AGENT: want.agent = optarg; break;
		case NO_PROXY: setenv("no_proxy", optarg, 1); break;
		case NEVER:
			errx(1, "--%s isn't supported", longs[at].name);
		default:
			usage();
		}
	argc -= optind;
	argv += optind;
	if (argc == 0 || (mirror && resume))
		usage();
	tty = isatty(STDERR_FILENO) && loud == 0;
	sigemptyset(&sa.sa_mask);
#ifdef SIGINFO
	sigaction(SIGINFO, &sa, NULL);
#endif
	sigaction(SIGUSR1, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);
	sigaction(SIGTERM, &sa, NULL);

	for (; argc > 0; argc--, argv++) {
		while ((r = get(*argv)) == AGAIN && retry) {
			warnx("trying again in %d seconds", pause_s);
			sleep((unsigned)pause_s);
			if (stop)
				return 1;
		}
		if (r == GOOD && one)
			return 0;
		if (r != GOOD)
			status = 1;
	}
	return fflush(stdout) ? 1 : status;
}
