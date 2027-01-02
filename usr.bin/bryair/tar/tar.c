/* SPDX-License-Identifier: 0BSD */
/* tar(1): making archives, looking into them, and getting files out again */
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <regex.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "archive.h"

enum {
	LONG = 256, ACLS, NO_ACLS, B64, CHROOT, CLAMP, CLEAR, EXCLUDE, VCS, FFLAGS,
	NO_FFLAGS, FORMAT, GID, GNAME, GROUP, GRZIP, HELP, ZEROS, INCLUDE, KEEP_NEWER,
	LRZIP, LZ4, LZIP, LZMA, LZOP, MODE, MTIME, NEWER, NEWER_MTIME, NEWER_THAN,
	NEWER_MTIME_THAN, NODUMP, NOTHING, NUL, NO_SPARSE, NO_SAFE, NO_OWNER, NO_PERMS,
	NO_XATTRS, NUMERIC, OLDER, OLDER_MTIME, OLDER_THAN, OLDER_MTIME_THAN, ONE_DISK,
	OPTIONS, OWNER, PASSWORD, POSIX, SAFE, SAME_OWNER, STRIP, TOTALS, UID, UNAME,
	PROGRAM, UU, VERSION, XATTRS, ZSTD
};

static const struct option longs[] = {
	{ "absolute-paths", 'P', false }, { "acls", ACLS, false },
	{ "append", 'r', false }, { "auto-compress", 'a', false },
	{ "b64encode", B64, false }, { "block-size", 'b', true },
	{ "blocking-factor", 'b', true }, { "bunzip2", 'j', false },
	{ "bzip", 'j', false }, { "bzip2", 'j', false }, { "cd", 'C', true },
	{ "check-links", 'l', false }, { "chroot", CHROOT, false },
	{ "clamp-mtime", CLAMP, false },
	{ "clear-nochange-fflags", CLEAR, false }, { "compress", 'Z', false },
	{ "confirmation", 'w', false }, { "create", 'c', false },
	{ "dereference", 'L', false }, { "directory", 'C', true },
	{ "exclude", EXCLUDE, true }, { "exclude-from", 'X', true },
	{ "exclude-vcs", VCS, false }, { "extract", 'x', false },
	{ "fast-read", 'q', false }, { "fflags", FFLAGS, false }, { "file", 'f', true },
	{ "files-from", 'T', true }, { "format", FORMAT, true }, { "gid", GID, true },
	{ "gname", GNAME, true }, { "group", GROUP, true }, { "grzip", GRZIP, false },
	{ "gunzip", 'z', false }, { "gzip", 'z', false }, { "help", HELP, false },
	{ "hfsCompression", NOTHING, false }, { "ignore-zeros", ZEROS, false },
	{ "include", INCLUDE, true }, { "insecure", 'P', false },
	{ "interactive", 'w', false }, { "keep-newer-files", KEEP_NEWER, false },
	{ "keep-old-files", 'k', false }, { "list", 't', false },
	{ "lrzip", LRZIP, false }, { "lz4", LZ4, false }, { "lzip", LZIP, false },
	{ "lzma", LZMA, false }, { "lzop", LZOP, false },
	{ "mac-metadata", NOTHING, false }, { "mode", MODE, true },
	{ "modification-time", 'm', false }, { "mtime", MTIME, true },
	{ "newer", NEWER, true }, { "newer-ctime", NEWER, true },
	{ "newer-ctime-than", NEWER_THAN, true },
	{ "newer-mtime", NEWER_MTIME, true },
	{ "newer-mtime-than", NEWER_MTIME_THAN, true },
	{ "newer-than", NEWER_THAN, true }, { "no-acls", NO_ACLS, false },
	{ "no-fflags", NO_FFLAGS, false }, { "no-mac-metadata", NOTHING, false },
	{ "no-read-sparse", NO_SPARSE, false }, { "no-recursion", 'n', false },
	{ "no-safe-writes", NO_SAFE, false }, { "no-same-owner", NO_OWNER, false },
	{ "no-same-permissions", NO_PERMS, false }, { "no-xattrs", NO_XATTRS, false },
	{ "nodump", NODUMP, false }, { "nopreserveHFSCompression", NOTHING, false },
	{ "norecurse", 'n', false }, { "null", NUL, false },
	{ "numeric-owner", NUMERIC, false }, { "older", OLDER, true },
	{ "older-ctime", OLDER, true }, { "older-ctime-than", OLDER_THAN, true },
	{ "older-mtime", OLDER_MTIME, true },
	{ "older-mtime-than", OLDER_MTIME_THAN, true },
	{ "older-than", OLDER_THAN, true }, { "one-file-system", ONE_DISK, false },
	{ "options", OPTIONS, true }, { "owner", OWNER, true },
	{ "passphrase", PASSWORD, true }, { "posix", POSIX, false },
	{ "preserve-permissions", 'p', false }, { "read-full-blocks", 'B', false },
	{ "read-sparse", NOTHING, false }, { "safe-writes", SAFE, false },
	{ "same-owner", SAME_OWNER, false }, { "same-permissions", 'p', false },
	{ "strip-components", STRIP, true }, { "to-stdout", 'O', false },
	{ "totals", TOTALS, false }, { "uid", UID, true }, { "uname", UNAME, true },
	{ "uncompress", 'Z', false }, { "unlink", 'U', false },
	{ "unlink-first", 'U', false }, { "update", 'u', false },
	{ "use-compress-program", PROGRAM, true }, { "uuencode", UU, false },
	{ "verbose", 'v', false }, { "version", VERSION, false },
	{ "xattrs", XATTRS, false }, { "xz", 'J', false }, { "zstd", ZSTD, false },
	{ NULL, 0, false }
};

