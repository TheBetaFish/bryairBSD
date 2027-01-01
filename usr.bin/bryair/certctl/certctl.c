/* SPDX-License-Identifier: 0BSD */
/* certctl: which certificates are trusted to say who a server is
 *
 * They're in folders with a file for each. Programs want them in one file, or in a folder
 * where the names come from whom they're for: both are made here. This also runs on the
 * computer that builds the system, so there's nothing in it that's only in bryairBSD. */
#include <sys/types.h>
#include <sys/stat.h>

#include <ctype.h>
#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "crypto.h"

struct cert {
	uint8_t *der;
	size_t n;
	uint32_t hash;		/* of the name, and the file is called by it */
	char name[256];
	char *file;		/* where it was */
};

struct certs {
	struct cert *all;
	size_t n;
};

static bool dry, detailed, longer, bundle = true, as_user;
static const char *base = "", *dist = "", *metalog;
static int wrong;

static void *
need(void *p)
{
	if (!p)
		err(1, NULL);
	return p;
}

static char *__attribute__((format(printf, 1, 2)))
text(const char *fmt, ...)
{
	char *s;
	va_list ap;

	va_start(ap, fmt);
	if (vasprintf(&s, fmt, ap) < 0)
		err(1, NULL);
	va_end(ap);
	return s;
}

/* ---- What's in one ---- */

struct der {
	const uint8_t *p;
	size_t n;
};

/* Takes the next thing out of in. Returns its tag, or -1. */
static int
next(struct der *in, struct der *what)
{
	size_t n, head = 2;
	int tag;

	if (in->n < 2)
		return -1;
	tag = in->p[0];
	n = in->p[1];
	if (n >= 128) {
		size_t more = n - 128;

		if (more < 1 || more > 3 || in->n < 2 + more)
			return -1;
		for (n = 0; more > 0; more--)
			n = n << 8 | in->p[head++];
	}
	if (n > in->n - head)
		return -1;
	in->p += head + n;
	in->n -= head + n;
	what->p = in->p - n;
	what->n = n;
	return tag;
}

struct out {
	uint8_t p[8192];
	size_t n;
	bool full;
};

static void
put(struct out *o, int tag, const uint8_t *p, size_t n)
{
	size_t head = n < 128 ? 2 : n < 256 ? 3 : 4;

	if (n > 65535 || o->n + head + n > sizeof(o->p)) {
		o->full = true;
		return;
	}
	o->p[o->n++] = (uint8_t)tag;
	if (head > 2)
		o->p[o->n++] = (uint8_t)(head == 3 ? 0x81 : 0x82);
	if (head > 3)
		o->p[o->n++] = (uint8_t)(n >> 8);
	o->p[o->n++] = (uint8_t)n;
	memcpy(o->p + o->n, p, n);
	o->n += n;
}

static void
put_letter(struct out *o, uint32_t c)
{
	uint8_t t[4];
	int n = 0;

	if (c < 0x80) {
		t[n++] = (uint8_t)c;
	} else if (c < 0x800) {
		t[n++] = (uint8_t)(0xc0 | c >> 6);
		t[n++] = (uint8_t)(0x80 | (c & 63));
	} else if (c < 0x10000) {
		t[n++] = (uint8_t)(0xe0 | c >> 12);
		t[n++] = (uint8_t)(0x80 | (c >> 6 & 63));
		t[n++] = (uint8_t)(0x80 | (c & 63));
	} else {
		t[n++] = (uint8_t)(0xf0 | (c >> 18 & 7));
		t[n++] = (uint8_t)(0x80 | (c >> 12 & 63));
		t[n++] = (uint8_t)(0x80 | (c >> 6 & 63));
		t[n++] = (uint8_t)(0x80 | (c & 63));
	}
	if (o->n + (size_t)n > sizeof(o->p)) {
		o->full = true;
		return;
	}
	memcpy(o->p + o->n, t, (size_t)n);
	o->n += (size_t)n;
}

enum { LIST = 0x30, SET = 0x31, NAME = 6, UTF8 = 12 };

