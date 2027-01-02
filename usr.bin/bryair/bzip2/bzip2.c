/* SPDX-License-Identifier: 0BSD */
/* bzip2, bunzip2, bzcat and bzip2recover */
#include <sys/param.h>
#include <sys/stat.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <getopt.h>
#include <signal.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <bzlib.h>

enum { PACK, UNPACK, TEST };

static struct {
	int mode, level, loud;
	bool out, force, keep, quiet;
} opt = { .level = 9 };

static int status;
static char making[MAXPATHLEN];	/* A file that isn't complete yet */

static const struct { const char *from, *to; } endings[] = {
	{ ".bz2", "" }, { ".bz", "" }, { ".tbz2", ".tar" }, { ".tbz", ".tar" }
};

static void
worse(int how)
{
	if (how > status)
		status = how;
}

static void
stopped(int sig)
{
	if (*making)
		(void)unlink(making);
	(void)signal(sig, SIG_DFL);
	(void)raise(sig);
}

static bool
write_all(int fd, const char *p, size_t n)
{
	while (n) {
		ssize_t k = write(fd, p, n);

		if (k < 0 && errno == EINTR)
			continue;
		if (k < 0)
			return false;
		p += k;
		n -= (size_t)k;
	}
	return true;
}

static ssize_t
read_some(int fd, char *p, size_t n)
{
	ssize_t k;

	while ((k = read(fd, p, n)) < 0 && errno == EINTR)
		;
	return k;
}

static char in_buf[65536], out_buf[65536];

static uint64_t
number(unsigned hi, unsigned lo)
{
	return (uint64_t)hi << 32 | lo;
}

static void
tell(uint64_t in, uint64_t out)
{
	if (!in || !out)
		fprintf(stderr, " no data compressed.\n");
	else
		fprintf(stderr, "%6.3f:1, %6.3f bits/byte, %5.2f%% saved, "
		    "%ju in, %ju out.\n", (double)in / (double)out,
		    (double)out * 8 / (double)in,
		    100 * (1 - (double)out / (double)in), (uintmax_t)in,
		    (uintmax_t)out);
}

/* These return what the exit status should be. */
static int
pack(int in, int out, const char *name)
{
	bz_stream s = { 0 };
	bool end = false;
	int e;

	if (BZ2_bzCompressInit(&s, opt.level, 0, 0) != BZ_OK)
		errx(1, "there isn't enough memory");
	do {
		if (!s.avail_in && !end) {
			ssize_t n = read_some(in, in_buf, sizeof(in_buf));

			if (n < 0) {
				warn("%s", name);
				(void)BZ2_bzCompressEnd(&s);
				return 1;
			}
			end = n == 0;
			s.next_in = in_buf;
			s.avail_in = (unsigned)n;
		}
		s.next_out = out_buf;
		s.avail_out = sizeof(out_buf);
		e = BZ2_bzCompress(&s, end ? BZ_FINISH : BZ_RUN);
		if (e < 0)
			errx(3, "%s: it failed (%d)", name, e);
		if (!write_all(out, out_buf, sizeof(out_buf) - s.avail_out)) {
			warn("can't write");
			(void)BZ2_bzCompressEnd(&s);
			return 1;
		}
	} while (e != BZ_STREAM_END);
	if (opt.loud)
		tell(number(s.total_in_hi32, s.total_in_lo32),
		    number(s.total_out_hi32, s.total_out_lo32));
	(void)BZ2_bzCompressEnd(&s);
	return 0;
}

