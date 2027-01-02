/* SPDX-License-Identifier: 0BSD */
/* Finds pages by their name, and by what they're about. */
#include <sys/param.h>
#include <sys/stat.h>

#include <dirent.h>
#include <err.h>
#include <errno.h>
#include <glob.h>
#include <regex.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "find.h"
#include "man.h"

#define CONF		"/etc/man.conf"
#define MORE_CONF	"/usr/local/etc/man.d/*.conf"
#define INDEX		"mandoc.db"
/* FreeBSD had a file with the same name that's something else. */
#define FIRST_LINE	"# Manual pages: names, section, architecture, file, and about"

void
words_add(struct words *w, const char *s, size_t n)
{
	if (!(w->s = realloc(w->s, ((size_t)w->n + 1) * sizeof(*w->s))))
		err(6, NULL);
	w->s[w->n++] = copy(s, n);
}

bool
words_has(const struct words *w, const char *s)
{
	for (int i = 0; i < w->n; i++)
		if (!strcmp(w->s[i], s))
			return true;
	return false;
}

void
words_split(struct words *w, const char *s, const char *at)
{
	while (*s) {
		size_t n = strcspn(s, at);

		if (n)
			words_add(w, s, n);
		s += n + (s[n] != '\0');
	}
}

void
words_free(struct words *w)
{
	for (int i = 0; i < w->n; i++)
		free(w->s[i]);
	free(w->s);
	memset(w, 0, sizeof(*w));
}

static bool
is_dir(const char *path)
{
	struct stat st;

	return !stat(path, &st) && S_ISDIR(st.st_mode);
}

static void
add_dir(struct words *w, const char *path, const char *why)
{
	char real[PATH_MAX];

	if (!realpath(path, real) || !is_dir(real)) {
		if (talk > 1)
			printf("  no %s\n", path);
		return;
	}
	if (words_has(w, real))
		return;
	if (talk)
		printf("  %s, from %s\n", real, why);
	words_add(w, real, strlen(real));
}

static void read_conf(const char *, struct words *, struct words *, struct words *, int);

static void
read_confs(const char *pattern, struct words *dirs, struct words *locales, int deep)
{
	glob_t g;

	if (!glob(pattern, 0, NULL, &g)) {
		for (size_t i = 0; i < g.gl_pathc; i++)
			read_conf(g.gl_pathv[i], dirs, locales, NULL, deep);
		globfree(&g);
	}
}

/* Lines have a name and a value. Others say which programs to use, and there's only us now. */
static void
read_conf(const char *path, struct words *dirs, struct words *locales, struct words *confs,
    int deep)
{
	FILE *f = fopen(path, "r");
	char *line = NULL;
	size_t room = 0;

	if (!f)
		return;
	if (talk)
		printf("reading %s\n", path);
	while (getline(&line, &room, f) != -1) {
		char *name = line + strspn(line, " \t"), *value;
		size_t n = strcspn(name, " \t\n");

		if (*name == '#' || !name[n])
			continue;
		value = name + n + strspn(name + n, " \t");
		name[n] = '\0';
		value[strcspn(value, " \t\n")] = '\0';
		if (!*value)
			continue;
		if (!strcmp(name, "MANPATH") || !strcmp(name, "manpath"))
			add_dir(dirs, value, path);
		else if (!strcmp(name, "MANLOCALE")) {
			if (!words_has(locales, value))
				words_add(locales, value, strlen(value));
		} else if (!strcmp(name, "MANCONFIG") && confs && deep < 4)
			words_split(confs, value, ":");
	}
	free(line);
	fclose(f);
}

static void
both(struct words *dirs, struct words *locales, const char *conf)
{
	struct words confs = { 0 };

	read_conf(conf ? conf : CONF, dirs, locales, &confs, 0);
	if (!confs.n && !conf)
		words_add(&confs, MORE_CONF, strlen(MORE_CONF));
	for (int i = 0; i < confs.n; i++)
		read_confs(confs.s[i], dirs, locales, 1);
	words_free(&confs);
}