struct pattern {
	const char *text;
	bool found;
	struct pattern *next;
};

struct change {				/* -s /old/new/ */
	regex_t old;
	char *new;
	bool all, print, again, links, hard, files;
	struct change *next;
};

static char mode;
static int verbose;
static bool ask, check_links, zero_names, to_stdout, totals, clamp, fast, absolute;
static struct pattern *in, *ex;
static struct change *changes;
static int strip;
static int64_t uid = -1, gid = -1;
static const char *uname, *gname, *mode_change;
static struct stamp mtime, after_m, after_c, before_m, before_c;
static struct writer *out;
static struct walk walker;
static struct stat archive_is;
static struct table old_times;		/* For -u */
static uint64_t files_done;

/* ---- Being asked how far it is ---- */

static volatile sig_atomic_t asked;

static void
on_info(int number)
{
	(void)number;
	asked = 1;
}

static void
tell(const char *path)
{
	asked = 0;
	warnx("%ju files so far; now %s", (uintmax_t)files_done, path);
}

/* ---- Which ones ---- */

static void
pattern_add(struct pattern **to, const char *s)
{
	struct pattern *p = get(sizeof(*p));

	while (*to)
		to = &(*to)->next;
	p->text = s;
	*to = p;
}

/* A file with a name in each line. Returns NULL at the end. */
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

static FILE *
names_open(const char *path)
{
	FILE *f = strcmp(path, "-") ? fopen(path, "re") : stdin;

	if (!f)
		die("%s: %s", path, strerror(errno));
	return f;
}

static void
patterns_from(struct pattern **to, const char *path)
{
	FILE *f = names_open(path);
	char *s;

	while ((s = name_read(f)))
		pattern_add(to, s);
	if (f != stdin)
		(void)fclose(f);
}

static bool
is_left_out(const char *path)
{
	for (const struct pattern *p = ex; p; p = p->next)
		if (matches(p->text, path, true))
			return true;
	return false;
}

static bool
is_chosen(const char *path)
{
	bool found = !in;

	if (is_left_out(path))
		return false;
	for (struct pattern *p = in; p; p = p->next)
		if (matches(p->text, path, false)) {
			if (fast && p->found)
				continue;
			found = p->found = true;
		}
	return found;
}

static bool
later(const struct stamp *a, const struct stamp *b)
{
	return a->s > b->s || (a->s == b->s && a->ns > b->ns);
}

static bool
in_time(struct stamp m, struct stamp c)
{
	if (!c.set)
		c = m;
	return !(after_m.set && !later(&m, &after_m)) &&
	    !(after_c.set && !later(&c, &after_c)) &&
	    !(before_m.set && !later(&before_m, &m)) &&
	    !(before_c.set && !later(&before_c, &c));
}

/* ---- Changes to names ---- */

static void
change_add(const char *s)
{
	char between = *s, *old, *p;
	struct change *c = get(sizeof(*c)), **to = &changes;
	const char *end = s + 1;
	int e;

	while (*end && (*end != between || end[-1] == '\\'))
		end++;
	if (!between || !*end)
		die("-s %s: it has to look like /old/new/", s);
	old = copy_n(s + 1, (size_t)(end - s - 1));
	p = copy(end + 1);
	c->new = p;
	while (*p && (*p != between || (p > c->new && p[-1] == '\\')))
		p++;
	if (!*p)
		die("-s %s: it has to look like /old/new/", s);
	*p++ = '\0';
	c->links = c->hard = c->files = true;
	for (; *p; p++)
		switch (*p) {
		case 'g': c->all = true; break;
		case 'p': c->print = true; break;
		case 'b': c->again = true; break;
		case 'h': c->hard = true; break;
		case 'H': c->hard = false; break;
		case 'r': c->files = true; break;
		case 'R': c->files = false; break;
		case 's': c->links = true; break;
		case 'S': c->links = false; break;
		default: die("-s %s: there's no \"%c\"", s, *p);
		}
	if ((e = regcomp(&c->old, old, 0))) {
		char why[256];

		(void)regerror(e, &c->old, why, sizeof(why));
		die("-s %s: %s", s, why);
	}
	free(old);
	while (*to)
		to = &(*to)->next;
	*to = c;
}

