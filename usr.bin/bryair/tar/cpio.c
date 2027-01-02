/* SPDX-License-Identifier: 0BSD */
/* cpio(1): archives of the files whose names come in, one in each line */
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

enum {
	B64 = 256, GRZIP, LRZIP, LZ4, ZSTD, LZMA, LZOP, PASSWORD, OWNER, NO_OWNER, QUIET,
	UU, VERSION, INSECURE
};

static const struct option longs[] = {
	{ "b64encode", B64, false }, { "binary", '7', false }, { "create", 'o', false },
	{ "dereference", 'L', false }, { "dot", 'V', false }, { "extract", 'i', false },
	{ "file", 'F', true }, { "format", 'H', true }, { "grzip", GRZIP, false },
	{ "help", 'h', false }, { "insecure", INSECURE, false }, { "link", 'l', false },
	{ "list", 't', false }, { "lrzip", LRZIP, false }, { "lz4", LZ4, false },
	{ "lzma", LZMA, false }, { "lzop", LZOP, false },
	{ "make-directories", 'd', false }, { "no-preserve-owner", NO_OWNER, false },
	{ "null", '0', false }, { "numeric-uid-gid", 'n', false },
	{ "owner", 'R', true }, { "pass-through", 'p', false },
	{ "passphrase", PASSWORD, true }, { "preserve-modification-time", 'm', false },
	{ "preserve-owner", OWNER, false }, { "pwb", '6', false },
	{ "quiet", QUIET, false }, { "unconditional", 'u', false },
	{ "uuencode", UU, false }, { "verbose", 'v', false },
	{ "version", VERSION, false }, { "xz", 'J', false }, { "zstd", ZSTD, false },
	{ NULL, 0, false }
};

struct pattern {
	const char *text;
	struct pattern *next;
};

static char mode;
static bool verbose, dots, quiet, zero_names, list, numeric, ask, link_them;
static struct pattern *in, *ex;
static int64_t uid = -1, gid = -1;
static struct writer *out;
static struct extract x = { .base = AT_FDCWD, .secure = true, .modes = true,
    .acls = true, .fflags = true, .notes = true, .keep_newer = true,
    .no_folders = true };
static uint64_t bytes;

static void
pattern_add(struct pattern **to, const char *s)
{
	struct pattern *p = get(sizeof(*p));

	p->text = s;
	p->next = *to;
	*to = p;
}

static bool
one_fits(const struct pattern *p, const char *path)
{
	for (; p; p = p->next)
		if (matches(p->text, path, false))
			return true;
	return false;
}

static char *
name_read(FILE *f)
{
	char *s = NULL;
	size_t room = 0;
	ssize_t n;
	int end = zero_names ? 0 : '\n';

	while ((n = getdelim(&s, &room, end, f)) >= 0) {
		if (n && s[n - 1] == end)
			s[--n] = '\0';
		if (n)
			return s;
	}
	free(s);
	return NULL;
}

/* "user", "user:", "user:group", or ":group"; a . will do, too. */
static void
owner_get(char *s)
{
	char *group = strpbrk(s, ":.");
	struct passwd *pw = NULL;

	if (group)
		*group++ = '\0';
	if (*s) {
		if ((pw = getpwnam(s)))
			uid = (int64_t)pw->pw_uid;
		else if (strspn(s, "0123456789") == strlen(s))
			uid = strtoll(s, NULL, 10);
		else
			die("there's no user \"%s\"", s);
	}
	if (group && *group) {
		struct group *gr = getgrnam(group);

		if (gr)
			gid = (int64_t)gr->gr_gid;
		else if (strspn(group, "0123456789") == strlen(group))
			gid = strtoll(group, NULL, 10);
		else
			die("there's no group \"%s\"", group);
	} else if (group && pw)
		gid = (int64_t)pw->pw_gid;
}

/* What was asked to be different. Returns false if it isn't wanted at all. */
static bool
change(struct entry *e)
{
	if (uid >= 0) {
		e->uid = uid;
		set_text(&e->uname, NULL);
	}
	if (gid >= 0) {
		e->gid = gid;
		set_text(&e->gname, NULL);
	}
	if (ask) {
		char *question = text("%s <<< ", e->path), *s = ask_line(question);

		free(question);
		if (!s || !*s) {
			free(s);
			return false;
		}
		if (strcmp(s, "."))
			set_text(&e->path, s);
		free(s);
	}
	return true;
}