/* The directories that go with those programs are in */
static void
usual_dirs(struct words *w, const char *conf)
{
	struct words path = { 0 }, locales = { 0 };
	char s[PATH_MAX];

	add_dir(w, "/usr/share/man", "the system");
	words_split(&path, getenv("PATH") ? getenv("PATH") : "", ":");
	for (int i = 0; i < path.n; i++) {
		const char *p = path.s[i];
		size_t n = strlen(p);
		int was = w->n;

		if (*p != '/')
			continue;
		while (n > 1 && p[n - 1] == '/')
			n--;
		snprintf(s, sizeof(s), "%.*s/man", (int)n, p);
		add_dir(w, s, "PATH");
		if (w->n == was) {
			snprintf(s, sizeof(s), "%.*s/MAN", (int)n, p);
			add_dir(w, s, "PATH");
		}
		if (w->n == was && n >= 4 && !strncmp(p + n - 4, "/bin", 4)) {
			snprintf(s, sizeof(s), "%.*s/share/man", (int)n - 4, p);
			add_dir(w, s, "PATH");
			snprintf(s, sizeof(s), "%.*s/man", (int)n - 4, p);
			add_dir(w, s, "PATH");
		}
	}
	/* Apps that were installed only for this person: see install(1). */
	if (getenv("HOME") && *getenv("HOME") == '/') {
		snprintf(s, sizeof(s), "%s/.apps/local/share/man", getenv("HOME"));
		add_dir(w, s, "apps of your own");
	}
	both(w, &locales, conf);
	words_free(&path);
	words_free(&locales);
}

/*
 * given is what -M has, or NULL for MANPATH and then the usual ones. A colon at the start, the end,
 * or next to another stands for these in MANPATH.
 */
void
man_dirs(struct words *w, const char *given, const char *conf, bool warn)
{
	const char *env = getenv("MANPATH"), *s = given ? given : env;

	if (!s || !*s) {
		usual_dirs(w, conf);
		return;
	}
	if (warn && !given)
		warnx("(Warning: MANPATH environment variable set)");
	for (;;) {
		size_t n = strcspn(s, ":");
		char *one = copy(s, n);

		if (n)
			add_dir(w, one, given ? "-M" : "MANPATH");
		else if (!given)
			usual_dirs(w, conf);
		free(one);
		if (!s[n])
			break;
		s += n + 1;
	}
}

void
man_locales(struct words *w, const char *conf)
{
	struct words dirs = { 0 };

	both(&dirs, w, conf);
	words_free(&dirs);
}

static void
free_page(struct about_page *p)
{
	words_free(&p->names);
	free(p->section);
	free(p->arch);
	free(p->text);
	free(p->file);
	free(p->dir);
}

void
index_free(struct index *x)
{
	for (int i = 0; i < x->n; i++)
		free_page(&x->page[i]);
	free(x->page);
	memset(x, 0, sizeof(*x));
}

static struct about_page *
new_page(struct index *x)
{
	if (x->n == x->room) {
		x->room = x->room * 2 + 64;
		if (!(x->page = realloc(x->page, (size_t)x->room * sizeof(*x->page))))
			err(6, NULL);
	}
	memset(&x->page[x->n], 0, sizeof(*x->page));
	return &x->page[x->n++];
}

static bool
is_packed(const char *ext)
{
	static const char *const all[] = { "gz", "zst", "bz2", "xz", "Z", "lzma" };

	for (size_t i = 0; i < COUNT(all); i++)
		if (!strcmp(ext, all[i]))
			return true;
	return false;
}

/* NAME.SECTION, and how it's packed maybe. Tells where the section is, or 0. */
static size_t
name_ends(const char *file, size_t *section_n)
{
	size_t n = strlen(file);
	const char *dot = strrchr(file, '.');

	if (dot && is_packed(dot + 1))
		n = (size_t)(dot - file);
	while (n && file[n - 1] != '.')
		n--;
	if (n < 2)
		return 0;
	*section_n = strcspn(file + n, ".");
	return *section_n && *section_n < 16 ? n : 0;
}