/* Texts can be written in several ways, and these are to be the same for all: small
 * letters in UTF-8, with one space between words and none around them. */
static void
plain(struct out *o, int tag, struct der v)
{
	static struct out t;
	size_t step;

	switch (tag) {
	case UTF8: case 19: case 20: case 22: case 26:
		step = 1;
		break;
	case 28:
		step = 4;
		break;
	case 30:
		step = 2;
		break;
	default:
		put(o, tag, v.p, v.n);
		return;
	}
	t.n = 0;
	t.full = false;
	for (size_t i = 0; i + step <= v.n; i += step) {
		uint32_t c = 0;

		for (size_t j = 0; j < step; j++)
			c = c << 8 | v.p[i + j];
		if (c == ' ' || (c >= 9 && c <= 13)) {
			if (t.n > 0 && t.p[t.n - 1] != ' ')
				put_letter(&t, ' ');
		} else if (c < 0x80) {
			put_letter(&t, (uint32_t)tolower((int)c));
		} else if (tag == UTF8 && t.n < sizeof(t.p)) {
			t.p[t.n++] = (uint8_t)c;
		} else {
			put_letter(&t, c);
		}
	}
	if (t.n > 0 && t.p[t.n - 1] == ' ')
		t.n--;
	put(o, UTF8, t.p, t.n);
	o->full |= t.full;
}

/* The hash is over that. What to call it for people is its common name, or the last
 * thing there is. */
static bool
read_name(struct cert *c, struct der name)
{
	static struct out all, one, set;
	struct der s, a, oid, v;
	uint8_t digest[SHA1];
	int tag;
	bool has_cn = false, cn;

	all.n = 0;
	all.full = one.full = set.full = false;
	while (name.n > 0) {
		if (next(&name, &s) != SET)
			return false;
		for (set.n = 0; s.n > 0; put(&set, LIST, one.p, one.n)) {
			if (next(&s, &a) != LIST || next(&a, &oid) != NAME ||
			    (tag = next(&a, &v)) < 0)
				return false;
			one.n = 0;
			put(&one, NAME, oid.p, oid.n);
			plain(&one, tag, v);
			cn = oid.n == 3 && !memcmp(oid.p, "\x55\4\3", 3);
			if (!has_cn || cn) {
				size_t to = 0;

				for (size_t i = 0; i < v.n &&
				    to + 1 < sizeof(c->name); i++)
					if (v.p[i] >= ' ' && v.p[i] != 127)
						c->name[to++] = (char)v.p[i];
				c->name[to] = '\0';
			}
			has_cn |= cn;
		}
		put(&all, SET, set.p, set.n);
	}
	if (all.full || one.full || set.full)
		return false;
	hash_of(SHA1, all.p, all.n, digest);
	c->hash = digest[0] | (uint32_t)digest[1] << 8 | (uint32_t)digest[2] << 16 |
	    (uint32_t)digest[3] << 24;
	return true;
}

/* Of a certificate (RFC 5280) only whom it's for is read. */
static bool
read_cert(struct cert *c)
{
	struct der in = { c->der, c->n }, list, t;
	int tag;

	if (next(&in, &list) != LIST || in.n > 0 || next(&list, &list) != LIST)
		return false;
	if ((tag = next(&list, &t)) == 0xa0)		/* the version */
		tag = next(&list, &t);
	if (tag != 2)					/* its number */
		return false;
	for (int i = 0; i < 4; i++)
		if (next(&list, &t) != LIST)
			return false;
	return read_name(c, t);
}

/* ---- Files ---- */

static void
add(struct certs *to, const struct cert *c)
{
	for (size_t i = 0; i < to->n; i++)
		if (to->all[i].n == c->n && !memcmp(to->all[i].der, c->der, c->n))
			return;
	to->all = need(realloc(to->all, (to->n + 1) * sizeof(*to->all)));
	to->all[to->n++] = *c;
}