static void
say(const char *folder, const char *path)
{
	if (dots)
		(void)fputc('.', stderr);
	else if (verbose) {
		char *name = safe(path);

		(void)fprintf(stderr, "%s%s%s\n", folder ? folder : "",
		    folder ? "/" : "", name);
		free(name);
	}
}

static void
wrong(const char *path, const char *bad)
{
	char *name = safe(path);

	complain("%s: %s", name, bad);
	free(name);
}

static enum want
want(const char *path, const struct stat *st)
{
	(void)path;
	(void)st;
	return WANTED;
}

static void
add(struct entry *e, struct reader *r)
{
	if (!change(e))
		return;
	say(NULL, e->path);
	put_entry(out, e, r);
}

static const char *target;

static void
pass(struct entry *e, struct reader *r)
{
	const char *bad;
	char *source = copy(e->path), *s;

	if (change(e)) {
		say(target, e->path);
		if (x.secure) {
			s = path_inside(e->path);
			free(e->path);
			e->path = s;
			if (e->hard) {
				s = path_inside(e->link);
				free(e->link);
				e->link = s;
			}
		}
		x.source = link_them && S_ISREG(e->mode) ? source : NULL;
		bytes += e->size;
		if ((bad = extract(&x, e, r)))
			wrong(e->path, bad);
	}
	free(source);
}

static void
walk_all(struct walk *w)
{
	char *s;

	while ((s = name_read(stdin))) {
		walk(w, s);
		free(s);
	}
}

static void
show(const struct entry *e)
{
	char *name = safe(e->path);

	if (verbose) {
		char *link = e->link ? safe(e->link) : NULL;

		show_long(stdout, e, numeric, true);
		(void)printf(e->link && !e->hard ? "%s -> %s\n" : "%s\n", name, link);
		free(link);
	} else
		(void)printf("%s\n", name);
	free(name);
}

static uint64_t
get_out(const char *path)
{
	int fd = path ? open(path, O_RDONLY | O_CLOEXEC) : STDIN_FILENO, k;
	struct entry e = { 0 };
	struct reader *r;
	uint64_t n;

	if (fd < 0)
		die("%s: %s", path, strerror(errno));
	r = reader_open(in_unpack(in_file(fd, path ? path : "the input")), false);
	if (r->error)
		die("%s", r->error);
	while ((k = r->next(r, &e)) > 0) {
		const char *bad = NULL;

		if (one_fits(ex, e.path) || (in && !one_fits(in, e.path)) ||
		    !change(&e)) {
			entry_clear(&e);
			continue;
		}
		if (list)
			show(&e);
		else {
			say(NULL, e.path);
			if (x.secure) {
				char *s = path_inside(e.path);

				free(e.path);
				e.path = s;
				if (e.hard) {
					s = path_inside(e.link);
					free(e.link);
					e.link = s;
				}
			}
			bad = extract(&x, &e, r);
		}
		if (bad)
			wrong(e.path, bad);
		entry_clear(&e);
	}
	if (k < 0)
		complain("%s", r->error);
	extract_end(&x);
	n = in_place(r->in);
	reader_close(r);
	return n;
}

static _Noreturn void
usage(bool asked_for)
{
	(void)fprintf(asked_for ? stdout : stderr,
	    "usage: cpio -i [-dmuvt] [pattern ...] < archive   get files out (-t: list)\n"
	    "       cpio -o [-Lv] [-H newc] < names > archive  make an archive\n"
	    "       cpio -p [-dlmuv] folder < names            copy into a folder\n"
	    "See cpio(1).\n");
	exit(asked_for ? 0 : 1);
}