/* A file can be several ones after another. */
static int
unpack(int in, int out, const char *name)
{
	bz_stream s;
	size_t n = 0, at = 0;
	bool first = true, end = false;

	for (;; first = false) {
		int e = BZ_OK;

		/* Is there another one? */
		while (!end && n - at < 4) {
			ssize_t k;

			memmove(in_buf, in_buf + at, n - at);
			n -= at;
			at = 0;
			k = read_some(in, in_buf + n, sizeof(in_buf) - n);
			if (k < 0) {
				warn("%s", name);
				return 1;
			}
			end = k == 0;
			n += (size_t)k;
		}
		if (n == at && !first)
			break;
		if (n - at < 4 || memcmp(in_buf + at, "BZh", 3) ||
		    in_buf[at + 3] < '1' || in_buf[at + 3] > '9') {
			if (!first) {
				if (!opt.quiet)
					warnx("%s: there's something else after "
					    "the end, which is ignored", name);
				break;
			}
			if (opt.force && opt.out && opt.mode == UNPACK) {
				/* Then it's for somebody who wants it anyway. */
				ssize_t k = (ssize_t)n;

				do
					if (!write_all(out, in_buf, (size_t)k))
						err(1, "can't write");
				while ((k = read_some(in, in_buf,
				    sizeof(in_buf))) > 0);
				return k ? 1 : 0;
			}
			if (!opt.quiet)
				warnx("%s: it isn't a bzip2 file", name);
			return 2;
		}

		memset(&s, 0, sizeof(s));
		if (BZ2_bzDecompressInit(&s, 0, 0) != BZ_OK)
			errx(1, "there isn't enough memory");
		s.next_in = in_buf + at;
		s.avail_in = (unsigned)(n - at);
		while (e == BZ_OK) {
			if (!s.avail_in) {
				ssize_t k = read_some(in, in_buf, sizeof(in_buf));

				if (k < 0) {
					warn("%s", name);
					(void)BZ2_bzDecompressEnd(&s);
					return 1;
				}
				s.next_in = in_buf;
				s.avail_in = (unsigned)k;
				n = (size_t)k;
				if (!k) {
					/* What's left to come out of it? */
					s.next_out = out_buf;
					s.avail_out = sizeof(out_buf);
					e = BZ2_bzDecompress(&s);
					if (e == BZ_OK && s.avail_out)
						e = BZ_UNEXPECTED_EOF;
					goto give;
				}
			}
			s.next_out = out_buf;
			s.avail_out = sizeof(out_buf);
			e = BZ2_bzDecompress(&s);
give:			if (opt.mode != TEST && !write_all(out, out_buf,
			    sizeof(out_buf) - s.avail_out)) {
				warn("can't write");
				(void)BZ2_bzDecompressEnd(&s);
				return 1;
			}
		}
		at = n - s.avail_in;
		(void)BZ2_bzDecompressEnd(&s);
		if (e == BZ_MEM_ERROR)
			errx(1, "there isn't enough memory");
		if (e != BZ_STREAM_END) {
			warnx(e == BZ_UNEXPECTED_EOF ? "%s: the end is missing" :
			    "%s: it's damaged. bzip2recover can save some of it",
			    name);
			return 2;
		}
	}
	if (opt.loud)
		fprintf(stderr, "%s\n", opt.mode == TEST ? "ok" : "done");
	return 0;
}

static bool
ends_in(const char *name, const char *end)
{
	size_t n = strlen(name), k = strlen(end);

	return n > k && !strcmp(name + n - k, end);
}

