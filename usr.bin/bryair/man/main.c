/* SPDX-License-Identifier: 0BSD */
/*
 * Shows manual pages, and finds them: man, mandoc, manpath, apropos, whatis and makewhatis are
 * all this program.
 */
#include <sys/param.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#ifdef __FreeBSD__
#include <sys/sysctl.h>
#endif
#include <sys/utsname.h>
#include <sys/wait.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <locale.h>
#include <regex.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "find.h"
#include "gz.h"
#include "man.h"

#ifndef SYSTEM
#define SYSTEM	"bryairBSD"
#endif
#define SECTIONS "1:8:2:3:3lua:n:4:5:6:7:9:l"

enum { MAN, MANDOC, APROPOS, WHATIS };

/* How much is told about problems, and what the program ends with then */
enum { STYLE = 1, WARNING, ERROR, UNKNOWN, BAD_USE, NO_SYSTEM, NEVER };

int talk;

static struct {
	const char *type;	/* -T */
	const char *os;
	const char *encoding;
	const char *css, *href_man, *href_include;
	const char *tag;
	const char *pager;
	int width, indent, language;
	bool fragment, toc, tagged;
	int level;		/* -W */
	bool stop, lint;
} set = { .type = "locale", .level = NEVER };

/* The page that's being read */
static const char *reading;
static int worst;

static void
say_problem(int level, const char *fmt, va_list ap, int line)
{
	static const char *const names[] = { "", "STYLE", "WARNING", "ERROR", "UNSUPP" };
	FILE *to = set.lint ? stdout : stderr;

	if (level < set.level)
		return;
	if (level > worst)
		worst = level;
	fprintf(to, "mandoc: %s:", reading ? reading : "<stdin>");
	if (line)
		fprintf(to, "%d:2:", line);
	fprintf(to, " %s: ", names[level]);
	vfprintf(to, fmt, ap);
	putc('\n', to);
}

void
complain(int line, const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	say_problem(ERROR, fmt, ap, line);
	va_end(ap);
}

static void
warning(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	say_problem(WARNING, fmt, ap, 0);
	va_end(ap);
}

const char *
about_volume(const char *section)
{
	static const char *const all[] = {
		"General Commands", "System Calls", "Library Functions", "Kernel Interfaces",
		"File Formats", "Games", "Miscellaneous Information", "System Manager's",
		"Kernel Developer's"
	};
	static char s[80];

	if (!section)
		return NULL;
	if (!strcmp(section, "3lua"))
		return "Lua Library Functions Manual";
	if (section[0] < '1' || section[0] > '9' || section[1])
		return NULL;
	snprintf(s, sizeof(s), SYSTEM " %s Manual", all[section[0] - '1']);
	return s;
}

static char *
everything(int fd, size_t *n)
{
	struct buf b = { 0 };
	char part[16384];
	ssize_t r;

	while ((r = read(fd, part, sizeof(part))) > 0)
		add(&b, part, (size_t)r);
	if (r < 0) {
		int why = errno;

		free(b.s);
		errno = why;
		return NULL;
	}
	add(&b, "", 0);
	*n = b.n;
	return b.s;
}

/* What gzip doesn't make has programs of its own. */
static char *
unpacked(const char *path, const char *with, size_t *n)
{
	int to[2], status;
	char *s;
	pid_t pid;

	if (pipe(to))
		err(NO_SYSTEM, "pipe");
	if ((pid = fork()) < 0)
		err(NO_SYSTEM, "fork");
	if (!pid) {
		dup2(to[1], STDOUT_FILENO);
		close(to[0]);
		close(to[1]);
		execlp(with, with, "-dc", "--", path, (char *)NULL);
		err(NO_SYSTEM, "%s", with);
	}
	close(to[1]);
	s = everything(to[0], n);
	close(to[0]);
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	if (!WIFEXITED(status) || WEXITSTATUS(status)) {
		free(s);
		errno = EIO;
		return NULL;
	}
	return s;
}

static bool
all_utf8(const char *s, size_t n, bool *any)
{
	*any = false;
	for (size_t i = 0; i < n; i++) {
		unsigned char c = (unsigned char)s[i];
		size_t more = c < 0x80 ? 0 : c >= 0xc2 && c < 0xe0 ? 1 : c >= 0xe0 && c < 0xf0 ? 2 :
		    c >= 0xf0 && c < 0xf5 ? 3 : 9;

		if (!more)
			continue;
		*any = true;
		for (size_t k = 1; k <= more; k++)
			if (i + k >= n || ((unsigned char)s[i + k] & 0xc0) != 0x80)
				return false;
		return true;		/* The first one tells. */
	}
	return true;
}

/* .\" -*- coding: latin-1 -*- */
static bool
says_latin(const char *s, bool *said)
{
	*said = false;
	for (int i = 0; i < 2 && *s; i++) {
		size_t n = strcspn(s, "\n");
		char *line = copy(s, n), *at = strstr(line, "-*-");

		if (at && (at = strcasestr(at, "coding:"))) {
			at += 7;
			at += strspn(at, " \t");
			*said = true;
			if (!strncasecmp(at, "utf", 3) || !strncasecmp(at, "us-ascii", 8)) {
				free(line);
				return false;
			}
			free(line);
			return true;
		}
		free(line);
		s += n + (s[n] != '\0');
	}
	return false;
}