static void
add_name(struct about_page *p, const char *name, size_t n)
{
	char *s = copy(name, n);

	for (char *c = s; *c; c++)
		if (*c == '\t' || *c == '\n' || *c == ',')
			*c = ' ';
	if (*s && !words_has(&p->names, s))
		words_add(&p->names, s, strlen(s));
	free(s);
}

static struct about_page *
by_file(struct index *x, const char *file)
{
	for (int i = 0; i < x->n; i++)
		if (!strcmp(x->page[i].file, file))
			return &x->page[i];
	return NULL;
}

/* One page. file is its path from dir on. */
bool
index_add(struct index *x, const char *dir, const char *file)
{
	struct keys k = { .names = true };
	struct about_page *p;
	const char *base = strrchr(file, '/'), *s;
	char path[PATH_MAX];
	size_t at, n = 0;

	base = base ? base + 1 : file;
	if (!(at = name_ends(base, &n)))
		return false;
	snprintf(path, sizeof(path), "%s/%s", dir, file);
	if (talk)
		printf("Adding %s\n", path);
	if (!read_keys(path, &k))
		return false;
	p = new_page(x);
	p->file = copy(file, strlen(file));
	p->dir = copy(dir, strlen(dir));
	p->section = copy(base + at, n);
	/* manSECTION/ARCH/NAME is for one kind of computer only. */
	if ((s = strchr(file, '/')) && s + 1 < base && !strncmp(file, "man", 3))
		p->arch = copy(s + 1, (size_t)(base - s - 2));
	else
		p->arch = copy("", 0);
	for (int i = 0; i < k.n; i++) {
		if (!strcmp(k.key[i].name, "Nm"))
			add_name(p, k.key[i].value, strlen(k.key[i].value));
		else if (!strcmp(k.key[i].name, "Nd") && !p->text)
			p->text = copy(k.key[i].value, strlen(k.key[i].value));
	}
	add_name(p, base, at - 1);
	if (!p->text)
		p->text = copy("", 0);
	for (char *c = p->text; *c; c++)
		if (*c == '\t' || *c == '\n')
			*c = ' ';
	n = strlen(p->text);
	while (n && p->text[n - 1] == ' ')
		p->text[--n] = '\0';
	keys_free(&k);
	return true;
}

void
index_drop(struct index *x, const char *file)
{
	struct about_page *p = by_file(x, file);

	if (!p)
		return;
	free_page(p);
	x->n--;
	memmove(p, p + 1, (size_t)(x->page + x->n - p) * sizeof(*p));
}

static int
by_name(const void *a, const void *b)
{
	return strcmp(*(char *const *)a, *(char *const *)b);
}

static void
files_in(const char *dir, struct words *w)
{
	DIR *d = opendir(dir);
	struct dirent *e;

	if (!d)
		return;
	while ((e = readdir(d)))
		if (*e->d_name != '.')
			words_add(w, e->d_name, strlen(e->d_name));
	closedir(d);
	if (w->n)
		qsort(w->s, (size_t)w->n, sizeof(*w->s), by_name);
}

struct same {
	dev_t dev;
	ino_t ino;
	int page;
};

struct same_files {
	struct same *s;
	int n;
};