static uint8_t *
from_64(const char *s, const char *end, size_t *n)
{
	uint8_t *p = need(malloc((size_t)(end - s) + 1));
	uint32_t v = 0;
	int bits = 0, c;

	for (*n = 0; s < end && *s != '='; s++) {
		c = (unsigned char)*s;
		if (isspace(c))
			continue;
		v = v << 6 | (uint32_t)(isupper(c) ? c - 'A' : islower(c) ?
		    c - 'a' + 26 : isdigit(c) ? c - '0' + 52 : c == '+' ? 62 : 63);
		if ((bits += 6) >= 8)
			p[(*n)++] = (uint8_t)(v >> (bits -= 8));
	}
	return p;
}

static const char begin[] = "-----BEGIN CERTIFICATE-----",
    end[] = "-----END CERTIFICATE-----";

/* All that are in a file. Returns how many, or -1 if it can't be read. */
static int
read_file(struct certs *to, const char *path)
{
	struct stat st;
	struct cert c;
	char *all, *s, *e;
	ssize_t n;
	int fd, found = 0;

	if ((fd = open(path, O_RDONLY | O_NONBLOCK)) < 0 || fstat(fd, &st) < 0 ||
	    !S_ISREG(st.st_mode) || st.st_size > 64 << 20) {
		if (fd >= 0)
			close(fd);
		return -1;
	}
	all = need(malloc((size_t)st.st_size + 1));
	n = read(fd, all, (size_t)st.st_size);
	close(fd);
	all[n < 0 ? 0 : n] = '\0';
	for (s = all; (s = strstr(s, begin)) && (e = strstr(s, end)); s = e) {
		memset(&c, 0, sizeof(c));
		c.der = from_64(s + sizeof(begin) - 1, e, &c.n);
		if (!read_cert(&c)) {
			warnx("%s: one in there is broken", path);
			free(c.der);
			continue;
		}
		c.file = need(strdup(path));
		add(to, &c);
		found++;
	}
	free(all);
	return found;
}

static int
by_name(const struct dirent **a, const struct dirent **b)
{
	return strcmp((*a)->d_name, (*b)->d_name);
}

/* The folders are with a colon or a space between them. */
static void
read_folders(struct certs *to, const char *const_list)
{
	char *list = need(strdup(const_list)), *at = list, *dir, *path;
	struct dirent **all;
	int n;

	while ((dir = strsep(&at, ": "))) {
		if (!*dir || (n = scandir(dir, &all, NULL, by_name)) < 0)
			continue;
		for (int i = 0; i < n; i++) {
			path = text("%s/%s", dir, all[i]->d_name);
			if (all[i]->d_name[0] != '.')
				read_file(to, path);
			free(path);
			free(all[i]);
		}
		free(all);
	}
	free(list);
}

static void
write_cert(FILE *f, const struct cert *c)
{
	static const char letters[] =
	    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	const uint8_t *p = c->der;

	fprintf(f, "%s\n", begin);
	for (size_t i = 0; i < c->n; i += 3) {
		uint32_t v = (uint32_t)p[i] << 16 |
		    (i + 1 < c->n ? (uint32_t)p[i + 1] << 8 : 0) |
		    (i + 2 < c->n ? p[i + 2] : 0);

		fprintf(f, "%c%c%c%c%s", letters[v >> 18], letters[v >> 12 & 63],
		    i + 1 < c->n ? letters[v >> 6 & 63] : '=',
		    i + 2 < c->n ? letters[v & 63] : '=',
		    i % 48 == 45 || i + 3 >= c->n ? "\n" : "");
	}
	fprintf(f, "%s\n", end);
}