static char *
to_utf8(char *s, size_t *n)
{
	struct buf b = { 0 };
	bool any, said, latin;
	size_t from = 0;

	if (*n >= 3 && !memcmp(s, "\xef\xbb\xbf", 3)) {
		from = 3;
		latin = false;
	} else if (set.encoding) {
		latin = !strcasecmp(set.encoding, "iso-8859-1");
	} else {
		latin = says_latin(s, &said);
		if (!said)
			latin = !all_utf8(s, *n, &any);
	}
	if (!latin && !from)
		return s;
	for (size_t i = from; i < *n; i++) {
		if (latin)
			add_rune(&b, (unsigned char)s[i]);
		else
			addc(&b, s[i]);
	}
	add(&b, "", 0);
	free(s);
	*n = b.n;
	return b.s;
}

/* NULL is what comes in. */
char *
read_page_file(const char *path, size_t *n)
{
	int fd = path ? open(path, O_RDONLY) : STDIN_FILENO;
	const unsigned char *u;
	char *s;
	struct stat st;

	if (fd < 0)
		return NULL;
	if (path && !fstat(fd, &st) && S_ISDIR(st.st_mode)) {
		close(fd);
		errno = EISDIR;
		return NULL;
	}
	s = everything(fd, n);
	if (path)
		close(fd);
	if (!s)
		return NULL;
	u = (const unsigned char *)s;
	if (*n > 2 && u[0] == 0x1f && u[1] == 0x8b) {
		char *out = gunzip(s, *n, n);

		free(s);
		if (!(s = out)) {
			errno = EIO;
			return NULL;
		}
	} else if (path && *n > 4 && (!memcmp(s, "\x28\xb5\x2f\xfd", 4) || !memcmp(s, "BZh", 3) ||
	    !memcmp(s, "\xfd" "7zX", 4))) {
		const char *with = *s == 'B' ? "bzip2" : *s == '\x28' ? "zstd" : "xz";

		free(s);
		if (!(s = unpacked(path, with, n)))
			return NULL;
	}
	return to_utf8(s, n);
}

/* Pages with .so are only another name for one. Its path begins where the man1 and so on are. */
static char *
load_other(const char *name, size_t *n)
{
	char path[PATH_MAX], dir[PATH_MAX], *slash, *s;

	if (!reading || strlen(reading) >= sizeof(dir))
		return read_page_file(name, n);
	strcpy(dir, reading);
	for (int up = 0; up < 4; up++) {
		slash = strrchr(dir, '/');
		if (slash)
			*slash = '\0';
		else
			strcpy(dir, ".");
		snprintf(path, sizeof(path), "%s/%s", dir, name);
		if ((s = read_page_file(path, n)))
			return s;
		strlcat(path, ".gz", sizeof(path));
		if ((s = read_page_file(path, n)))
			return s;
		if (!slash)
			break;
	}
	return NULL;
}

/* Everything before these isn't part of the page. */
static bool
begins_page(const struct line *l)
{
	static const char *const all[] = { "Dd", "Dt", "TH", "SH", "Sh" };

	if (l->kind == L_TEXT)
		return l->text[strspn(l->text, " ")] != '\0';
	if (l->kind != L_MACRO)
		return true;
	for (size_t i = 0; i < COUNT(all); i++)
		if (!strcmp(l->name, all[i]))
			return true;
	return false;
}

static void
lay_out(struct out *o, char *s, size_t n, struct about *a)
{
	struct line l;
	struct roff *r = roff_open(s, n, o->to == &html ? "html" : o->utf8 ? "utf8" : "ascii",
	    load_other);
	bool any;

	o->roff = r;
	while ((any = roff_line(r, &l)) && !begins_page(&l))
		;
	if (any) {
		bool bsd = l.kind == L_MACRO && l.name[0] == 'D';

		if (set.language ? set.language == 'd' : bsd)
			mdoc(o, r, &l, a);
		else
			man7(o, r, &l, a);
	}
	equations_end();
	roff_close(r);
}

static void
free_about(struct about *a)
{
	free(a->title);
	free(a->section);
	free(a->date);
	free(a->os);
	free(a->arch);
	free(a->volume);
	memset(a, 0, sizeof(*a));
}

bool
read_keys(const char *path, struct keys *k)
{
	const char *was = reading;
	char none[] = "";
	struct about a = { .os_default = none };
	struct out o = { .width = 78, .indent = 5 };
	size_t n;
	char *s;

	reading = path;
	if (!(s = read_page_file(path, &n))) {
		reading = was;
		return false;
	}
	keys_begin(&o, k);
	lay_out(&o, s, n, &a);
	keys_end(&o);
	free(o.buf.s);
	free_about(&a);
	reading = was;
	return true;
}

