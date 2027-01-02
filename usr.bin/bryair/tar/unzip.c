/* SPDX-License-Identifier: 0BSD */
/* unzip(1), and bsdcat(1), which only unpacks */
#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>

#include "archive.h"

static bool any_case, as_text, quiet, flat, lower, never, always, only_old, no_new;
static bool only_output, to_stdout, test, list, much, long_year, names_only;
static char **members, *ex[256];
static bool *found;
static size_t ex_count, member_count;
static struct extract x = { .base = AT_FDCWD, .secure = true, .times = true };

static bool
fits(const char *pattern, const char *path)
{
	return !fnmatch(pattern, path, any_case ? FNM_CASEFOLD : 0);
}

static bool
is_chosen(const char *path)
{
	bool yes = !member_count;

	for (size_t i = 0; i < ex_count; i++)
		if (fits(ex[i], path))
			return false;
	for (size_t i = 0; i < member_count; i++)
		if (fits(members[i], path))
			yes = found[i] = true;
	return yes;
}

/* ---- Lists ---- */

static void
show(const struct entry *e)
{
	char when[32];
	time_t t = (time_t)e->mtime.s;
	struct tm tm;
	char *name = safe(e->path);

	(void)localtime_r(&t, &tm);
	(void)strftime(when, sizeof(when), long_year ? "%m-%d-%Y %H:%M" :
	    "%m-%d-%y %H:%M", &tm);
	if (names_only)
		(void)printf("%s\n", name);
	else if (much)
		(void)printf("%8ju  %-6s %8ju %3d%%  %s  %08x  %s\n",
		    (uintmax_t)e->size, e->method, (uintmax_t)e->packed, !e->size ||
		    e->packed >= e->size ? 0 : (int)(100 - e->packed * 100 / e->size),
		    when, e->crc, name);
	else
		(void)printf(" %8ju  %s   %s\n", (uintmax_t)e->size, when, name);
	free(name);
}

static void
head(bool end, uint64_t size, uint64_t packed, uintmax_t n)
{
	const char *y = long_year ? "  " : "", *l = long_year ? "--" : "";

	if (names_only || quiet)
		return;
	if (!end && much)
		(void)printf(" Length   Method    Size  Ratio   Date  %s Time   CRC-32    "
		    "Name\n--------  ------  ------- -----   ----%s   ----   ------    "
		    "----\n", y, y);
	else if (!end)
		(void)printf("  Length     Date  %s Time    Name\n --------    ----%s   "
		    "----    ----\n", y, y);
	else if (much)
		(void)printf("--------          -------  ---%s                            "
		    "-------\n%8ju         %8ju %3d%%%s                            "
		    "%ju file%s\n", l, (uintmax_t)size, (uintmax_t)packed, !size ||
		    packed >= size ? 0 : (int)(100 - packed * 100 / size), y, n,
		    n == 1 ? "" : "s");
	else
		(void)printf(" --------                   %s-------\n %8ju             "
		    "      %s%ju file%s\n", l, (uintmax_t)size, y, n, n == 1 ? "" :
		    "s");
}

/* ---- Text with other ends of lines ---- */

struct lines {
	struct reader *from;
	const struct entry *e;
	bool known, is_text, held;
	uint64_t n;
	uint8_t buf[1 << 17];
};

static ssize_t
lines_data(struct reader *r, const uint8_t **p, uint64_t *at)
{
	struct lines *l = r->state;
	uint64_t where;
	ssize_t n;
	size_t k;

again:
	n = l->from->data(l->from, p, &where);
	if (n < 0) {
		r->error = l->from->error;
		l->from->error = NULL;
		return n;
	}
	*at = l->n;
	if (!l->known) {
		l->known = l->is_text = true;
		for (ssize_t i = 0; i < n; i++)
			if ((*p)[i] >= 0x80 || (!(*p)[i]))
				l->is_text = false;
	}
	if (!l->is_text || (!n && !l->held)) {
		l->n += (uint64_t)n;
		return n;
	}
	if (!n) {
		l->held = false;
		l->buf[0] = '\r';
		*p = l->buf;
		l->n++;
		return 1;
	}
	/* A whole part fits, with one that was held back before it. */
	if ((size_t)n > sizeof(l->buf) - 1) {
		l->is_text = false;
		if (l->held || l->n)
			complain("%s: not all of its lines could be changed", l->e->path);
		l->n += (uint64_t)n;
		return n;
	}
	k = 0;
	for (ssize_t i = 0; i < n; i++) {
		if (l->held && (*p)[i] != '\n')
			l->buf[k++] = '\r';
		l->held = (*p)[i] == '\r';
		if (!l->held)
			l->buf[k++] = (*p)[i];
	}
	if (!k)
		goto again;
	*p = l->buf;
	l->n += k;
	return (ssize_t)k;
}