/* Files under DIR/SUB. Those with several names are only one page. */
static void
scan(struct index *x, const char *dir, const char *sub, struct same_files *same, int deep)
{
	struct words w = { 0 };
	char path[PATH_MAX], file[PATH_MAX];

	snprintf(path, sizeof(path), "%s/%s", dir, sub);
	files_in(path, &w);
	for (int i = 0; i < w.n; i++) {
		struct stat st;
		size_t n, at;
		int j;

		snprintf(file, sizeof(file), "%s/%s", sub, w.s[i]);
		snprintf(path, sizeof(path), "%s/%s", dir, file);
		if (stat(path, &st))
			continue;
		if (S_ISDIR(st.st_mode)) {
			if (deep < 1)
				scan(x, dir, file, same, deep + 1);
			continue;
		}
		if (!S_ISREG(st.st_mode) || !(at = name_ends(w.s[i], &n)))
			continue;
		for (j = 0; j < same->n; j++)
			if (same->s[j].ino == st.st_ino && same->s[j].dev == st.st_dev)
				break;
		if (j < same->n) {
			add_name(&x->page[same->s[j].page], w.s[i], at - 1);
			continue;
		}
		if (!index_add(x, dir, file)) {
			warnx("%s: can't be read", path);
			continue;
		}
		if (!(same->s = realloc(same->s, ((size_t)same->n + 1) * sizeof(*same->s))))
			err(6, NULL);
		same->s[same->n++] = (struct same){ st.st_dev, st.st_ino, x->n - 1 };
	}
	words_free(&w);
}

/* Everything in the directories manSECTION, and with all, those for other languages too */
bool
index_make(struct index *x, const char *dir, bool all)
{
	struct words w = { 0 };
	struct same_files same = { 0 };
	char path[PATH_MAX];

	if (!is_dir(dir))
		return false;
	files_in(dir, &w);
	for (int i = 0; i < w.n; i++) {
		snprintf(path, sizeof(path), "%s/%s", dir, w.s[i]);
		if (!is_dir(path))
			continue;
		if (!strncmp(w.s[i], "man", 3)) {
			scan(x, dir, w.s[i], &same, 0);
		} else if (all) {
			struct words in = { 0 };

			files_in(path, &in);
			for (int j = 0; j < in.n; j++)
				if (!strncmp(in.s[j], "man", 3)) {
					snprintf(path, sizeof(path), "%s/%s", w.s[i], in.s[j]);
					scan(x, dir, path, &same, 0);
				}
			words_free(&in);
		}
	}
	free(same.s);
	words_free(&w);
	return true;
}

bool
index_load(struct index *x, const char *dir)
{
	char path[PATH_MAX], *line = NULL;
	size_t room = 0;
	ssize_t n;
	FILE *f;

	snprintf(path, sizeof(path), "%s/" INDEX, dir);
	if (!(f = fopen(path, "r")))
		return false;
	if ((n = getline(&line, &room, f)) < 1 || strncmp(line, FIRST_LINE, strlen(FIRST_LINE))) {
		free(line);
		fclose(f);
		return false;
	}
	while ((n = getline(&line, &room, f)) > 0) {
		char *part[5], *s = line;
		struct about_page *p;
		int i;

		if (line[n - 1] == '\n')
			line[n - 1] = '\0';
		for (i = 0; i < 5 && s; i++)
			part[i] = strsep(&s, "\t");
		if (i < 5)
			continue;
		p = new_page(x);
		words_split(&p->names, part[0], ",");
		p->section = copy(part[1], strlen(part[1]));
		p->arch = copy(part[2], strlen(part[2]));
		p->file = copy(part[3], strlen(part[3]));
		p->text = copy(part[4], strlen(part[4]));
		p->dir = copy(dir, strlen(dir));
	}
	free(line);
	fclose(f);
	return true;
}

void
index_read(struct index *x, const char *dir)
{
	if (!index_load(x, dir)) {
		if (talk)
			printf("%s has no " INDEX " from makewhatis: reading every page\n", dir);
		index_make(x, dir, false);
	}
}

static int
in_order(const void *a, const void *b)
{
	const struct about_page *p = a, *q = b;
	int n = strcmp(p->section, q->section);

	if (!n && p->names.n && q->names.n)
		n = strcasecmp(p->names.s[0], q->names.s[0]);
	return n ? n : strcmp(p->file, q->file);
}

void
index_sort(struct index *x)
{
	if (x->n)
		qsort(x->page, (size_t)x->n, sizeof(*x->page), in_order);
}

static int
in_file_order(const void *a, const void *b)
{
	return strcmp(((const struct about_page *)a)->file, ((const struct about_page *)b)->file);
}