static void
change_name(char **name, char what)
{
	for (const struct change *c = changes; c; c = c->next) {
		struct bytes b = { 0 };
		const char *s = *name;
		regmatch_t m[10];
		bool did = false;

		if (!(what == 'r' ? c->files : what == 'h' ? c->hard : c->links))
			continue;
		while (!regexec(&c->old, s, KNOWN(m), m, s == *name ? 0 : REG_NOTBOL)) {
			did = true;
			bytes_add(&b, s, (size_t)m[0].rm_so);
			for (const char *p = c->new; *p; p++) {
				int i = -1;

				if (*p == '~')
					i = 0;
				else if (*p == '\\' && p[1] >= '1' && p[1] <= '9')
					i = *++p - '0';
				else if (*p == '\\' && p[1])
					p++;
				if (i < 0)
					bytes_add(&b, p, 1);
				else if (m[i].rm_so >= 0)
					bytes_add(&b, s + m[i].rm_so, (size_t)(
					    m[i].rm_eo - m[i].rm_so));
			}
			s += m[0].rm_eo;
			if (!c->all || !*s)
				break;
			if (m[0].rm_eo == m[0].rm_so)
				bytes_add(&b, s++, 1);
		}
		if (!did)
			continue;
		bytes_add(&b, s, strlen(s) + 1);
		if (c->print)
			(void)fprintf(stderr, "%s >> %s\n", *name, b.p);
		free(*name);
		*name = (char *)b.p;
		/* The first one that fits is the only one. */
		if (!c->again)
			return;
	}
}

static bool
strip_name(char **name)
{
	const char *s = *name;
	char *new;

	for (int i = 0; i < strip; i++) {
		s = strchr(s, '/');
		if (!s)
			return false;
		s++;
	}
	if (!*s)
		return false;
	new = copy(s);
	free(*name);
	*name = new;
	return true;
}

/* Like chmod(1): u+x,go=r, or a number */
static mode_t
mode_apply(const char *s, mode_t was)
{
	mode_t m = was & ALLPERMS;
	char *end;
	unsigned long v = strtoul(s, &end, 8);

	if (*s && !*end)
		return (was & S_IFMT) | ((mode_t)v & ALLPERMS);
	while (*s) {
		mode_t who = 0;

		for (;; s++)
			if (*s == 'u')
				who |= S_ISUID | 0700;
			else if (*s == 'g')
				who |= S_ISGID | 0070;
			else if (*s == 'o')
				who |= 0007;
			else if (*s == 'a')
				who |= S_ISUID | S_ISGID | 0777;
			else
				break;
		if (!who)
			who = S_ISUID | S_ISGID | 0777;
		if (!strchr("+-=", *s) || !*s)
			die("--mode: \"%s\" isn't right", mode_change);
		while (*s && strchr("+-=", *s)) {
			char how = *s++;
			mode_t what = 0;

			for (;; s++)
				if (*s == 'r')
					what |= 0444;
				else if (*s == 'w')
					what |= 0222;
				else if (*s == 'x')
					what |= 0111;
				else if (*s == 'X')
					what |= S_ISDIR(was) || was & 0111 ? 0111 : 0;
				else if (*s == 's')
					what |= S_ISUID | S_ISGID;
				else if (*s == 't')
					what |= S_ISVTX;
				else if (*s == 'u')
					what |= (m >> 6 & 7) * 0111;
				else if (*s == 'g')
					what |= (m >> 3 & 7) * 0111;
				else if (*s == 'o')
					what |= (m & 7) * 0111;
				else
					break;
			what &= who | S_ISVTX;
			if (how == '+')
				m |= what;
			else if (how == '-')
				m &= ~what;
			else
				m = (m & ~who) | what;
		}
		if (*s == ',')
			s++;
		else if (*s)
			die("--mode: \"%s\" isn't right", mode_change);
	}
	return (was & S_IFMT) | m;
}

/* All that was asked to be different. Returns false if nothing is left of the name. */
static bool
change_all(struct entry *e)
{
	change_name(&e->path, 'r');
	if (!*e->path)
		return false;
	if (e->link)
		change_name(&e->link, e->hard ? 'h' : 's');
	if (strip && (!strip_name(&e->path) || (e->hard && !strip_name(&e->link))))
		return false;
	if (!absolute) {
		char *s = path_inside(e->path);

		free(e->path);
		e->path = s;
		if (e->hard) {
			s = path_inside(e->link);
			free(e->link);
			e->link = s;
		}
	}
	if (uid >= 0) {
		e->uid = uid;
		if (!uname && mode != 't') {
			struct passwd *pw = mode == 'x' ? NULL : getpwuid((uid_t)uid);

			set_text(&e->uname, pw ? pw->pw_name : NULL);
		}
	}
	if (gid >= 0) {
		e->gid = gid;
		if (!gname && mode != 't') {
			struct group *gr = mode == 'x' ? NULL : getgrgid((gid_t)gid);

			set_text(&e->gname, gr ? gr->gr_name : NULL);
		}
	}
	if (uname)
		set_text(&e->uname, *uname ? uname : NULL);
	if (gname)
		set_text(&e->gname, *gname ? gname : NULL);
	if (mode_change)
		e->mode = mode_apply(mode_change, e->mode);
	if (mtime.set && (!clamp || later(&e->mtime, &mtime)))
		e->mtime = mtime;
	return true;
}