/* ---- Getting out ---- */

/* What to do about a file that's there already. Returns false to leave it alone. */
static bool
may_replace(struct entry *e, const struct stat *st)
{
	if (only_old || no_new)
		return e->mtime.s > st->st_mtim.tv_sec;
	if (never)
		return false;
	while (!always) {
		char line[1024];

		(void)fflush(stdout);
		(void)fprintf(stderr, "replace %s? [y]es, [n]o, [A]ll, [N]one, "
		    "[r]ename: ", e->path);
		if (!fgets(line, sizeof(line), stdin)) {
			(void)fprintf(stderr, "none, as there's no answer\n");
			never = true;
			return false;
		}
		switch (*line) {
		case 'A': always = true; break;
		case 'y': case 'Y': return true;
		case 'n': return false;
		case 'N':
			never = true;
			return false;
		case 'r': case 'R':
			(void)fprintf(stderr, "new name: ");
			if (!fgets(line, sizeof(line), stdin))
				return false;
			line[strcspn(line, "\n")] = '\0';
			if (!*line)
				continue;
			set_text(&e->path, line);
			if (fstatat(x.base, line, &(struct stat){ 0 },
			    AT_SYMLINK_NOFOLLOW))
				return true;
			break;
		}
	}
	return true;
}

static void
take(struct entry *e, struct reader *r, const char *folder)
{
	struct stat st;
	struct reader own = *r, *from = r;
	struct lines *l = NULL;
	const char *bad = NULL;
	char *name, *s;
	bool there;
	int was = status;

	if (flat) {
		if (S_ISDIR(e->mode))
			return;
		s = strrchr(e->path, '/');
		if (s)
			set_text(&e->path, s + 1);
	}
	if (lower)
		for (s = e->path; *s; s++)
			*s = (char)tolower((unsigned char)*s);
	if (as_text && S_ISREG(e->mode) && e->size) {
		l = own.state = get(sizeof(*l));
		l->from = r;
		l->e = e;
		own.data = lines_data;
		own.error = NULL;
		from = &own;
	}
	if (test) {
		const uint8_t *p;
		uint64_t at;
		ssize_t n = 0;

		if (S_ISDIR(e->mode))
			return;
		name = safe(e->path);
		if (!quiet)
			(void)printf("    testing: %-22s  ", name);
		while (e->size && (n = r->data(r, &p, &at)) > 0)
			;
		if (n < 0) {
			(void)printf("%s\n", quiet ? name : r->error);
			(void)fflush(stdout);
			complain("%s: %s", name, r->error);
			r->error = NULL;
		} else if (!quiet)
			(void)printf(" OK\n");
		free(name);
		return;
	}
	if (only_output) {
		if (!S_ISREG(e->mode))
			goto out;
		if (!to_stdout && !quiet) {
			(void)printf("  extracting: %s\n", e->path);
			(void)fflush(stdout);
		}
		if (l) {			/* Its size isn't known before. */
			const uint8_t *p;
			uint64_t at;
			ssize_t n;

			while ((n = lines_data(&own, &p, &at)) > 0)
				if (write(STDOUT_FILENO, p, (size_t)n) < 0)
					die("%s", strerror(errno));
			if (n < 0)
				complain("%s: %s", e->path, own.error);
		} else
			(void)put_data(STDOUT_FILENO, e, r);
		goto out;
	}

	s = path_inside(e->path);
	free(e->path);
	e->path = s;
	for (s = e->path + strlen(e->path); s > e->path + 1 && s[-1] == '/';)
		*--s = '\0';
	there = !fstatat(x.base, e->path, &st, AT_SYMLINK_NOFOLLOW);
	if (S_ISDIR(e->mode) ? there && S_ISDIR(st.st_mode) : there && !may_replace(e,
	    &st))
		goto out;
	if (!there && only_old)
		goto out;
	name = safe(e->path);
	if (!quiet)
		(void)printf("%s: %s%s%s%s\n", S_ISDIR(e->mode) ? "   creating" :
		    S_ISLNK(e->mode) ? "    linking" : e->packed < e->size ?
		    "  inflating" : " extracting", folder ? folder : "", folder ?
		    "/" : "", name, S_ISDIR(e->mode) ? "/" : "");
	(void)fflush(stdout);
	if (l)
		e->size = 0;
	if (l && !(bad = extract(&x, e, NULL))) {
		/* Once more, with the data: only now it's known how much it is. */
		int fd = openat(x.base, e->path, O_WRONLY | O_NOFOLLOW | O_CLOEXEC);
		const uint8_t *p;
		uint64_t at;
		ssize_t n;
		struct timespec t[2] = { { 0, UTIME_NOW }, { e->mtime.s, e->mtime.ns } };

		if (fd < 0)
			bad = strerror(errno);
		else {
			while ((n = lines_data(&own, &p, &at)) > 0)
				if (pwrite(fd, p, (size_t)n, (off_t)at) != n) {
					bad = strerror(errno);
					break;
				}
			if (n < 0)
				bad = own.error;
			(void)futimens(fd, t);
			(void)close(fd);
		}
	} else if (!l)
		bad = extract(&x, e, from);
	if (bad)
		complain("%s: %s", name, bad);
	free(name);
out:
	free(l);
	if (was)
		status = was;
}