/* Written next to it first, so there's always a whole one. */
bool
index_write(struct index *x, const char *dir)
{
	char path[PATH_MAX], new[PATH_MAX + 16];
	FILE *f;
	int fd;

	snprintf(path, sizeof(path), "%s/" INDEX, dir);
	if (!x->n) {
		unlink(path);
		return true;
	}
	snprintf(new, sizeof(new), "%s.XXXXXXXX", path);
	if ((fd = mkstemp(new)) < 0) {
		warn("%s", path);
		return false;
	}
	if (!(f = fdopen(fd, "w")))
		err(6, NULL);
	qsort(x->page, (size_t)x->n, sizeof(*x->page), in_file_order);
	fputs(FIRST_LINE "\n", f);
	for (int i = 0; i < x->n; i++) {
		const struct about_page *p = &x->page[i];

		for (int j = 0; j < p->names.n; j++)
			fprintf(f, "%s%s", j ? "," : "", p->names.s[j]);
		fprintf(f, "\t%s\t%s\t%s\t%s\n", p->section, p->arch, p->file, p->text);
	}
	if (fchmod(fd, 0644) || fflush(f) || ferror(f) || fclose(f) || rename(new, path)) {
		warn("%s", path);
		unlink(new);
		return false;
	}
	return true;
}

/* With what about instead of the text, if that's not NULL */
void
index_print(const struct about_page *p, const char *about)
{
	for (int i = 0; i < p->names.n; i++)
		printf("%s%s", i ? ", " : "", p->names.s[i]);
	printf("(%s%s%s) - %s\n", p->section, *p->arch ? "/" : "", p->arch, about ? about : p->text);
}

/* Expressions of apropos */
enum { AND, OR, TERM };

struct expression {
	int kind;
	struct expression *a, *b;
	struct words keys;
	char *part;		/* what a value has in it, or if there's none, */
	regex_t is;
	bool word;		/* whole words only */
};

struct arguments {
	char **s;
	int n, at;
	bool words;
};

static struct expression *
new_expression(int kind, struct expression *a, struct expression *b)
{
	struct expression *e = grab(1, sizeof(*e));

	e->kind = kind;
	e->a = a;
	e->b = b;
	return e;
}

static const char *
argument(struct arguments *a)
{
	return a->at < a->n ? a->s[a->at] : "";
}

static struct expression *either(struct arguments *, int);

static struct expression *
term(struct arguments *a, int deep)
{
	struct expression *e;
	const char *s = argument(a);
	bool small = false;
	size_t n;
	int failed;

	if (a->at >= a->n)
		errx(5, "something is missing after the last argument");
	if (!a->words && !strcmp(s, "(")) {
		a->at++;
		if (deep > 50)
			errx(5, "too many parentheses");
		e = either(a, deep + 1);
		if (strcmp(argument(a), ")"))
			errx(5, "( without )");
		a->at++;
		return e;
	}
	if (!a->words && !strcmp(s, "-i")) {
		small = true;
		a->at++;
		s = argument(a);
		if (a->at >= a->n)
			errx(5, "something is missing after -i");
	}
	a->at++;
	e = new_expression(TERM, NULL, NULL);
	if (a->words) {
		words_add(&e->keys, "Nm", 2);
		e->word = true;
		e->part = copy(s, strlen(s));
		return e;
	}
	n = strspn(s, "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz,");
	if (s[n] == '=' || s[n] == '~') {
		char *keys = copy(s, n);

		words_split(&e->keys, keys, ",");
		free(keys);
		s += n;
	}
	if (!e->keys.n) {
		words_add(&e->keys, "Nm", 2);
		words_add(&e->keys, "Nd", 2);
	}
	if (*s == '=') {
		e->part = copy(s + 1, strlen(s + 1));
		return e;
	}
	if (*s == '~')
		s++;
	else
		small = true;
	if ((failed = regcomp(&e->is, s, REG_EXTENDED | REG_NOSUB | (small ? REG_ICASE : 0)))) {
		char why[200];

		regerror(failed, &e->is, why, sizeof(why));
		errx(5, "%s: %s", s, why);
	}
	return e;
}