/* Writes them to a file, which is there as a whole or not at all. */
static void
write_file(const char *path, const struct cert *c, size_t n)
{
	char *new = text("%s.XXXXXX", path);
	struct stat st;
	FILE *f = NULL;
	FILE *log;
	int fd;

	if (detailed)
		printf("%s\n", path);
	if (!dry) {
		if ((fd = mkstemp(new)) < 0 || !(f = fdopen(fd, "w")))
			err(1, "%s", new);
		for (size_t i = 0; i < n; i++)
			write_cert(f, &c[i]);
		if (fflush(f) || ferror(f) || fchmod(fd, 0444) ||
		    (!as_user && geteuid() == 0 && fchown(fd, 0, 0)) ||
		    fclose(f) || rename(new, path)) {
			warn("%s", path);
			unlink(new);
			exit(1);
		}
	}
	free(new);
	if (metalog && !dry && !strncmp(path, base, strlen(base))) {
		if (stat(path, &st) < 0 || !(log = fopen(metalog, "a")))
			err(1, "%s", metalog);
		path += strlen(base);
		fprintf(log, ".%s%s type=file uname=root gname=wheel mode=0444 "
		    "size=%jd\n", *path == '/' ? "" : "/", path,
		    (intmax_t)st.st_size);
		if (fclose(log))
			err(1, "%s", metalog);
	}
}

static int
by_hash(const void *a, const void *b)
{
	const struct cert *x = a, *y = b;

	if (x->hash != y->hash)
		return x->hash < y->hash ? -1 : 1;
	return x->n != y->n ? (x->n < y->n ? -1 : 1) : memcmp(x->der, y->der, x->n);
}

/* "0123abcd.0" */
static bool
is_ours(const char *name)
{
	size_t n = strspn(name, "0123456789abcdef");

	return n == 8 && name[8] == '.' && name[9] &&
	    name[9 + strspn(name + 9, "0123456789")] == '\0';
}

/* Makes the folder have these, and no others. */
static void
write_folder(const char *dir, struct certs *all)
{
	struct dirent **old;
	char *path;
	int n, nr = 0;

	if (!dry && mkdir(dir, 0755) < 0 && errno != EEXIST)
		err(1, "%s", dir);
	if (all->n > 0)
		qsort(all->all, all->n, sizeof(*all->all), by_hash);
	for (size_t i = 0; i < all->n; i++) {
		nr = i > 0 && all->all[i - 1].hash == all->all[i].hash ? nr + 1 : 0;
		path = text("%s/%08x.%d", dir, all->all[i].hash, nr);
		write_file(path, &all->all[i], 1);
		free(path);
	}
	if ((n = scandir(dir, &old, NULL, by_name)) < 0)
		return;
	for (int i = 0; i < n; i++) {
		const char *name = old[i]->d_name;
		bool keep = !is_ours(name);
		int count = 0;

		for (size_t j = 0; !keep && j < all->n; j++)
			count += all->all[j].hash ==
			    (uint32_t)strtoul(name, NULL, 16);
		keep = keep || atoi(name + 9) < count;
		path = text("%s/%s", dir, name);
		if (!keep && detailed)
			printf("%s goes\n", path);
		if (!keep && !dry && unlink(path) < 0)
			warn("%s", path);
		free(path);
		free(old[i]);
	}
	free(old);
}

/* ---- The commands ---- */

static char *
place(const char *name, const char *usual)
{
	const char *s = getenv(name);

	return s ? need(strdup(s)) : text("%s%s%s", base, dist, usual);
}

static void
leave_out(struct certs *from, const struct certs *what)
{
	size_t to = 0, j;

	for (size_t i = 0; i < from->n; i++) {
		for (j = 0; j < what->n; j++)
			if (what->all[j].n == from->all[i].n && !memcmp(
			    what->all[j].der, from->all[i].der, from->all[i].n))
				break;
		if (j == what->n)
			from->all[to++] = from->all[i];
	}
	from->n = to;
}

static void
show(struct certs *all)
{
	int nr = 0;

	if (all->n > 0)
		qsort(all->all, all->n, sizeof(*all->all), by_hash);
	for (size_t i = 0; i < all->n; i++) {
		nr = i > 0 && all->all[i - 1].hash == all->all[i].hash ? nr + 1 : 0;
		if (longer)
			printf("%s %s\n", all->all[i].file, all->all[i].name);
		else
			printf("%08x.%d %s\n", all->all[i].hash, nr, all->all[i].name);
	}
}