static _Noreturn void
usage(void)
{
	(void)fprintf(stderr,
	    "usage: unzip [-aCcfjLlnopqtuvy] [-d folder] [-x pattern] [-P password]\n"
	    "             [-O encoding] file.zip [member ...]\n"
	    "-l lists what's in it, -t tests it, -p writes it to the output,\n"
	    "-o replaces files that are there, -n doesn't, -u only older ones.\n");
	exit(1);
}

int
unzip_main(int argc, char **argv)
{
	static const struct option none[] = { { NULL, 0, false } };
	struct words w = { .argv = argv + 1, .options = none,
	    .letters = "aCcd:fI:jLlnO:opP:qtuvx:yZ:" };
	const char *path = NULL, *folder = NULL;
	struct entry e = { 0 };
	struct reader *r;
	uint64_t size = 0, packed = 0;
	uintmax_t n = 0;
	int fd, k;

	(void)argc;
	/* Options may come after the name of the file as well. */
	for (int part = 0; part < 2; part++) {
		int c;

		while ((c = words_next(&w)) != -1)
			switch (c) {
			case 'a': as_text = true; break;
			case 'C': any_case = true; break;
			case 'c': only_output = true; break;
			case 'd': folder = w.value; break;
			case 'f': only_old = true; break;
			case 'I': case 'O': set.charset = w.value; break;
			case 'j': flat = true; break;
			case 'L': lower = true; break;
			case 'l': list = true; break;
			case 'n': never = true; break;
			case 'o': always = true; break;
			case 'p': only_output = to_stdout = quiet = true; break;
			case 'P': set.password = w.value; break;
			case 'q': quiet = true; break;
			case 't': test = true; break;
			case 'u': no_new = true; break;
			case 'v': list = much = true; break;
			case 'x':
				if (ex_count == KNOWN(ex))
					die("-x: that's too many");
				ex[ex_count++] = w.value;
				break;
			case 'y': long_year = true; break;
			case 'Z':
				if (strcmp(w.value, "1"))
					die("-Z: only -Z1 is known here");
				list = names_only = true;
				break;
			default: usage();
			}
		if (!part && !(path = *w.argv++))
			usage();
	}
	if (never + always + no_new > 1)
		die("only one of -n, -o, and -u is possible");
	members = w.argv;
	while (members[member_count]) {
		/* -x can also be after them. */
		if (!strcmp(members[member_count], "-x")) {
			for (char **p = members + member_count + 1; *p; p++)
				if (ex_count < KNOWN(ex))
					ex[ex_count++] = *p;
			break;
		}
		if (!strcmp(members[member_count], "-d") && members[member_count + 1]) {
			folder = members[member_count + 1];
			break;
		}
		member_count++;
	}
	found = get(member_count + 1);
	set.ask = ask_password;
	x.mask = umask(0);
	(void)umask(x.mask);

	fd = strcmp(path, "-") ? open(path, O_RDONLY | O_CLOEXEC) : STDIN_FILENO;
	if (fd < 0 && errno == ENOENT) {
		char *more = text("%s.zip", path);

		if ((fd = open(more, O_RDONLY | O_CLOEXEC)) >= 0)
			path = more;
		else
			errno = ENOENT;
	}
	if (fd < 0)
		die("%s: %s", path, strerror(errno));
	r = reader_open(in_file(fd, path), false);
	if (r->error)
		die("%s: %s", path, r->error);
	if (strncmp(r->format, "ZIP", 3))
		die("%s: that isn't a zip file but %s: tar can open it", path, r->format);
	if (folder && !list && !test && !only_output) {
		if (mkdir(folder, 0777) && errno != EEXIST)
			die("%s: %s", folder, strerror(errno));
		x.base = open(folder, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
		if (x.base < 0)
			die("%s: %s", folder, strerror(errno));
	}
	if (!quiet && !names_only)
		(void)printf("Archive:  %s\n", path);
	if (list)
		head(false, 0, 0, 0);
	while ((k = r->next(r, &e)) > 0) {
		if (is_chosen(e.path)) {
			n++;
			size += e.size;
			packed += e.packed;
			if (list)
				show(&e);
			else
				take(&e, r, folder);
		}
		entry_clear(&e);
	}
	if (k < 0)
		complain("%s: %s", path, r->error);
	extract_end(&x);
	reader_close(r);
	if (list)
		head(true, size, packed, n);
	if (test && !status)
		(void)printf("No errors detected in compressed data of %s.\n", path);
	if (fflush(stdout))
		die("%s", strerror(errno));
	for (size_t i = 0; i < member_count; i++)
		if (!found[i]) {
			warnx("%s: it isn't in there", members[i]);
			if (!status)
				status = 11;
		}
	return status;
}

/* ---- bsdcat ---- */

int
cat_main(int argc, char **argv)
{
	struct out *out = out_file(STDOUT_FILENO, "the output", 0, false);
	char dash[] = "-", *input[] = { dash, NULL };

	if (argc > 1 && !strcmp(argv[1], "--"))
		argv++;
	else if (argc > 1 && argv[1][0] == '-' && argv[1][1]) {
		if (!strcmp(argv[1], "--version")) {
			(void)printf("bsdcat, bryairBSD\n");
			return 0;
		}
		(void)fprintf(stderr, "usage: bsdcat [file ...]\n"
		    "It unpacks files, whatever they're packed with.\n");
		return strcmp(argv[1], "--help") && strcmp(argv[1], "-h");
	}
	for (argv = argv[1] ? argv + 1 : input; *argv; argv++) {
		int fd = strcmp(*argv, "-") ? open(*argv, O_RDONLY | O_CLOEXEC) :
		    STDIN_FILENO;
		struct in *in;

		if (fd < 0) {
			complain("%s: %s", *argv, strerror(errno));
			continue;
		}
		in = in_unpack(in_file(fd, *argv));
		while (in->n || in_next(in)) {
			out_write(out, in->p, in->n);
			in_pass(in, in->n);
		}
		if (in->error)
			complain("%s: %s", *argv, in->error);
		in_close(in);
	}
	out_finish(out);
	return status;
}