static bool
locale_is_utf8(void)
{
	static const char *const names[] = { "LC_ALL", "LC_CTYPE", "LANG" };

	for (size_t i = 0; i < COUNT(names); i++) {
		const char *s = getenv(names[i]);

		if (s && *s)
			return strcasestr(s, "utf-8") || strcasestr(s, "utf8");
	}
	return false;
}

static bool
is_cat(const char *path)
{
	const char *base = path ? strrchr(path, '/') : NULL;

	if (!base)
		return false;
	while (base > path && base[-1] != '/')
		base--;
	return !strncmp(base, "cat", 3) && base[3] >= '0' && base[3] <= '9';
}

/* One page, added to what there is */
static bool
show(const char *path, struct buf *to)
{
	bool web = !strcmp(set.type, "html");
	struct out o = { .to = web ? &html : &paper, .width = set.width, .indent = set.indent,
	    .fragment = set.fragment, .toc = set.toc };
	static char os[200];
	struct about a = { 0 };
	struct utsname u;
	size_t n;
	char *s;

	worst = 0;
	reading = path;
	if (!(s = read_page_file(path, &n)))
		return false;
	if (set.os)
		snprintf(os, sizeof(os), "%s", set.os);
	else if (!uname(&u))
		snprintf(os, sizeof(os), "%s %s", u.sysname, u.release);
	a.os_default = os;
	o.utf8 = web || !strcmp(set.type, "utf8") || (!strcmp(set.type, "locale") && locale_is_utf8());
	only_ascii = !o.utf8;
	if (set.css)
		o.css = copy(set.css, strlen(set.css));
	if (set.href_include)
		o.href_include = copy(set.href_include, strlen(set.href_include));
	if (set.href_man)
		o.href_man = copy(set.href_man, strlen(set.href_man));
	if (to->n && !web) {
		addc(to, '\n');
		for (int i = 0; i < set.width; i++)
			addc(to, '-');
		adds(to, "\n\n");
	}
	if (is_cat(path)) {
		add(to, s, n);
		free(s);
	} else {
		lay_out(&o, s, n, &a);
		if (!a.title)
			warning("there's no title, .Dt or .TH");
		if (!(set.stop && worst >= set.level) && !set.lint)
			add(to, o.buf.s ? o.buf.s : "", o.buf.n);
	}
	free(o.buf.s);
	free(o.css);
	free(o.href_man);
	free(o.href_include);
	free_about(&a);
	return true;
}

static int
terminal_width(void)
{
	struct winsize w;
	const char *s = getenv("COLUMNS");

	if (!ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) && w.ws_col)
		return w.ws_col;
	return s && atoi(s) > 0 ? atoi(s) : 80;
}

static bool
write_out(int fd, const char *s, size_t n)
{
	while (n) {
		ssize_t w = write(fd, s, n);

		if (w < 0 && errno == EINTR)
			continue;
		if (w < 0)
			return false;
		s += w;
		n -= (size_t)w;
	}
	return true;
}

/* Marks for patterns mean themselves, and a word is what an entry begins with. */
static char *
search_for(const char *term)
{
	struct buf b = { 0 };

	adds(&b, "+/^ *");
	for (; *term; term++) {
		if (strchr("\\.[]*^$+?(){}|", *term))
			addc(&b, '\\');
		addc(&b, *term);
	}
	add(&b, "", 0);
	return b.s;
}