static void
file(const char *name)
{
	char to[MAXPATHLEN];
	struct stat st;
	bool known = false;
	int in, out = STDOUT_FILENO, e;

	if (!strcmp(name, "-")) {
		if (opt.mode == PACK && isatty(STDOUT_FILENO) && !opt.force)
			errx(1, "a terminal can't show compressed data. "
			    "For help, type: bzip2 --help");
		if (opt.mode != PACK && isatty(STDIN_FILENO) && !opt.force)
			errx(1, "a terminal can't send compressed data. "
			    "For help, type: bzip2 --help");
		if (opt.loud)
			fprintf(stderr, "  (stdin): ");
		worse((opt.mode == PACK ? pack : unpack)(STDIN_FILENO,
		    STDOUT_FILENO, "(stdin)"));
		return;
	}

	in = open(name, O_RDONLY | O_CLOEXEC | O_NONBLOCK |
	    (opt.out || opt.force || opt.mode == TEST ? 0 : O_NOFOLLOW));
	if (in < 0 || fstat(in, &st)) {
		if (errno == EMLINK || errno == ELOOP)
			warnx("%s: it's a link. -f takes it anyway", name);
		else
			warn("%s", name);
		if (in >= 0)
			(void)close(in);
		worse(1);
		return;
	}
	e = 1;
	*to = '\0';
	if (S_ISDIR(st.st_mode)) {
		warnx("%s: it's a folder", name);
		goto out;
	}
	if (!opt.out && opt.mode != TEST) {
		if (!S_ISREG(st.st_mode)) {
			warnx("%s: it isn't an ordinary file", name);
			goto out;
		}
		if (st.st_nlink > 1 && !opt.force && !opt.keep) {
			warnx("%s: it has other names, too. "
			    "-f or -k takes it anyway", name);
			goto out;
		}
		if (opt.mode == PACK) {
			for (size_t i = 0; i < nitems(endings); i++)
				if (ends_in(name, endings[i].from)) {
					if (!opt.quiet)
						warnx("%s: it ends in %s already",
						    name, endings[i].from);
					goto out;
				}
			e = snprintf(to, sizeof(to), "%s.bz2", name);
		} else {
			e = snprintf(to, sizeof(to), "%s.out", name);
			for (size_t i = 0; i < nitems(endings); i++)
				if (ends_in(name, endings[i].from)) {
					e = snprintf(to, sizeof(to), "%.*s%s",
					    (int)(strlen(name) -
					    strlen(endings[i].from)), name,
					    endings[i].to);
					known = true;
					break;
				}
			if (!known && !opt.quiet)
				warnx("%s: its name doesn't say what it was, so it "
				    "becomes %s", name, to);
		}
		if (e < 0 || e >= (int)sizeof(to)) {
			warnx("%s: the name is too long", name);
			*to = '\0';
			e = 1;
			goto out;
		}
		e = 1;
		if (opt.force)
			(void)unlink(to);
		out = open(to, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
		if (out < 0) {
			if (errno == EEXIST)
				warnx("%s: it's there already. -f replaces it", to);
			else
				warn("%s", to);
			*to = '\0';
			goto out;
		}
		(void)strlcpy(making, to, sizeof(making));
	}
	(void)fcntl(in, F_SETFL, fcntl(in, F_GETFL) & ~O_NONBLOCK);
	if (opt.loud)
		fprintf(stderr, "  %s: ", name);
	e = (opt.mode == PACK ? pack : unpack)(in, out, name);
	if (*to && !e) {
		struct timespec when[2] = { st.st_atim, st.st_mtim };

		if (fchown(out, st.st_uid, st.st_gid))
			st.st_mode &= ~(mode_t)(S_ISUID | S_ISGID);
		(void)fchmod(out, st.st_mode & ALLPERMS);
		(void)futimens(out, when);
	}
	if (*to && close(out) && !e) {
		warn("%s", to);
		e = 1;
	}
	if (*to && e)
		(void)unlink(to);
	*making = '\0';
	if (*to && !e && !opt.keep && unlink(name)) {
		warn("%s", name);
		e = 1;
	}
out:
	(void)close(in);
	worse(e);
}

/* ---- bzip2recover ---- */

struct bits {
	FILE *f;
	unsigned hold;
	int n;
};

static void
put(struct bits *b, int bit)
{
	b->hold = b->hold << 1 | (unsigned)bit;
	if (++b->n == 8) {
		(void)putc((int)(b->hold & 255), b->f);
		b->n = 0;
	}
}

static void
put_number(struct bits *b, uint64_t v, int n)
{
	while (n-- > 0)
		put(b, (int)(v >> n & 1));
}

/* Each block starts with the same 48 bits, at any bit of a byte. So every one of them
 * that's whole can become a file of its own. */
static int
recover(const char *name)
{
	const uint64_t mask = (UINT64_C(1) << 48) - 1;
	const char *slash = strrchr(name, '/'), *base = slash ? slash + 1 : name;
	struct bits b = { 0 };
	uint64_t last = 0;
	uint32_t crc = 0;
	int c, files = 0, since = 0;
	long *start = NULL, count = 0;
	off_t place = 0;
	FILE *f = fopen(name, "re");

	if (!f)
		err(1, "%s", name);
	/* First see where they are: block i is from start[i] to start[i + 1]. */
	while ((c = getc(f)) != EOF)
		for (int k = 7; k >= 0; k--) {
			last = (last << 1 | (c >> k & 1)) & mask;
			place++;
			if (last != 0x314159265359 && last != 0x177245385090)
				continue;
			if (count % 64 == 0 && !(start = reallocarray(start,
			    (size_t)count + 65, sizeof(*start))))
				err(1, NULL);
			start[count++] = place - 48;
			start[count] = -1;
		}
	if (ferror(f))
		err(1, "%s", name);
	if (!count)
		errx(1, "%s: there are no blocks in it", name);
	if (start[count - 1] + 200 < place)
		start[count] = place;	/* The end is missing. */
	else
		count--;
	rewind(f);
	place = 0;
	for (long i = 0; i < count; i++) {
		char to[MAXPATHLEN];

		if (start[i + 1] - start[i] < 130)
			continue;	/* Only an end, and another beginning */
		if (snprintf(to, sizeof(to), "%.*srec%05d%s%s", (int)(base - name),
		    name, ++files, base, ends_in(base, ".bz2") ? "" : ".bz2") >=
		    (int)sizeof(to))
			errx(1, "the name is too long");
		if (!(b.f = fopen(to, "wxe")))
			err(1, "%s", to);
		printf("%s\n", to);
		put_number(&b, 0x425a6839, 32);
		if (fseeko(f, start[i] / 8, SEEK_SET))
			err(1, "%s", name);
		since = 0;
		for (place = start[i] / 8 * 8; place < start[i + 1]; place += 8) {
			c = getc(f);
			for (int k = 7; k >= 0; k--) {
				off_t at = place + 7 - k;

				if (at < start[i] || at >= start[i + 1])
					continue;
				put(&b, c >> k & 1);
				if (since >= 48 && since < 80)
					crc = crc << 1 | (c >> k & 1);
				since++;
			}
		}
		put_number(&b, 0x177245385090, 48);
		put_number(&b, crc, 32);
		while (b.n)
			put(&b, 0);
		if (fclose(b.f))
			err(1, "%s", to);
	}
	printf("Try each with bzip2 -t, and put the good ones together: "
	    "bzcat rec*%s\n", base);
	free(start);
	(void)fclose(f);
	return 0;
}

static _Noreturn void
usage(bool asked)
{
	fprintf(asked ? stdout : stderr,
	    "usage: bzip2 [-cdfkqstvz123456789] [file ...]\n"
	    "  -d  unpack           -c  onto the standard output\n"
	    "  -t  only test it     -f  also over files that are there\n"
	    "  -k  keep the file    -1 to -9  less or more memory\n"
	    "Without a file, it's from the standard input to the output.\n");
	exit(asked ? 0 : 1);
}

static void
options(int argc, char **argv)
{
	enum { FAST = 256, IGNORED };
	static const struct option longs[] = {
		{ "stdout", 0, NULL, 'c' }, { "decompress", 0, NULL, 'd' },
		{ "compress", 0, NULL, 'z' }, { "force", 0, NULL, 'f' },
		{ "test", 0, NULL, 't' }, { "keep", 0, NULL, 'k' },
		{ "small", 0, NULL, 's' }, { "quiet", 0, NULL, 'q' },
		{ "verbose", 0, NULL, 'v' }, { "version", 0, NULL, 'V' },
		{ "license", 0, NULL, 'L' }, { "help", 0, NULL, 'h' },
		{ "fast", 0, NULL, FAST }, { "best", 0, NULL, '9' },
		{ "exponential", 0, NULL, IGNORED },
		{ "repetitive-best", 0, NULL, IGNORED },
		{ "repetitive-fast", 0, NULL, IGNORED }, { NULL, 0, NULL, 0 }
	};
	int ch;

	optind = 1;
#ifdef __FreeBSD__
	optreset = 1;
#endif
	while ((ch = getopt_long(argc, argv, "123456789cdfhkLqstvVz", longs,
	    NULL)) != -1)
		switch (ch) {
		case 'c': opt.out = true; break;
		case 'd': opt.mode = UNPACK; break;
		case 'z': opt.mode = PACK; break;
		case 't': opt.mode = TEST; break;
		case 'f': opt.force = true; break;
		case 'k': opt.keep = true; break;
		case 's': case IGNORED: break;	/* It never needs much. */
		case 'q': opt.quiet = true; break;
		case 'v': opt.loud++; break;
		case 'L': case 'V':
			printf("bzip2, version %s\n", BZ2_bzlibVersion());
			exit(0);
		case 'h': usage(true);
		case FAST: opt.level = 1; break;
		default:
			if (ch < '1' || ch > '9')
				usage(false);
			opt.level = ch - '0';
		}
}

int
main(int argc, char **argv)
{
	const char *slash = strrchr(argv[0], '/'), *env;
	const char *me = slash ? slash + 1 : argv[0];
	static const char *const settings[] = { "BZIP2", "BZIP" };

	if (strstr(me, "recover")) {
		if (argc != 2 || argv[1][0] == '-')
			errx(1, "usage: bzip2recover file.bz2");
		return recover(argv[1]);
	}
	for (size_t i = 0; i < nitems(settings); i++)
		if ((env = getenv(settings[i])) && *env) {
			char *copy = strdup(env), *word, *list[64] = { argv[0] };
			int n = 1;

			for (char *p = copy; p && n < 63 &&
			    (word = strsep(&p, " \t"));)
				if (*word)
					list[n++] = word;
			options(n, list);
		}
	if (strstr(me, "unzip") || strstr(me, "UNZIP"))
		opt.mode = UNPACK;
	else if (strstr(me, "cat") || strstr(me, "CAT")) {
		opt.mode = UNPACK;
		opt.out = true;
	}
	options(argc, argv);
	argv += optind;

	(void)signal(SIGINT, stopped);
	(void)signal(SIGTERM, stopped);
	(void)signal(SIGHUP, stopped);
	if (!*argv)
		file("-");
	for (; *argv; argv++)
		file(*argv);
	return status;
}