int
cpio_main(int argc, char **argv)
{
	struct words w = { .argv = argv + 1, .options = longs,
	    .letters = "067AaBC:cdE:F:f:H:hI:iJjLlmnO:opR:rtuVvW:yZz" };
	struct walk walker = { .want = want, .holes = true, .links = true, .notes = true,
	    .acls = true, .fflags = true };
	const char *file = NULL, *format = "odc", *kind = NULL, *coded = NULL;
	size_t block = 512;
	uint64_t done = 0;
	int c;

	(void)argc;
	x.owners = !geteuid();
	while ((c = words_next(&w)) != -1)
		switch (c) {
		case '0': zero_names = true; break;
		case '6': format = "pwb"; break;
		case '7': format = "bin"; break;
		case 'A': die("-A: it can't add to an archive: tar -r can");
		case 'a': walker.keep_atime = true; break;
		case 'B': block = 5120; break;
		case 'C':
			block = (size_t)strtoul(w.value, NULL, 10);
			if (!block || block > 1 << 24)
				die("-C: \"%s\" isn't a size", w.value);
			break;
		case 'c': format = "odc"; break;
		case 'd': x.no_folders = false; break;
		case 'E': {
			FILE *f = fopen(w.value, "re");
			char *s;

			if (!f)
				die("%s: %s", w.value, strerror(errno));
			while ((s = name_read(f)))
				pattern_add(&in, s);
			(void)fclose(f);
			break;
		}
		case 'F': case 'I': case 'O': file = w.value; break;
		case 'f': pattern_add(&ex, w.value); break;
		case 'H': format = w.value; break;
		case 'h': usage(true);
		case 'i': case 'o': case 'p':
			if (mode && mode != c)
				die("only one of -i, -o, and -p is possible");
			mode = (char)c;
			break;
		case 'J': kind = "xz"; break;
		case 'j': case 'y': kind = "bz2"; break;
		case 'Z': kind = "Z"; break;
		case 'z': kind = "gz"; break;
		case GRZIP: kind = "grz"; break;
		case LRZIP: kind = "lrz"; break;
		case LZ4: kind = "lz4"; break;
		case LZMA: kind = "lzma"; break;
		case LZOP: kind = "lzo"; break;
		case ZSTD: kind = "zst"; break;
		case B64: coded = "b64"; break;
		case UU: coded = "uu"; break;
		case INSECURE: x.secure = false; break;
		case 'L': walker.follow = true; break;
		case 'l': link_them = true; break;
		case 'm': x.times = true; break;
		case 'n': numeric = true; break;
		case OWNER: x.owners = true; break;
		case NO_OWNER: x.owners = false; break;
		case PASSWORD: set.password = w.value; break;
		case QUIET: quiet = true; break;
		case 'R': owner_get(w.value); break;
		case 'r': ask = true; break;
		case 't': list = true; break;
		case 'u': x.keep_newer = false; break;
		case 'V': dots = true; break;
		case 'v': verbose = true; break;
		case VERSION:
			(void)printf("cpio, bryairBSD (does what bsdcpio 3.7 does)\n");
			return 0;
		default: usage(false);
		}
	if (list && !mode)
		mode = 'i';
	set.ask = ask_password;
	switch (mode) {
	case 'i':
		for (; *w.argv; w.argv++)
			pattern_add(&in, *w.argv);
		done = get_out(file);
		break;
	case 'o': {
		int fd = file ? open(file, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
		    0666) : STDOUT_FILENO;
		struct out *o;

		if (*w.argv)
			usage(false);
		if (fd < 0)
			die("%s: %s", file, strerror(errno));
		if (isatty(fd))
			die("an archive isn't for the screen: -O says where it goes");
		o = out_file(fd, file ? file : "the output", block, !kind && !coded);
		if (coded)
			o = out_text(o, !strcmp(coded, "b64"), "-");
		if (kind)
			o = pack_open(o, kind);
		out = writer_open(o, format);
		walker.links = out->links;
		walker.each = out->each;
		walker.holes = out->sparse;
		walker.file = add;
		walk_all(&walker);
		done = out->out->n;
		writer_close(out);
		break;
	}
	case 'p':
		if (!(target = *w.argv) || w.argv[1])
			usage(false);
		x.base = open(target, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (x.base < 0 && errno == ENOENT && !x.no_folders) {
			if (mkdir(target, 0777))
				die("%s: %s", target, strerror(errno));
			x.base = open(target, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		}
		if (x.base < 0)
			die("%s: %s", target, strerror(errno));
		walker.file = pass;
		walk_all(&walker);
		extract_end(&x);
		done = bytes;
		break;
	default:
		warnx("what should it do? One of -i, -o, and -p says it");
		usage(false);
	}
	if (dots)
		(void)fputc('\n', stderr);
	if (!quiet) {
		uint64_t n = (done + 511) / 512;

		(void)fprintf(stderr, "%ju block%s\n", (uintmax_t)n, n == 1 ? "" : "s");
	}
	if (fflush(stdout))
		die("%s", strerror(errno));
	return status;
}