static bool
allowed(const char *what, const char *path)
{
	char *question = text("%s '%s'? ", what, path), *answer = ask_line(question);
	bool yes = answer && (*answer == 'y' || *answer == 'Y');

	free(question);
	free(answer);
	return yes;
}

/* ---- Making ---- */

static void
say(FILE *f, char what, const struct entry *e)
{
	char *name = safe(e->path);

	(void)fprintf(f, "%c ", what);
	if (verbose > 1)
		show_long(f, e, false);
	(void)fputs(name, f);
	free(name);
}

static void
add(struct entry *e, struct reader *r)
{
	if (asked)
		tell(e->path);
	files_done++;
	if (ask && !allowed("add", e->path))
		return;
	if (!change_all(e))
		return;
	if (verbose) {
		say(stderr, 'a', e);
		(void)fputc('\n', stderr);
	}
	put_entry(out, e, r);
}

static enum want
want(const char *path, const struct stat *st)
{
	struct stamp m = { st->st_mtim.tv_sec, (int32_t)st->st_mtim.tv_nsec, true };
	struct stamp c = { st->st_ctim.tv_sec, (int32_t)st->st_ctim.tv_nsec, true };

	if (is_left_out(path))
		return NOT;
	if (S_ISREG(st->st_mode) && st->st_dev == archive_is.st_dev &&
	    st->st_ino == archive_is.st_ino && archive_is.st_ino) {
		complain("%s: that's the archive itself", path);
		return NOT;
	}
	if (!in_time(m, c) || (in && !is_chosen(path)))
		return ONLY_BELOW;
	if (mode == 'u') {
		char *inside = absolute ? copy(path) : path_inside(path);
		size_t n = strlen(inside);
		const struct slot *s;

		while (n > 1 && inside[n - 1] == '/')
			inside[--n] = '\0';
		s = table_at(&old_times, inside);
		free(inside);
		if (s->n && m.s <= (int64_t)s->n - 1)
			return ONLY_BELOW;
	}
	return WANTED;
}

static struct reader *
open_archive(const char *path, const char *program)
{
	int fd = strcmp(path, "-") ? open(path, O_RDONLY | O_CLOEXEC) : STDIN_FILENO;
	struct in *from;
	struct reader *r;

	if (fd < 0)
		die("%s: %s", path, strerror(errno));
	from = in_file(fd, path);
	r = reader_open(program ? in_program(from, program) : in_unpack(from), false);
	if (r->error)
		die("%s: %s", path, r->error);
	return r;
}

static void
add_archive(const char *path)
{
	struct reader *r = open_archive(path, NULL);
	struct entry e = { 0 };
	int k;

	while ((k = r->next(r, &e)) > 0) {
		if (is_chosen(e.path) && in_time(e.mtime, e.ctime))
			add(&e, r);
		entry_clear(&e);
	}
	if (k < 0)
		complain("%s: %s", path, r->error);
	reader_close(r);
}

static void
add_name(const char *path)
{
	if (*path == '@')
		add_archive(path + 1);
	else
		walk(&walker, path);
}

static void
go_to(const char *folder)
{
	if (chdir(folder))
		die("%s: %s", folder, strerror(errno));
}

static void
add_all(char **argv, const char *names, const char *folder)
{
	FILE *f = names ? names_open(names) : NULL;

	if (folder)
		go_to(folder);
	if (f) {
		char *s;

		while ((s = name_read(f))) {
			if (!zero_names && !strncmp(s, "-C", 2)) {
				if (s[2])
					go_to(s + 2);
				else {
					free(s);
					if (!(s = name_read(f)))
						die("%s: there's no folder after -C",
						    names);
					go_to(s);
				}
			} else
				walk(&walker, s);
			free(s);
		}
		if (f != stdin)
			(void)fclose(f);
	}
	for (; *argv; argv++)
		if (!strncmp(*argv, "-C", 2)) {
			if (argv[0][2])
				go_to(*argv + 2);
			else if (argv[1])
				go_to(*++argv);
			else
				die("-C needs a folder");
		} else
			add_name(*argv);
	if (check_links)
		walk_missing(&walker);
}