static struct expression *
both_of(struct arguments *a, int deep)
{
	struct expression *e = term(a, deep);

	while (!a->words && !strcmp(argument(a), "-a")) {
		a->at++;
		e = new_expression(AND, e, term(a, deep));
	}
	return e;
}

static struct expression *
either(struct arguments *a, int deep)
{
	struct expression *e = both_of(a, deep);

	while (a->at < a->n && (a->words || strcmp(argument(a), ")"))) {
		if (!a->words && !strcmp(argument(a), "-o"))
			a->at++;
		e = new_expression(OR, e, both_of(a, deep));
	}
	return e;
}

struct expression *
expression_read(char **s, int n, bool words)
{
	struct arguments a = { s, n, 0, words };
	struct expression *e = either(&a, 0);

	if (a.at < n)
		errx(5, ") without (");
	return e;
}

static bool
part_of_word(char c)
{
	return letter_of(c) || (c >= '0' && c <= '9') || c == '_';
}

static bool
value_fits(const struct expression *e, const char *s)
{
	size_t n;

	if (!e->part)
		return !regexec(&e->is, s, 0, NULL, 0);
	n = strlen(e->part);
	for (const char *p = s; (p = strcasestr(p, e->part)); p++) {
		if (!e->word || ((p == s || !part_of_word(p[-1])) && !part_of_word(p[n])))
			return true;
		if (!*p)
			break;
	}
	return false;
}

/* Some of what the keys are for is marked in other ways too. */
static bool
key_fits(const char *key, const char *name)
{
	return !strcmp(key, name) || !strcmp(key, "any") || (!strcmp(key, "Rs") && *name == '%') ||
	    (!strcmp(key, "Vt") && !strcmp(name, "Ft")) ||
	    (!strcmp(key, "Fn") && !strcmp(name, "Fo")) ||
	    (!strcmp(key, "In") && !strcmp(name, "Fd"));
}

static bool
fits(const struct expression *e, struct about_page *p, struct keys *k)
{
	if (e->kind == AND)
		return fits(e->a, p, k) && fits(e->b, p, k);
	if (e->kind == OR)
		return fits(e->a, p, k) || fits(e->b, p, k);
	for (int i = 0; i < e->keys.n; i++) {
		const char *key = e->keys.s[i];
		bool any = !strcmp(key, "any");

		if (any || !strcmp(key, "Nm"))
			for (int j = 0; j < p->names.n; j++)
				if (value_fits(e, p->names.s[j]))
					return true;
		if ((any || !strcmp(key, "Nd")) && value_fits(e, p->text))
			return true;
		if ((any || !strcmp(key, "sec")) && value_fits(e, p->section))
			return true;
		if ((any || !strcmp(key, "arch")) && value_fits(e, *p->arch ? p->arch : "any"))
			return true;
		if (!strcmp(key, "Nm") || !strcmp(key, "Nd") || !strcmp(key, "sec") ||
		    !strcmp(key, "arch"))
			continue;
		/* For everything else, the page itself has to be read. */
		if (!k->key) {
			char path[PATH_MAX];

			snprintf(path, sizeof(path), "%s/%s", p->dir, p->file);
			read_keys(path, k);
		}
		for (int j = 0; j < k->n; j++)
			if (key_fits(key, k->key[j].name) && value_fits(e, k->key[j].value))
				return true;
	}
	return false;
}

bool
expression_fits(const struct expression *e, struct about_page *p)
{
	struct keys k = { 0 };
	bool is = fits(e, p, &k);

	keys_free(&k);
	return is;
}