/* To the terminal, page by page */
static int
give_out(const struct buf *b, bool paged)
{
	const char *pager = set.pager;
	int from[2], status;
	char *tag = NULL;
	pid_t pid;

	fflush(stdout);
	if (!paged) {
		if (!write_out(STDOUT_FILENO, b->s ? b->s : "", b->n) && errno != EPIPE)
			err(NO_SYSTEM, "stdout");
		return 0;
	}
	if (!pager)
		pager = getenv("MANPAGER");
	if ((!pager || !*pager) && getenv("MANCOLOR"))
		pager = "less -sR";
	if (!pager || !*pager)
		pager = getenv("PAGER");
	if (!pager || !*pager)
		pager = "less -s";
	if (set.tag && !strncmp(pager, "less", 4))
		tag = search_for(set.tag);
	if (pipe(from))
		err(NO_SYSTEM, "pipe");
	signal(SIGPIPE, SIG_IGN);
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	if ((pid = fork()) < 0)
		err(NO_SYSTEM, "fork");
	if (!pid) {
		char all[4096];

		signal(SIGPIPE, SIG_DFL);
		signal(SIGINT, SIG_DFL);
		signal(SIGQUIT, SIG_DFL);
		dup2(from[0], STDIN_FILENO);
		close(from[0]);
		close(from[1]);
		if (!getenv("LESSCHARSET") && locale_is_utf8())
			setenv("LESSCHARSET", "utf-8", 1);
		snprintf(all, sizeof(all), "%s%s", pager, tag ? " \"$1\"" : "");
		execl("/bin/sh", "sh", "-c", all, "sh", tag, (char *)NULL);
		_exit(127);
	}
	close(from[0]);
	write_out(from[1], b->s ? b->s : "", b->n);
	close(from[1]);
	while (waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
	free(tag);
	return WIFEXITED(status) ? WEXITSTATUS(status) : 1;
}

/* Widths that weren't given are for the terminal, if there's one. */
static void
choose_width(bool paged)
{
	const char *s = getenv("MANWIDTH");
	int wide = paged ? terminal_width() : 80;

	if (!set.width && s && *s) {
		if (!strcmp(s, "tty") && paged)
			set.width = wide - 1;
		else if (atoi(s) > 0)
			set.width = atoi(s);
	}
	if (!set.indent)
		set.indent = wide < 66 ? 3 : 5;
	if (!set.width)
		set.width = wide < 79 ? wide - 1 : 78;
	if (set.width < 20)
		set.width = 20;
	if (set.width > 2000)
		set.width = 2000;
}

static void
output_options(char *s)
{
	char *one, *value;

	while ((one = strsep(&s, ","))) {
		if ((value = strchr(one, '=')))
			*value++ = '\0';
		if (!strcmp(one, "fragment") && !value) {
			set.fragment = true;
		} else if (!strcmp(one, "toc") && !value) {
			set.toc = true;
		} else if (!strcmp(one, "tag")) {
			set.tagged = true;
			set.tag = value;
		} else if (!strcmp(one, "noval") || (!strcmp(one, "paper") && value)) {
			;
		} else if (!value || !*value) {
			errx(BAD_USE, "-O %s: there's no such option, or its value is missing", one);
		} else if (!strcmp(one, "width") && atoi(value) > 0) {
			set.width = atoi(value);
		} else if (!strcmp(one, "indent") && atoi(value) >= 0) {
			set.indent = atoi(value);
		} else if (!strcmp(one, "style")) {
			set.css = value;
		} else if (!strcmp(one, "man")) {
			set.href_man = value;
		} else if (!strcmp(one, "includes")) {
			set.href_include = value;
		} else {
			errx(BAD_USE, "-O %s: there's no such option", one);
		}
	}
}

static void
output_type(const char *s)
{
	static const char *const other[] = { "man", "markdown", "pdf", "ps", "tree" };

	for (size_t i = 0; i < COUNT(other); i++)
		if (!strcmp(s, other[i]))
			errx(BAD_USE, "-T %s: only ascii, utf8, html and lint are here", s);
	if (!strcmp(s, "lint")) {
		set.lint = true;
		set.level = STYLE;
	} else if (strcmp(s, "ascii") && strcmp(s, "utf8") && strcmp(s, "locale") &&
	    strcmp(s, "html")) {
		errx(BAD_USE, "-T %s: there's no such output", s);
	}
	set.type = copy(s, strlen(s));
}

static void
warning_level(char *s)
{
	static const struct { const char *name; int level; } all[] = {
		{ "all", STYLE }, { "base", STYLE }, { "style", STYLE }, { "warning", WARNING },
		{ "error", ERROR }, { "unsupp", UNKNOWN }, { "openbsd", STYLE }, { "netbsd", STYLE },
	};
	char *one;

	while ((one = strsep(&s, ","))) {
		size_t i;

		if (!strcmp(one, "stop")) {
			set.stop = true;
			if (set.level == NEVER)
				set.level = WARNING;
			continue;
		}
		for (i = 0; i < COUNT(all); i++)
			if (!strcmp(one, all[i].name))
				break;
		if (i == COUNT(all))
			errx(BAD_USE, "-W %s: there's no such level", one);
		set.level = all[i].level;
	}
}

static void
usage(int program)
{
	static const char *const how[] = {
		"man [-adhlo] [-w] [-M path] [-P pager] [-S sections] [-m arch[:machine]]\n"
		"           [section] page|file ...\n"
		"       man -K | -f | -k expression ...",
		"mandoc [-ac] [-I os=name] [-K encoding] [-mdoc | -man] [-O options]\n"
		"              [-T output] [-W level] [file ...]",
		"apropos [-afk] [-C file] [-M path] [-m path] [-O key] [-S arch] [-s section]\n"
		"               expression ...",
		"whatis [-afk] [-C file] [-M path] [-m path] [-O key] [-S arch] [-s section]\n"
		"              name ...",
	};

	fprintf(stderr, "usage: %s\n", how[program]);
	exit(program == MANDOC ? BAD_USE : 1);
}

/* lang_country.charset, lang.charset, lang, and en.charset */
static void
add_locales(struct words *w)
{
	static const char *const names[] = { "LC_ALL", "LC_CTYPE", "LANG" };
	const char *s = NULL, *dot;
	char t[200];
	size_t n;

	for (size_t i = 0; i < COUNT(names) && !(s && *s); i++)
		s = getenv(names[i]);
	if (!s || !*s || strchr(s, '/') || !strcmp(s, "C") || !strcmp(s, "POSIX"))
		return;
	dot = strchr(s, '.');
	n = strcspn(s, "_.");
	words_add(w, s, strlen(s));
	if (dot && dot != s + n) {
		snprintf(t, sizeof(t), "%.*s%s", (int)n, s, dot);
		words_add(w, t, strlen(t));
	}
	words_add(w, s, n);
	if (dot) {
		snprintf(t, sizeof(t), "en%s", dot);
		words_add(w, t, strlen(t));
	}
}

static const char *
this_machine(const char *env, const char *name)
{
	static char s[2][64];
	static int which;
	const char *given = getenv(env);
	struct utsname u;

	which = !which;
	if (given && *given)
		return given;
#ifdef __FreeBSD__
	size_t n = sizeof(s[0]);

	if (!sysctlbyname(name, s[which], &n, NULL, 0))
		return s[which];
#else
	(void)name;
#endif
	snprintf(s[which], sizeof(s[which]), "%s", uname(&u) ? "" : u.machine);
	return s[which];
}

struct query {
	const char *dirs, *more, *conf, *arch, *key;
	struct words sections;
	bool where, all;
};

static void
query_dirs(const struct query *q, struct words *dirs)
{
	if (q->more)
		man_dirs(dirs, q->more, q->conf, false);
	man_dirs(dirs, q->dirs, q->conf, false);
}

/* Full text, line by line as it is in the file */
static bool
has_text(const char *path, regex_t *is, int n)
{
	size_t size;
	char *s = read_page_file(path, &size), *p = s, *line;
	bool found = false;

	if (!s)
		return false;
	while (!found && (line = strsep(&p, "\n")))
		for (int i = 0; i < n && !found; i++)
			found = !regexec(&is[i], line, 0, NULL, 0);
	free(s);
	return found;
}

/* Shows pages, or only where they are */
static int
show_all(struct words *files, bool where, bool paged)
{
	struct buf b = { 0 };
	int code = 0, most = 0, pager;

	if (where) {
		for (int i = 0; i < files->n; i++)
			puts(files->s[i]);
		return 0;
	}
	choose_width(paged);
	for (int i = 0; i < files->n; i++) {
		if (!show(files->s[i], &b)) {
			fprintf(stderr, "%s: %s: %s\n", getprogname(), files->s[i], strerror(errno));
			code = BAD_USE;
			continue;
		}
		if (worst > most)
			most = worst;
		if (set.stop && worst >= set.level)
			break;
	}
	if (b.n) {
		pager = give_out(&b, paged);
		code = code ? code : pager;
	}
	free(b.s);
	return code ? code : most;
}

/* What apropos and whatis do */
static int
search(const struct query *q, char **words, int n, bool whole, bool paged)
{
	struct words dirs = { 0 }, files = { 0 };
	struct expression *e = expression_read(words, n, whole);
	struct index x = { 0 };
	char path[PATH_MAX];
	int found = 0, code = 0;

	query_dirs(q, &dirs);
	for (int i = 0; i < dirs.n; i++)
		index_read(&x, dirs.s[i]);
	index_sort(&x);
	for (int i = 0; i < x.n; i++) {
		struct about_page *p = &x.page[i];
		struct buf b = { 0 };

		if (q->sections.n && !words_has(&q->sections, p->section))
			continue;
		if (q->arch && *p->arch && strcasecmp(p->arch, q->arch))
			continue;
		if (!expression_fits(e, p))
			continue;
		found++;
		snprintf(path, sizeof(path), "%s/%s", p->dir, p->file);
		if (q->where || q->all) {
			words_add(&files, path, strlen(path));
			continue;
		}
		if (q->key && strcmp(q->key, "Nd")) {
			struct keys k = { 0 };

			read_keys(path, &k);
			for (int j = 0; j < k.n; j++)
				if (!strcmp(k.key[j].name, q->key)) {
					adds(&b, b.n ? " # " : "");
					adds(&b, k.key[j].value);
				}
			add(&b, "", 0);
			for (size_t j = 0; j < b.n; j++)
				if (b.s[j] == '\n')
					b.s[j] = ' ';
			keys_free(&k);
		}
		index_print(p, b.s);
		free(b.s);
	}
	if (files.n)
		code = show_all(&files, q->where, paged);
	else if (!found)
		for (int i = 0; i < n; i++)
			if (whole || n == 1)
				fprintf(stderr, "%s: nothing appropriate\n", words[i]);
	index_free(&x);
	words_free(&files);
	words_free(&dirs);
	return found ? code : 1;
}

static int
search_text(const struct query *q, const char *sections, char **words, int n, bool paged)
{
	struct words dirs = { 0 }, files = { 0 }, in = { 0 };
	regex_t is[n];
	int code = 1;

	for (int i = 0; i < n; i++) {
		char why[200];
		int failed = regcomp(&is[i], words[i], REG_EXTENDED | REG_NOSUB);

		if (failed) {
			regerror(failed, &is[i], why, sizeof(why));
			errx(1, "%s: %s", words[i], why);
		}
	}
	words_split(&in, sections, ":");
	query_dirs(q, &dirs);
	for (int i = 0; i < dirs.n; i++) {
		struct index x = { 0 };

		index_read(&x, dirs.s[i]);
		index_sort(&x);
		for (int s = 0; s < in.n; s++)
			for (int j = 0; j < x.n; j++) {
				char path[PATH_MAX];

				if (strcmp(x.page[j].section, in.s[s]))
					continue;
				snprintf(path, sizeof(path), "%s/%s", dirs.s[i], x.page[j].file);
				if (!has_text(path, is, n))
					continue;
				code = 0;
				if (q->where)
					puts(path);
				else
					words_add(&files, path, strlen(path));
			}
		index_free(&x);
	}
	if (files.n)
		code = show_all(&files, false, paged);
	for (int i = 0; i < n; i++)
		regfree(&is[i]);
	words_free(&dirs);
	words_free(&in);
	words_free(&files);
	return code;
}

static bool
is_section(const char *s, const struct words *known)
{
	return words_has(known, s) || (*s >= '1' && *s <= '9' && strlen(s) < 6 &&
	    (!s[1] || letter_of(s[1])));
}

/* name(section) and name.section work as well, as that's how pages write it. */
static bool
with_section(struct wanted *w, const char *page, struct words *found)
{
	size_t n = strlen(page);
	const char *at = page + n;
	struct words was = w->sections;

	while (at > page && at[-1] != '(' && at[-1] != '.')
		at--;
	if (at < page + 2 || !*at)
		return false;
	memset(&w->sections, 0, sizeof(w->sections));
	words_add(&w->sections, at, at[-1] == '(' && page[n - 1] == ')' ?
	    (size_t)(page + n - 1 - at) : (size_t)(page + n - at));
	if (*w->sections.s[0] >= '1' && *w->sections.s[0] <= '9') {
		char *name = copy(page, (size_t)(at - 1 - page));

		find_page(w, name, found);
		free(name);
	}
	words_free(&w->sections);
	w->sections = was;
	return found->n > 0;
}

static int
find_and_show(const struct query *q, const char *sections, const char *arch, const char *machine,
    bool local, char **page, int n, bool paged)
{
	struct wanted w = { .arch = arch, .machine = machine, .all = q->all, .talk = talk };
	struct words files = { 0 };
	int code = 0;

	words_split(&w.sections, SECTIONS, ":");
	if (n > 1 && is_section(*page, &w.sections)) {
		sections = *page++;
		n--;
	}
	words_free(&w.sections);
	words_split(&w.sections, sections, ":,");
	if (local)
		add_locales(&w.locales);
	query_dirs(q, &w.dirs);
	if (set.tagged && !set.tag)
		set.tag = *page;
	for (int i = 0; i < n; i++) {
		struct words found = { 0 };

		if (strchr(page[i], '/')) {
			if (access(page[i], R_OK)) {
				warn("%s", page[i]);
				code = 1;
			} else {
				words_add(&files, page[i], strlen(page[i]));
			}
			continue;
		}
		find_page(&w, page[i], &found);
		if (!found.n && !with_section(&w, page[i], &found)) {
			fprintf(stderr, "No manual entry for %s\n", page[i]);
			code = 1;
		}
		for (int j = 0; j < found.n; j++)
			if (!words_has(&files, found.s[j]))
				words_add(&files, found.s[j], strlen(found.s[j]));
		words_free(&found);
	}
	if (files.n && !talk) {
		int shown = show_all(&files, q->where, paged);

		code = code ? code : shown;
	} else if (talk) {
		for (int i = 0; i < files.n; i++)
			printf("found %s\n", files.s[i]);
	}
	words_free(&files);
	words_free(&w.sections);
	words_free(&w.locales);
	words_free(&w.dirs);
	return code;
}

/* man, mandoc, apropos and whatis have most options in common. */
static int
pages(int program, int argc, char **argv)
{
	static const char *const options[] = {
		"C:I:KM:O:P:S:T:W:acdfhklm:op:s:tw",
		"C:I:K:M:O:P:S:T:W:acfhklm:s:w",
		"C:I:K:M:O:S:T:W:acfhklm:s:w",
		"C:I:K:M:O:S:T:W:acfhklm:s:w",
	};
	struct query q = { 0 };
	const char *sections = getenv("MANSECT"), *arch = NULL, *machine = NULL;
	char *out_key = NULL, *colon;
	bool copies = program == MANDOC, local = true, terminal = isatty(STDOUT_FILENO), paged;
	int c, mode = program == APROPOS ? 'k' : program == WHATIS ? 'f' : program == MANDOC ? 'l' : 0;

	if (!sections || !*sections)
		sections = SECTIONS;
	while ((c = getopt(argc, argv, options[program])) != -1) {
		switch (c) {
		case 'C':
			q.conf = optarg;
			break;
		case 'I':
			if (strncmp(optarg, "os=", 3))
				errx(BAD_USE, "-I %s: only os=NAME is known", optarg);
			set.os = optarg + 3;
			break;
		case 'K':
			if (program == MAN) {
				mode = 'K';
				break;
			}
			if (strcasecmp(optarg, "utf-8") && strcasecmp(optarg, "us-ascii") &&
			    strcasecmp(optarg, "iso-8859-1"))
				errx(BAD_USE, "-K %s: there's no such encoding", optarg);
			set.encoding = optarg;
			break;
		case 'M':
			q.dirs = optarg;
			break;
		case 'O':
			out_key = optarg;
			break;
		case 'P':
			set.pager = optarg;
			break;
		case 'S':
			if (program == MAN)
				sections = optarg;
			else
				q.arch = optarg;
			break;
		case 'T':
			output_type(optarg);
			break;
		case 'W':
			warning_level(optarg);
			break;
		case 'a':
			q.all = true;
			if (program == MANDOC)
				copies = false;
			break;
		case 'c':
			copies = true;
			break;
		case 'd':
			talk++;
			break;
		case 'f':
		case 'k':
		case 'l':
			mode = c;
			break;
		case 'm':
			if (program == MAN) {
				arch = optarg;
				if ((colon = strchr(optarg, ':'))) {
					*colon = '\0';
					machine = colon + 1;
				}
			} else if (program == MANDOC && (!strcmp(optarg, "doc") || !strcmp(optarg, "an"))) {
				set.language = *optarg;
			} else if (program != MANDOC || mode != 'l') {
				q.more = optarg;
			}
			break;
		case 'o':
			local = false;
			break;
		case 'p':	/* Tables and equations always work. */
			break;
		case 's':
			if (program == MAN)
				sections = optarg;
			else
				words_split(&q.sections, optarg, ":,");
			break;
		case 't':
			errx(1, "-t: pages for printers can't be made here. "
			    "\"install groff\" has programs that can");
		case 'w':
			q.where = true;
			break;
		case 'h':
		default:
			usage(program);
		}
	}
	argc -= optind;
	argv += optind;
	if (out_key) {
		if ((mode == 'k' || mode == 'f') && !q.all && strncmp(out_key, "tag", 3))
			q.key = out_key;
		else
			output_options(out_key);
	}
	if (program == MAN && mode != 'l' && !set.width)
		signal(SIGPIPE, SIG_IGN);
	paged = (terminal || (set.pager && program == MAN)) && !copies && !set.lint && !q.where;
	if (mode == 'k' || mode == 'f') {
		if (!argc)
			usage(program);
		return search(&q, argv, argc, mode == 'f', paged);
	}
	if (mode == 'K') {
		if (!argc)
			usage(program);
		return search_text(&q, sections, argv, argc, paged);
	}
	if (mode == 'l') {
		struct words files = { 0 };
		int code;

		for (int i = 0; i < argc; i++)
			words_add(&files, argv[i], strlen(argv[i]));
		if (!argc) {
			struct buf b = { 0 };

			if (program == MAN)
				usage(program);
			choose_width(paged);
			if (!show(NULL, &b))
				err(NO_SYSTEM, "stdin");
			code = give_out(&b, paged);
			free(b.s);
			return code ? code : worst;
		}
		if (set.tagged && !set.tag)
			set.tag = *argv;
		code = show_all(&files, q.where, paged);
		words_free(&files);
		return code;
	}
	if (!argc && q.where) {
		struct words dirs = { 0 };

		query_dirs(&q, &dirs);
		for (int i = 0; i < dirs.n; i++)
			printf("%s%s", i ? ":" : "", dirs.s[i]);
		putchar('\n');
		words_free(&dirs);
		return 0;
	}
	if (!argc) {
		fprintf(stderr, "What manual page do you want?\n");
		return 1;
	}
	if (!machine)
		machine = arch ? "" : this_machine("MACHINE", "hw.machine");
	if (!arch)
		arch = this_machine("MACHINE_ARCH", "hw.machine_arch");
	return find_and_show(&q, sections, arch, machine, local, argv, argc, paged);
}

static int
manpath(int argc, char **argv)
{
	struct words w = { 0 };
	bool locales = false, quiet = false;
	const char *env;
	int c;

	while ((c = getopt(argc, argv, "Ldq")) != -1) {
		if (c == 'L') {
			locales = true;
		} else if (c == 'd') {
			talk++;
		} else if (c == 'q') {
			quiet = true;
		} else {
			fprintf(stderr, "usage: manpath [-Ldq]\n");
			return 1;
		}
	}
	env = getenv(locales ? "MANLOCALES" : "MANPATH");
	if (locales && env && *env) {
		if (!quiet)
			warnx("(Warning: MANLOCALES environment variable set)");
		puts(env);
		return 0;
	}
	if (locales)
		man_locales(&w, NULL);
	else
		man_dirs(&w, NULL, NULL, !quiet);
	for (int i = 0; i < w.n; i++)
		printf("%s%s", i ? ":" : "", w.s[i]);
	if (w.n || !locales)
		putchar('\n');
	words_free(&w);
	return 0;
}

/* Where a file is from a directory on. Files that are gone can still be taken out. */
static const char *
from_dir(const char *dir, const char *file, char *path)
{
	char whole[PATH_MAX], real[PATH_MAX], *base;
	size_t n = strlen(dir);

	for (int from = 0; from < 2; from++) {
		if (from)
			snprintf(whole, sizeof(whole), "%s/%s", dir, file);
		else
			snprintf(whole, sizeof(whole), "./%s", file);
		if (!from && *file == '/')
			memmove(whole, whole + 2, strlen(whole) - 1);
		base = strrchr(whole, '/');
		*base++ = '\0';
		if (realpath(*whole ? whole : "/", real) && !strncmp(real, dir, n) && real[n] == '/') {
			snprintf(path, PATH_MAX, "%s/%s", real + n + 1, base);
			return path;
		}
	}
	return NULL;
}

static int
makewhatis(int argc, char **argv)
{
	struct words dirs = { 0 };
	const char *conf = NULL, *one = NULL;
	char real[PATH_MAX], path[PATH_MAX];
	bool all = false, dry = false, check = false, tell = false;
	int c, mode = 0, code = 0;

	while ((c = getopt(argc, argv, "aC:Dd:LnpQT:tu:")) != -1) {
		switch (c) {
		case 'a':
			all = true;
			break;
		case 'C':
			conf = optarg;
			break;
		case 'D':
			talk++;
			break;
		case 'd':
		case 'u':
			mode = c;
			one = optarg;
			break;
		case 'n':
			dry = true;
			break;
		case 'p':
			tell = true;
			break;
		case 'L':
		case 'Q':	/* It never has more than that. */
		case 'T':
			break;
		case 't':
			check = true;
			break;
		default:
			fprintf(stderr, "usage: makewhatis [-aDnpQ] [-T utf8] [-C file]\n"
			    "       makewhatis [-aDnpQ] [-T utf8] dir ...\n"
			    "       makewhatis [-DnpQ] [-T utf8] -d dir [file ...]\n"
			    "       makewhatis [-Dnp] [-T utf8] -u dir [file ...]\n"
			    "       makewhatis [-DQ] -t file ...\n");
			return BAD_USE;
		}
	}
	argc -= optind;
	argv += optind;
	if (check || tell) {
		set.level = WARNING;
		set.lint = check;
	}
	if (check) {
		for (int i = 0; i < argc; i++) {
			struct keys k = { 0 };
			bool named = false, about = false;

			if (!read_keys(argv[i], &k)) {
				warn("%s", argv[i]);
				code = NO_SYSTEM;
				continue;
			}
			for (int j = 0; j < k.n; j++) {
				named |= !strcmp(k.key[j].name, "Nm");
				about |= !strcmp(k.key[j].name, "Nd");
			}
			reading = argv[i];
			if (!named)
				warning("there's no name");
			if (!about)
				warning("there's no line that says what it's about");
			keys_free(&k);
		}
		return code;
	}
	if (mode) {
		struct index x = { 0 };

		if (!realpath(one, real))
			err(NO_SYSTEM, "%s", one);
		if (!index_load(&x, real) && mode == 'd' && !argc)
			index_make(&x, real, all);
		for (int i = 0; i < argc; i++) {
			if (!from_dir(real, argv[i], path)) {
				warnx("%s: not in %s", argv[i], real);
				code = BAD_USE;
				continue;
			}
			index_drop(&x, path);
			if (mode == 'u') {
				if (talk)
					printf("Deleting %s/%s\n", real, path);
			} else if (!index_add(&x, real, path)) {
				warnx("%s: can't be read, or isn't a manual page", argv[i]);
			}
		}
		if (dry)
			for (int i = 0; i < x.n; i++)
				index_print(&x.page[i], NULL);
		else if (!index_write(&x, real))
			code = NO_SYSTEM;
		index_free(&x);
		return code;
	}
	for (int i = 0; i < argc; i++) {
		if (!realpath(argv[i], real)) {
			warn("%s", argv[i]);
			code = NO_SYSTEM;
			continue;
		}
		words_add(&dirs, real, strlen(real));
	}
	if (!argc)
		man_dirs(&dirs, NULL, conf, false);
	for (int i = 0; i < dirs.n; i++) {
		struct index x = { 0 };

		if (!index_make(&x, dirs.s[i], all)) {
			warnx("%s: not a directory", dirs.s[i]);
			code = NO_SYSTEM;
			continue;
		}
		if (dry) {
			index_sort(&x);
			for (int j = 0; j < x.n; j++)
				index_print(&x.page[j], NULL);
		} else if (!index_write(&x, dirs.s[i])) {
			code = NO_SYSTEM;
		}
		index_free(&x);
	}
	words_free(&dirs);
	return code;
}

int
main(int argc, char **argv)
{
	const char *name = getprogname();
	int code;

	setlocale(LC_CTYPE, "C.UTF-8");
	if (!strcmp(name, "manpath"))
		code = manpath(argc, argv);
	else if (!strcmp(name, "makewhatis"))
		code = makewhatis(argc, argv);
	else
		code = pages(!strcmp(name, "apropos") ? APROPOS : !strcmp(name, "whatis") ? WHATIS :
		    !strncmp(name, "man", 3) && strcmp(name, "man") ? MANDOC : MAN, argc, argv);
	if (fflush(stdout) || ferror(stdout))
		return NO_SYSTEM;
	return code;
}