static void
make_done(void)
{
	uint64_t n = out->out->n;

	writer_close(out);
	if (totals)
		(void)fprintf(stderr, "Total bytes written: %ju\n", (uintmax_t)n);
}

/* What the end of a name says: "a.tar.bz2.uu" */
static bool
suffixes(const char *path, const char **format, const char **kind, const char **coded)
{
	static const struct { const char *end, *format, *kind; } known[] = {
		{ ".tar", "paxr", NULL }, { ".tgz", "paxr", "gz" },
		{ ".taz", "paxr", "gz" }, { ".tbz", "paxr", "bz2" },
		{ ".tbz2", "paxr", "bz2" }, { ".tz2", "paxr", "bz2" },
		{ ".txz", "paxr", "xz" }, { ".tlz", "paxr", "lzma" },
		{ ".tzst", "paxr", "zst" }, { ".taZ", "paxr", "Z" },
		{ ".tZ", "paxr", "Z" }, { ".zip", "zip", NULL }, { ".jar", "zip", NULL },
		{ ".7z", "7zip", NULL }, { ".cpio", "cpio", NULL }, { ".a", "ar", NULL },
		{ ".ar", "ar", NULL }, { ".gz", NULL, "gz" }, { ".bz2", NULL, "bz2" },
		{ ".xz", NULL, "xz" }, { ".lzma", NULL, "lzma" }, { ".lz", NULL, "lz" },
		{ ".lz4", NULL, "lz4" }, { ".zst", NULL, "zst" }, { ".Z", NULL, "Z" },
		{ ".lzo", NULL, "lzo" }, { ".uu", NULL, "uu" }, { ".b64", NULL, "b64" }
	};
	char *s = copy(path);
	const char *new_format = NULL, *new_kind = NULL, *new_coded = NULL;
	bool any = false;

	for (;;) {
		size_t n = strlen(s), i;

		for (i = 0; i < KNOWN(known); i++) {
			size_t k = strlen(known[i].end);

			if (n > k && !strcmp(s + n - k, known[i].end)) {
				s[n - k] = '\0';
				break;
			}
		}
		if (i == KNOWN(known))
			break;
		any = true;
		if (known[i].format) {
			new_format = known[i].format;
			if (known[i].kind)
				new_kind = known[i].kind;
			break;
		}
		if (strcmp(known[i].kind, "uu") && strcmp(known[i].kind, "b64"))
			new_kind = known[i].kind;
		else
			new_coded = known[i].kind;
	}
	free(s);
	if (!any)
		return false;
	if (new_format)
		*format = new_format;
	*kind = new_kind;
	*coded = new_coded;
	return true;
}

static void
walker_start(void)
{
	walker.want = want;
	walker.file = add;
	walker.links = out->links;
	walker.holes = walker.holes && out->sparse;
}