/* The files of a page in one directory */
static bool
look_in(const char *dir, const char *name, const char *section, bool exact, struct words *found)
{
	static const char *const ends[] = { ".gz", "", ".zst", ".bz2", ".xz" };
	size_t n = strlen(name), m = strlen(section);
	struct words files = { 0 };
	char path[PATH_MAX];
	int was = found->n;

	if (strchr(name, '/'))
		return false;
	for (size_t i = 0; i < COUNT(ends); i++) {
		snprintf(path, sizeof(path), "%s/%s.%s%s", dir, name, section, ends[i]);
		if (!access(path, R_OK)) {
			words_add(found, path, strlen(path));
			return true;
		}
	}
	if (exact || !is_dir(dir))
		return false;
	/* Sections can have a part of their own, such as 3x. */
	files_in(dir, &files);
	for (int i = 0; i < files.n && found->n == was; i++) {
		size_t k, at = name_ends(files.s[i], &k);

		if (at == n + 1 && !strncmp(files.s[i], name, n) &&
		    !strncmp(files.s[i] + at, section, m)) {
			snprintf(path, sizeof(path), "%s/%s", dir, files.s[i]);
			words_add(found, path, strlen(path));
		}
	}
	words_free(&files);
	return found->n > was;
}

static bool
look(const struct wanted *w, const char *dir, const char *section, const char *name,
    struct words *found)
{
	static const char *const kinds[] = { "man", "cat" };
	const char *arch[] = { w->arch, w->machine, NULL };
	char path[PATH_MAX];
	bool any = false;

	for (size_t k = 0; k < COUNT(kinds); k++) {
		for (int i = 0; i < 3; i++) {
			if (arch[i] && *arch[i])
				snprintf(path, sizeof(path), "%s/%s%s/%s", dir, kinds[k], section, arch[i]);
			else if (!arch[i])
				snprintf(path, sizeof(path), "%s/%s%s", dir, kinds[k], section);
			else
				continue;
			if (w->talk > 1)
				printf("  looking for %s in %s\n", name, path);
			if (look_in(path, name, section, false, found)) {
				if (!w->all)
					return true;
				any = true;
			}
		}
		/* Pages that were laid out already may all end like this. */
		if (k) {
			snprintf(path, sizeof(path), "%s/%s%s", dir, kinds[k], section);
			if (look_in(path, name, "0", true, found)) {
				if (!w->all)
					return true;
				any = true;
			}
		}
		/* 3ossl is in man3. */
		if (section[0] && section[1]) {
			snprintf(path, sizeof(path), "%s/%s%c", dir, kinds[k], *section);
			if (look_in(path, name, section, true, found)) {
				if (!w->all)
					return true;
				any = true;
			}
		}
	}
	return any;
}

void
find_page(const struct wanted *w, const char *name, struct words *found)
{
	char path[PATH_MAX];

	for (int s = 0; s < w->sections.n; s++)
		for (int d = 0; d < w->dirs.n; d++) {
			for (int l = 0; l < w->locales.n; l++) {
				snprintf(path, sizeof(path), "%s/%s", w->dirs.s[d], w->locales.s[l]);
				if (is_dir(path) && look(w, path, w->sections.s[s], name, found) &&
				    !w->all)
					return;
			}
			if (look(w, w->dirs.s[d], w->sections.s[s], name, found) && !w->all)
				return;
		}
	if (found->n)
		return;
	/* Maybe a page has it among its names. */
	for (int d = 0; d < w->dirs.n; d++) {
		struct index x = { 0 };

		if (!index_load(&x, w->dirs.s[d]))
			continue;
		for (int s = 0; s < w->sections.n; s++)
			for (int i = 0; i < x.n; i++) {
				struct about_page *p = &x.page[i];

				if (strcmp(p->section, w->sections.s[s]) || !words_has(&p->names, name) ||
				    (*p->arch && strcmp(p->arch, w->arch) && strcmp(p->arch, w->machine)))
					continue;
				snprintf(path, sizeof(path), "%s/%s", p->dir, p->file);
				if (access(path, R_OK))
					continue;
				words_add(found, path, strlen(path));
				if (!w->all)
					goto done;
			}
done:
		index_free(&x);
		if (found->n && !w->all)
			return;
	}
}