static void __attribute__((noreturn))
usage(void)
{
	fprintf(stderr, "usage: certctl [-lv] list\n"
	    "       certctl [-lv] untrusted\n"
	    "       certctl [-BnUv] [-D destdir] [-d distbase] [-M metalog] rehash\n"
	    "       certctl [-nv] untrust file ...\n"
	    "       certctl [-nv] trust file ...\n");
	exit(1);
}

int
main(int argc, char **argv)
{
	struct certs good = { NULL, 0 }, bad = { NULL, 0 }, new = { NULL, 0 };
	char *good_dir, *bad_dir, *file, *from, *from_bad;
	const char *s, *local, *what;
	int c;

	if ((s = getenv("DESTDIR")))
		base = s;
	if ((s = getenv("DISTBASE")))
		dist = s;
	while ((c = getopt(argc, argv, "BD:d:lM:nUv")) != -1)
		switch (c) {
		case 'B': bundle = false; break;
		case 'D': base = optarg; break;
		case 'd': dist = optarg; break;
		case 'l': longer = true; break;
		case 'M': metalog = optarg; break;
		case 'n': dry = true; break;
		case 'U': as_user = true; break;
		case 'v': detailed = true; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	if (argc < 1 || (*dist && *dist != '/'))
		usage();
	what = *argv++;
	argc--;
	if (*base && base[strlen(base) - 1] == '/') {	/* "/" is the same as nothing. */
		char *t = need(strdup(base));

		while (*t && t[strlen(t) - 1] == '/')
			t[strlen(t) - 1] = '\0';
		base = t;
	}
	if (as_user && !metalog)
		metalog = text("%s/METALOG", base);
	umask(022);

	if (!(local = getenv("LOCALBASE")) || !*local)
		local = "/usr/local";
	from = getenv("TRUSTPATH");
	from = from ? need(strdup(from)) : text("%s%s/usr/share/certs/trusted:"
	    "%s%s/share/certs/trusted:%s%s/share/certs", base, dist, base, local, base,
	    local);
	from_bad = getenv("UNTRUSTPATH");
	from_bad = from_bad ? need(strdup(from_bad)) : text(
	    "%s%s/usr/share/certs/untrusted:%s%s/share/certs/untrusted", base, dist,
	    base, local);
	good_dir = place("TRUSTDESTDIR", "/etc/ssl/certs");
	bad_dir = place("UNTRUSTDESTDIR", "/etc/ssl/untrusted");
	file = place("BUNDLE", "/etc/ssl/cert.pem");

	if (!strcmp(what, "list") && argc == 0) {
		read_folders(&good, good_dir);
		show(&good);
		return 0;
	} else if (!strcmp(what, "untrusted") && argc == 0) {
		read_folders(&bad, bad_dir);
		show(&bad);
		return 0;
	} else if (!strcmp(what, "rehash") && argc == 0) {
		read_folders(&bad, from_bad);
		read_folders(&good, from);
		if (good.n == 0)	/* Better old ones than none */
			errx(1, "there are no certificates in %s", from);
	} else if ((!strcmp(what, "trust") || !strcmp(what, "untrust")) && argc > 0) {
		read_folders(&good, good_dir);
		read_folders(&bad, bad_dir);
		for (; argc > 0; argc--, argv++)
			if (read_file(&new, *argv) <= 0) {
				warnx("%s has no certificate in it", *argv);
				wrong = 1;
			}
		for (size_t i = 0; i < new.n; i++) {
			size_t before = bad.n;

			if (what[0] == 'u') {
				add(&bad, &new.all[i]);
				continue;
			}
			add(&bad, &new.all[i]);
			if (bad.n == before) {
				warnx("%s isn't to be trusted, and stays so",
				    new.all[i].name);
				wrong = 1;
			} else {
				bad.n--;
				add(&good, &new.all[i]);
			}
		}
		if (new.n == 0)
			return 1;
	} else {
		usage();
	}
	leave_out(&good, &bad);
	write_folder(good_dir, &good);
	write_folder(bad_dir, &bad);
	if (bundle)
		write_file(file, good.all, good.n);
	return wrong;
}