static void
make(char **argv, const char *path, const char *names, const char *folder,
    const char *format, const char *kind, const char *program, const char *coded, size_t block)
{
	int fd = STDOUT_FILENO;
	struct out *o;
	bool plain;

	if (!*argv && !names)
		die("what's to go into it? There are no files or folders in the command");
	if (strcmp(path, "-")) {
		fd = open(path, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
		if (fd < 0)
			die("%s: %s", path, strerror(errno));
	} else if (isatty(fd))
		die("an archive isn't for the screen: -f says where it goes");
	if (fstat(fd, &archive_is) || !S_ISREG(archive_is.st_mode))
		archive_is.st_ino = 0;
	/* Tapes and pipes get whole blocks. */
	plain = !archive_is.st_ino && !kind && !program && !coded;
	o = out_file(fd, path, block, plain);
	if (coded)
		o = out_text(o, !strcmp(coded, "b64"), "-");
	if (program)
		o = out_program(o, program);
	else if (kind)
		o = pack_open(o, kind);
	out = writer_open(o, format ? format : "paxr");
	walker_start();
	add_all(argv, names, folder);
	make_done();
}

/* -r and -u: after the last one in an archive that's there already */
static void
append(char **argv, const char *path, const char *names, const char *folder,
    const char *format, size_t block)
{
	struct entry e = { 0 };
	struct reader *r;
	struct in *from;
	uint64_t end = 0;
	int fd, k;

	if (!strcmp(path, "-"))
		die("only an archive in a file can get more files");
	fd = open(path, O_RDWR | O_CREAT | O_CLOEXEC, 0666);
	if (fd < 0 || fstat(fd, &archive_is))
		die("%s: %s", path, strerror(errno));
	if (!S_ISREG(archive_is.st_mode))
		die("%s: only an archive in a file can get more files", path);
	if (archive_is.st_size) {
		from = in_file(dup(fd), path);
		r = reader_open(in_unpack(from), false);
		if (r->error)
			die("%s: %s", path, r->error);
		if (r->in != from)
			die("%s: it's packed (%s), and can't get more files that way",
			    path, r->in->name);
		while ((k = r->next(r, &e)) > 0) {
			size_t n = strlen(e.path);
			struct slot *s;

			while (n > 1 && e.path[n - 1] == '/')
				e.path[--n] = '\0';
			s = table_at(&old_times, e.path);
			if (e.mtime.s >= 0)
				s->n = (uint64_t)e.mtime.s + 1;
			entry_clear(&e);
		}
		if (k < 0)
			die("%s: %s", path, r->error);
		if (!(end = r->end) && strcmp(r->format, "empty"))
			die("%s: an archive of this kind can't get more files: %s",
			    path, r->format);
		if (!format && !strncmp(r->format, "GNU", 3))
			format = "gnutar";
		else if (!format && !strcmp(r->format, "POSIX ustar"))
			format = "paxr";
		reader_close(r);
	}
	if (ftruncate(fd, (off_t)end) || lseek(fd, (off_t)end, SEEK_SET) < 0)
		die("%s: %s", path, strerror(errno));
	out = writer_open(out_file(fd, path, block, false), format ? format : "paxr");
	walker_start();
	add_all(argv, names, folder);
	make_done();
}

/* ---- Looking, and getting out ---- */

static void
show(const struct entry *e)
{
	FILE *f = to_stdout ? stderr : stdout;
	char *name = safe(e->path), *link = e->link ? safe(e->link) : NULL;

	if (verbose)
		show_long(f, e, false);
	(void)fputs(name, f);
	if (verbose && link)
		(void)fprintf(f, e->hard ? " link to %s" : " -> %s", link);
	(void)fputc('\n', f);
	free(name);
	free(link);
}

static void
packed_with(const struct in *i, FILE *f)
{
	bool any = false;

	for (; i->from; i = i->from) {
		(void)fprintf(f, "%s%s", any ? ", " : "", i->name);
		any = true;
	}
	if (!any)
		(void)fputs("none", f);
}

static void
use(const char *path, const char *program, struct extract *x, const char *folder)
{
	struct reader *r = open_archive(path, program);
	struct entry e = { 0 };
	int k = 0;

	if (folder)
		go_to(folder);
	for (;;) {
		const char *bad = NULL;

		entry_clear(&e);
		if (fast && in) {	/* Once each was there, that's all. */
			bool all = true;

			for (const struct pattern *p = in; p; p = p->next)
				all &= p->found;
			if (all)
				break;
		}
		if ((k = r->next(r, &e)) <= 0)
			break;
		if (asked)
			tell(e.path);
		files_done++;
		if (!is_chosen(e.path) || !in_time(e.mtime, e.ctime))
			continue;
		if (mode == 't') {
			if (!change_all(&e))
				continue;
			show(&e);
			if (to_stdout && !put_data(STDOUT_FILENO, &e, r))
				continue;
			continue;
		}
		if (!change_all(&e))
			continue;
		if (ask && !allowed("extract", e.path))
			continue;
		if (verbose) {
			say(stderr, 'x', &e);
			(void)fflush(stderr);
		}
		if (to_stdout)
			(void)put_data(STDOUT_FILENO, &e, r);
		else
			bad = extract(x, &e, r);
		if (bad) {
			char *name = safe(e.path);

			if (verbose)
				(void)fprintf(stderr, ": %s", bad);
			else
				warnx("%s: %s", name, bad);
			free(name);
			status = 1;
		}
		if (verbose)
			(void)fputc('\n', stderr);
	}
	entry_clear(&e);
	if (mode == 'x')
		extract_end(x);
	if (k < 0)
		complain("%s: %s", path, r->error);
	if (mode == 't' && verbose > 1) {
		(void)printf("Archive Format: %s,  Compression: ", r->format);
		packed_with(r->in, stdout);
		(void)printf("\n");
	}
	reader_close(r);
	if (k >= 0)
		for (const struct pattern *p = in; p; p = p->next)
			if (!p->found)
				complain("%s: Not found in archive", p->text);
	if (fflush(stdout))
		die("%s", strerror(errno));
}

/* ---- The command ---- */

static _Noreturn void
usage(bool asked_for)
{
	(void)fprintf(asked_for ? stdout : stderr,
	    "usage: tar -cf archive files...      make one (-z -j -J --zstd: packed)\n"
	    "       tar -tf archive [patterns]    what's in it? (-v: more about it)\n"
	    "       tar -xf archive [patterns]    get it out\n"
	    "       tar -rf archive files...      add to it (-u: only newer ones)\n"
	    "Some options: -v says each name, -C folder goes there first, -a goes by the\n"
	    "name of the archive, -k leaves files that are there alone, -p keeps all\n"
	    "permissions, -O writes to the output, --exclude pattern leaves some out.\n"
	    "See tar(1).\n");
	exit(asked_for ? 0 : 1);
}

static void
mode_set(char c)
{
	if (mode && mode != c)
		die("only one of -c, -r, -t, -u, and -x is possible");
	mode = c;
}

static struct stamp
stamp_get(const char *s, bool file, bool changed)
{
	struct stamp t;
	struct stat st;

	if (!file) {
		if (!time_read(s, &t))
			die("\"%s\" isn't a time that's known here", s);
		return t;
	}
	if (stat(s, &st))
		die("%s: %s", s, strerror(errno));
	t.s = changed ? st.st_ctim.tv_sec : st.st_mtim.tv_sec;
	t.ns = (int32_t)(changed ? st.st_ctim.tv_nsec : st.st_mtim.tv_nsec);
	t.set = true;
	return t;
}

static int64_t
id_get(const char *s)
{
	char *end;
	long long v = strtoll(s, &end, 10);

	if (!*s || *end || v < 0)
		die("\"%s\" isn't a number", s);
	return v;
}

/* name, name:number, or number */
static void
owner_get(char *s, const char **name, int64_t *id, bool group)
{
	char *number = strchr(s, ':');

	if (number)
		*number++ = '\0';
	else if (*s && strspn(s, "0123456789") == strlen(s)) {
		*id = id_get(s);
		*name = "";
		return;
	}
	*name = s;
	if (number)
		*id = id_get(number);
	else if (group) {
		struct group *gr = getgrnam(s);

		if (gr)
			*id = (int64_t)gr->gr_gid;
	} else {
		struct passwd *pw = getpwnam(s);

		if (pw)
			*id = (int64_t)pw->pw_uid;
	}
}

int
tar_main(int argc, char **argv)
{
	static const char *const vcs[] = { "CVS", ".cvsignore", "RCS", "SCCS", ".svn",
	    ".git", ".gitignore", ".gitattributes", ".gitmodules", ".hg", ".hgignore",
	    ".hgtags", ".bzr", ".bzrignore", ".bzrtags", ".arch-ids", "{arch}", "=RELEASE-ID",
	    "=meta-update", "=update", "_darcs" };
	struct words w = { .argv = argv + 1, .options = longs,
	    .letters = "Aab:BC:cf:HhI:JjkLlmnOoPpqrSs:T:tUuvW:wX:xyZz" };
	const char *path = getenv("TAPE"), *kind = NULL, *program = NULL, *coded = NULL;
	const char *format = NULL, *names = NULL, *folder = NULL;
	struct extract x = { .base = AT_FDCWD, .secure = true, .times = true };
	const char *options = "", *more;
	bool root = !geteuid(), by_name = false, ustar = false;
	bool into = false, no_owner = false;
	size_t block = 20 * 512;
	int c;
	struct sigaction act = { .sa_handler = on_info, .sa_flags = SA_RESTART };

	if (argc > 1 && argv[1][0] != '-') {	/* tar xvf ... */
		w.bundled = argv[1];
		w.argv++;
	}
	set.threads = 1;
	x.modes = x.owners = x.acls = x.fflags = x.notes = root;
	walker = (struct walk){ .recurse = true, .holes = true, .notes = true,
	    .acls = true, .fflags = true };
	if (!path || !*path)
#ifdef __FreeBSD__
		path = "/dev/sa0";
#else
		path = "/dev/st0";
#endif

	while ((c = words_next(&w)) != -1) {
		char *v = w.value;

		switch (c) {
		case 'c': case 'r': case 't': case 'u': case 'x':
			mode_set((char)c);
			break;
		case 'a': by_name = true; break;
		case 'b': {
			int64_t n = id_get(v);

			if (!n || n > 8192)
				die("-b: that's from 1 to 8192");
			block = (size_t)n * 512;
			break;
		}
		case 'A': case 'B': case NOTHING: break;
		case 'C':
			/* More than one: each from where the one before led to */
			folder = folder && *v != '/' ? text("%s/%s", folder, v) : v;
			break;
		case 'f': path = v; break;
		case 'H': walker.follow_first = true; break;
		case 'h': case 'L': walker.follow = true; break;
		case 'I': case 'T': names = v; break;
		case 'J': kind = "xz"; break;
		case 'j': case 'y': kind = "bz2"; break;
		case 'z': kind = "gz"; break;
		case 'Z': kind = "Z"; break;
		case GRZIP: kind = "grz"; break;
		case LRZIP: kind = "lrz"; break;
		case LZ4: kind = "lz4"; break;
		case LZIP: kind = "lz"; break;
		case LZMA: kind = "lzma"; break;
		case LZOP: kind = "lzo"; break;
		case ZSTD: kind = "zst"; break;
		case PROGRAM: program = v; break;
		case UU: coded = "uu"; break;
		case B64: coded = "b64"; break;
		case 'k': x.keep = true; break;
		case KEEP_NEWER: x.keep_newer = true; break;
		case 'l': check_links = true; break;
		case 'm': x.times = false; break;
		case 'n': walker.recurse = false; break;
		case 'O': to_stdout = true; break;
		case 'o': ustar = true; break;
		case 'P': absolute = true; x.secure = false; break;
		case 'p': x.modes = x.acls = x.fflags = x.notes = true; break;
		case NO_PERMS: x.modes = x.acls = x.fflags = x.notes = false; break;
		case 'q': fast = true; break;
		case 'S': x.holes = true; break;
		case 's': change_add(v); break;
		case 'U': x.unlink = true; break;
		case 'v': verbose++; break;
		case 'w': ask = true; break;
		case 'X': patterns_from(&ex, v); break;
		case EXCLUDE: pattern_add(&ex, v); break;
		case VCS:
			for (size_t i = 0; i < KNOWN(vcs); i++)
				pattern_add(&ex, vcs[i]);
			break;
		case INCLUDE: pattern_add(&in, v); break;
		case ACLS: x.acls = walker.acls = true; break;
		case NO_ACLS: x.acls = walker.acls = false; break;
		case FFLAGS: x.fflags = walker.fflags = true; break;
		case NO_FFLAGS: x.fflags = walker.fflags = false; break;
		case XATTRS: x.notes = walker.notes = true; break;
		case NO_XATTRS: x.notes = walker.notes = false; break;
		case CHROOT: into = true; break;
		case CLAMP: clamp = true; break;
		case CLEAR: x.clear = true; break;
		case FORMAT: format = v; break;
		case POSIX: format = "pax"; break;
		case GID: gid = id_get(v); break;
		case UID: uid = id_get(v); break;
		case GNAME: gname = v; break;
		case UNAME: uname = v; break;
		case GROUP: owner_get(v, &gname, &gid, true); break;
		case OWNER: owner_get(v, &uname, &uid, false); break;
		case NUMERIC: uname = gname = ""; x.numeric = true; break;
		case MODE: mode_change = v; (void)mode_apply(v, 0); break;
		case MTIME: mtime = stamp_get(v, false, false); break;
		case NEWER: after_c = stamp_get(v, false, true); break;
		case NEWER_THAN: after_c = stamp_get(v, true, true); break;
		case NEWER_MTIME: after_m = stamp_get(v, false, false); break;
		case NEWER_MTIME_THAN: after_m = stamp_get(v, true, false); break;
		case OLDER: before_c = stamp_get(v, false, true); break;
		case OLDER_THAN: before_c = stamp_get(v, true, true); break;
		case OLDER_MTIME: before_m = stamp_get(v, false, false); break;
		case OLDER_MTIME_THAN: before_m = stamp_get(v, true, false); break;
		case NODUMP: walker.nodump = true; break;
		case NUL: zero_names = true; break;
		case NO_SPARSE: walker.holes = false; break;
		case SAFE: x.safe = true; break;
		case NO_SAFE: x.safe = false; break;
		case SAME_OWNER: x.owners = true; break;
		case NO_OWNER: no_owner = true; break;
		case ONE_DISK: walker.one_disk = true; break;
		case OPTIONS: options = text("%s,%s", options, v); break;
		case PASSWORD: set.password = v; break;
		case STRIP: strip = (int)id_get(v); break;
		case TOTALS: totals = true; break;
		case ZEROS: set.ignore_zeros = true; break;
		case HELP: usage(true);
		case VERSION:
			(void)printf("tar, bryairBSD (does what bsdtar 3.7 does)\n");
			return 0;
		default: usage(false);
		}
	}
	if (!mode) {
		warnx("what should it do? One of -c, -r, -t, -u, and -x says it");
		usage(false);
	}
	set.ask = ask_password;
	more = getenv(mode == 'x' || mode == 't' ? "TAR_READER_OPTIONS" :
	    "TAR_WRITER_OPTIONS");
	if (more)
		options_read(more);
	options_read(options);
	x.mask = umask(0);
	(void)umask(x.mask);
#ifdef SIGINFO
	(void)sigaction(SIGINFO, &act, NULL);
#endif
	(void)sigaction(SIGUSR1, &act, NULL);

	if (mode == 'x' || mode == 't') {
		if (no_owner || (ustar && mode == 'x'))
			x.owners = false;
		if (ustar)
			x.acls = false;
		if (names)
			patterns_from(&in, names);
		for (; *w.argv; w.argv++)
			pattern_add(&in, *w.argv);
		if (into) {
			if (folder)
				go_to(folder);
			folder = NULL;
			/* The names of owners are looked up in there, then. */
			if (chroot("."))
				die("can't go into it for good: %s", strerror(errno));
		}
		use(path, program, &x, folder);
	} else {
		const char *by = NULL;

		if (ustar)
			format = "ustar";
		if (by_name && strcmp(path, "-"))
			(void)suffixes(path, &by, &kind, &coded);
		if (!format)
			format = by;
		if (mode == 'c')
			make(w.argv, path, names, folder, format, kind, program, coded,
			    block);
		else
			append(w.argv, path, names, folder, format, block);
	}
	return status;
}
