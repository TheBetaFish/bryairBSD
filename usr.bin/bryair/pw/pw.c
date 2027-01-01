/* SPDX-License-Identifier: 0BSD */
/* pw: add, change, show and remove users and groups */
#include <sys/param.h>
#include <sys/stat.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <readpassphrase.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "password.h"
#include "pw.h"

bool quiet;

/* ---- Small things ---- */

void
mention(const char *format, ...)
{
	va_list ap;

	if (quiet)
		return;
	va_start(ap, format);
	vwarnx(format, ap);
	va_end(ap);
}

void
fail(int status, const char *format, ...)
{
	va_list ap;

	va_start(ap, format);
	if (!quiet)
		vwarnx(format, ap);
	va_end(ap);
	exit(status);
}

char *
text(const char *format, ...)
{
	va_list ap;
	char *s;
	int n;

	va_start(ap, format);
	n = vasprintf(&s, format, ap);
	va_end(ap);
	if (n < 0)
		fail(EX_OSERR, "there's not enough memory");
	return s;
}

void *
grow(void *old, size_t n, size_t size)
{
	void *new = reallocarray(old, n, size);

	if (!new)
		fail(EX_OSERR, "there's not enough memory");
	return new;
}

char *
word(char **list)
{
	char *w;

	while ((w = strsep(list, ", \t")))
		if (*w)
			return w;
	return NULL;
}

void
check_field(const char *what, const char *value)
{
	for (const char *s = value; *s; s++)
		if (*s == ':' || iscntrl((unsigned char)*s))
			fail(EX_DATAERR, "%s can't have a \"%s\" in it", what,
			    *s == ':' ? ":" : "control character");
}

void
check_name(const char *name)
{
	const char *wrong = name_problem(name);

	if (wrong)
		fail(strlen(name) > NAME_MOST ? EX_USAGE : EX_DATAERR, "%s: %s",
		    name, wrong);
}

mode_t
mode_read(const char *s)
{
	void *set = setmode(s);
	mode_t mode;

	if (!set)
		fail(EX_DATAERR, "%s: these aren't permissions", s);
	mode = getmode(set, 0);
	free(set);
	return mode & (S_IRWXU | S_IRWXG | S_IRWXO);
}

/* "3w" or "12": so much later, and seconds if it doesn't say. "-1" is over. */
static bool
later(const char *s, int times, struct tm *t)
{
	char *end;
	long n;
	int *what;

	errno = 0;
	n = strtol(s, &end, 0);
	if (!isdigit((unsigned char)*s) || errno || n > INT_MAX / 7)
		return false;
	switch (tolower((unsigned char)*end)) {
	case '\0':
		what = &t->tm_sec;
		break;
	case 'm':
		what = &t->tm_min;
		break;
	case 'h':
		what = &t->tm_hour;
		break;
	case 'w':
		times *= 7;
		/* FALLTHROUGH */
	case 'd':
		what = &t->tm_mday;
		break;
	case 'o':
		what = &t->tm_mon;
		break;
	case 'y':
		what = &t->tm_year;
		break;
	default:
		return false;
	}
	if (*end && end[1])
		return false;
	return !__builtin_sadd_overflow(*what, (int)n * times, what);
}

uint32_t
date_read(const char *s)
{
	static const char *const forms[] = { "%d-%b-%Y", "%d-%m-%Y",
	    "%d-%b-%Y %H:%M", "%d-%m-%Y %H:%M", "%d-%b-%Y %H:%M:%S",
	    "%d-%m-%Y %H:%M:%S", "%H:%M %d-%b-%Y",
	    "%H:%M %d-%m-%Y", "%Y-%m-%d", "%Y-%m-%d %H:%M" };
	time_t now = time(NULL), then = -1;
	struct tm t, today = *localtime(&now);
	const char *end;
	uint32_t n;

	if (!*s)
		return 0;
	if (number_read(s, &n))
		return n;
	if (*s == '+' || *s == '-') {
		t = today;
		t.tm_isdst = -1;
		if (later(s + 1, *s == '+' ? 1 : -1, &t))
			then = mktime(&t);
	} else
		for (size_t i = 0; i < nitems(forms) && then < 0; i++) {
			memset(&t, 0, sizeof(t));
			t.tm_isdst = -1;
			if (!(end = strptime(s, forms[i], &t)) || *end)
				continue;
			/* "30" is 2030, and "75" was 1975. */
			if (t.tm_year < 100 - 1900)
				t.tm_year += t.tm_year + 1900 < 69 ? 2000 :
				    1900;
			then = mktime(&t);
		}
	if (then < 0 || then > UINT32_MAX)
		fail(EX_DATAERR, "%s: this isn't a date. 31-Dec-2030 is one, and "
		    "+3w is in three weeks", s);
	return (uint32_t)then;
}

void
note(const struct conf *c, const struct request *r, const char *format, ...)
{
	static const char *const acts[] = { [ADD] = "add", [DEL] = "del",
	    [MOD] = "mod", [LOCK] = "lock", [UNLOCK] = "unlock" };
	time_t now = time(NULL);
	struct passwd *pw;
	char when[32];
	va_list ap;
	FILE *f;
	int fd;

	if (!*c->log)
		return;
	fd = open(text("%s%s", r->root, c->log), O_WRONLY | O_APPEND | O_CREAT |
	    O_NOFOLLOW | O_CLOEXEC, 0600);
	if (fd < 0 || !(f = fdopen(fd, "a"))) {
		if (fd >= 0)
			close(fd);
		/* In a folder for another system there may be no logs yet. */
		if (!*r->root && !geteuid())
			mention("%s: %s", c->log, strerror(errno));
		return;
	}
	pw = getpwuid(getuid());
	strftime(when, sizeof(when), "%Y-%m-%d %H:%M:%S", localtime(&now));
	fprintf(f, "%s [%s:%s%s] ", when, pw ? pw->pw_name : "?", r->kind ==
	    USER ? "user" : "group", acts[r->act]);
	va_start(ap, format);
	vfprintf(f, format, ap);
	va_end(ap);
	fputc('\n', f);
	fclose(f);
}

/* ---- Passwords ---- */

/* The first line, from somewhere like a pipe, or typed in */
static void
read_line(const char *from, const char *name, char *line, size_t size)
{
	size_t n = 0;
	ssize_t got;
	uint32_t fd;
	char c;

	if (!number_read(from, &fd) || fd > INT_MAX)
		fail(EX_USAGE, "%s: -h and -H need the number of an open file, "
		    "or \"-\"", from);
	if (isatty((int)fd)) {
		if (!readpassphrase(text("New password of %s: ", name), line,
		    size, RPP_ECHO_OFF | RPP_REQUIRE_TTY))
			fail(EX_IOERR, "no password came");
		return;
	}
	while ((got = read((int)fd, &c, 1)) > 0 && c && c != '\n' && c != '\r') {
		if (n + 1 == size)
			fail(EX_DATAERR, "the password is too long");
		line[n++] = c;
	}
	if (got < 0)
		fail(EX_IOERR, "the password can't be read: %s",
		    strerror(errno));
	line[n] = '\0';
}

static char *
make_random(void)
{
	/* Without those that look like others. 16 of 54 are 92 bits. */
	static const char letters[] =
	    "abcdefghijkmnpqrstuvwxyzACDEFGHJKLMNPQRTUVWXYZ2345679";
	char word[17];

	for (size_t i = 0; i < sizeof(word) - 1; i++)
		word[i] = letters[arc4random_uniform(sizeof(letters) - 1)];
	word[sizeof(word) - 1] = '\0';
	return text("%s", word);
}

char *
password_from(const struct request *r, const char *method, const char *name,
    const char **shown)
{
	/* As many as passwd(1) and the login take */
	char line[127 + 1], stored[PASSWORD_STORED], *new;
	const char *from = r->stored ? r->stored : r->password;

	if (from && !strcmp(from, "-") && !r->stored)
		return text("*");
	if (from) {
		read_line(from, name, line, sizeof(line));
		if (!*line)
			fail(EX_DATAERR, "there was no password to read");
		if (r->stored) {
			check_field("a stored password", line);
			return text("%s", line);
		}
		password_make(line, stored);
		explicit_bzero(line, sizeof(line));
		return text("%s", stored);
	}
	if (!strcasecmp(method, "no"))
		return text("*");
	if (!strcasecmp(method, "none"))
		return text("%s", "");
	if (!strcasecmp(method, "yes")) {
		password_make(name, stored);
		return text("%s", stored);
	}
	if (strcasecmp(method, "random"))
		fail(EX_DATAERR, "%s: it's no, yes, none or random", method);
	*shown = new = make_random();
	password_make(new, stored);
	return text("%s", stored);
}

/* ---- What's asked for ---- */

static const struct {
	enum kind kind;
	enum act act;
	const char *options, *help;
} commands[] = {
	{ USER, ADD, "n:u:c:d:e:p:g:G:mM:k:s:oL:h:H:NDb:i:w:", "useradd [-n] "
	    "name\n"
	    "  -c text      the full name, and more after commas\n"
	    "  -u id        its ID, and -o if others may have the same\n"
	    "  -g group     its group, instead of one of its own\n"
	    "  -G groups    other groups, with \",\" between\n"
	    "  -m           make a home folder, -k with what's in there,\n"
	    "               -M with these permissions\n"
	    "  -d folder    where that is, or -b in which folder\n"
	    "  -s shell     the shell, -L the class\n"
	    "  -e date      when the account ends, -p when the password does\n"
	    "  -h fd        the password comes from this open file, or - for "
	    "none that fits\n"
	    "  -H fd        the same, and it's as it gets stored\n"
	    "  -w method    no, none, yes or random\n"
	    "  -N           only show what it would be, with -P in words\n"
	    "useradd -D     make these the defaults: -b -e -p (in days) -g -G "
	    "-L -k -M -s -w\n"
	    "               and -u or -i with the lowest and the highest ID, "
	    "like 1000,32000\n" },
	{ USER, DEL, "n:u:r", "userdel [-n] name | [-u] id\n"
	    "  -r           remove the home folder too\n" },
	{ USER, MOD, "n:u:c:d:e:p:g:G:mM:k:s:L:l:h:H:Nw:", "usermod [-n] name "
	    "| [-u] id\n"
	    "  -l name      the new name\n"
	    "  -u id        the new ID, if the name is there as well\n"
	    "  and -c -d -e -g -G -h -H -k -L -m -M -N -p -s -w as for "
	    "useradd\n" },
	{ USER, SHOW, "n:u:aF7", "usershow [-n] name | [-u] id | -a\n"
	    "  -a           everyone\n"
	    "  -P           in words, -7 as in /etc/passwd\n"
	    "  -F           show something even if there's no such user\n" },
	{ USER, NEXT, "", "usernext\n" },
	{ GROUP, ADD, "n:g:oM:h:H:N", "groupadd [-n] name\n"
	    "  -g id        its ID, and -o if others may have the same\n"
	    "  -M users     who's in it, with \",\" between\n"
	    "  -N           only show what it would be\n" },
	{ GROUP, DEL, "n:g:", "groupdel [-n] name | [-g] id\n" },
	{ GROUP, MOD, "n:g:l:M:m:d:h:H:N", "groupmod [-n] name | [-g] id\n"
	    "  -l name      the new name\n"
	    "  -g id        the new ID, if the name is there as well\n"
	    "  -M users     who's in it, instead of those who are now\n"
	    "  -m users     who else, and -d who not any more\n"
	    "  -N           only show what it would be\n" },
	{ GROUP, SHOW, "n:g:aF", "groupshow [-n] name | [-g] id | -a\n"
	    "  -a           all of them\n"
	    "  -P           in words\n"
	    "  -F           show something even if there's no such group\n" },
	{ GROUP, NEXT, "", "groupnext\n" },
	{ USER, LOCK, "n:u:", "lock [-n] name | [-u] id\n" },
	{ USER, UNLOCK, "n:u:", "unlock [-n] name | [-u] id\n" },
};

static _Noreturn void
usage(int which)
{
	if (!quiet) {
		fprintf(stderr, "usage: pw [-R folder | -V etc] ");
		if (which < 0)
			fprintf(stderr, "useradd | userdel | usermod | usershow "
			    "| usernext |\n       groupadd | groupdel | groupmod "
			    "| groupshow | groupnext | lock | unlock\n"
			    "       pw useradd help, and so on, says more\n");
		else
			fprintf(stderr, "%s  -C file      instead of "
			    "/etc/pw.conf, and -q to say nothing of errors\n",
			    commands[which].help);
	}
	exit(EX_USAGE);
}

/* "user" and "add", in one word or two and in any order. Returns how many words. */
static int
which_command(char **argv, int argc, int *which)
{
	static const char *const acts[] = { "add", "del", "mod", "show",
	    "next" }, *const kinds[] = { "user", "group" };

	for (int i = 0; i < 2 && argc; i++)
		if (!strcmp(argv[0], i ? "unlock" : "lock")) {
			*which = (int)nitems(commands) - 2 + i;
			return 1;
		}
	for (int i = 0; i < 10 && argc; i++) {
		const char *kind = kinds[i / 5], *act = acts[i % 5];

		*which = i;
		if (!strcmp(argv[0], text("%s%s", kind, act)) ||
		    !strcmp(argv[0], text("%s%s", act, kind)))
			return 1;
		if (argc > 1 && ((!strcmp(argv[0], kind) && !strcmp(argv[1],
		    act)) || (!strcmp(argv[0], act) && !strcmp(argv[1], kind))))
			return 2;
	}
	*which = -1;
	if (argc && strcmp(*argv, "help"))
		mention("%s: there's no such command", *argv);
	usage(-1);
}

/* What the same letter means for every command. */
static bool
common_option(struct request *r, int ch)
{
	switch (ch) {
	case 'C':
		r->config = optarg;
		break;
	case 'P':
		r->pretty = true;
		break;
	case 'q':
		quiet = true;
		break;
	case 'H':
		r->stored = optarg;
		r->password = NULL;
		break;
	case 'N':
		r->dry = true;
		break;
	case 'a':
		r->all = true;
		break;
	case 'F':
		r->force = true;
		break;
	case 'h':
		r->password = optarg;
		r->stored = NULL;
		break;
	case 'l':
		r->new_name = optarg;
		break;
	case 'n':
		r->name = optarg;
		break;
	case 'o':
		r->same_id = true;
		break;
	case 'Y':
	case 'y':
		fail(EX_USAGE, "this pw doesn't know NIS");
	default:
		return false;
	}
	return true;
}

static bool
group_option(struct request *r, int ch)
{
	switch (ch) {
	case 'M':
		r->members = optarg;
		break;
	case 'd':
		r->fewer = optarg;
		break;
	case 'g':
		r->id = optarg;
		break;
	case 'm':
		r->more = optarg;
		break;
	default:
		return false;
	}
	return true;
}

static bool
user_option(struct request *r, int ch)
{
	switch (ch) {
	case '7':
		r->old_format = true;
		break;
	case 'D':
		r->defaults = true;
		break;
	case 'G':
		r->groups = optarg;
		break;
	case 'L':
		r->class = optarg;
		break;
	case 'M':
		r->mode = optarg;
		break;
	case 'b':
		r->base = optarg;
		break;
	case 'c':
		r->comment = optarg;
		break;
	case 'd':
		r->dir = optarg;
		break;
	case 'e':
		r->expire = optarg;
		break;
	case 'g':
		r->group = optarg;
		break;
	case 'i':
		r->gids = optarg;
		break;
	case 'k':
		r->skeleton = optarg;
		break;
	case 'm':
	case 'r':
		r->home = true;
		break;
	case 'p':
		r->change = optarg;
		break;
	case 's':
		r->shell = optarg;
		break;
	case 'u':
		r->id = optarg;
		break;
	case 'w':
		r->method = optarg;
		break;
	default:
		return false;
	}
	return true;
}

/* A word without an option is the name, or the ID if it's a number. */
static void
bare_word(struct request *r, const char *s, int which)
{
	uint32_t n;

	if (r->name || r->who || r->defaults || r->all || r->act == NEXT)
		usage(which);
	if (number_read(s, &n))
		r->who = s;
	else
		r->name = s;
}

static void
options(struct request *r, int argc, char **argv, int which)
{
	char *letters = text("+C:qPYy:%s", commands[which].options);
	int ch;

	for (;;) {
		/* The name can be before the options, after them, or between. */
		if (argc > 1 && *argv[1] != '-') {
			bare_word(r, argv[1], which);
			argv++;
			argc--;
			continue;
		}
		optind = 1;
		optreset = 1;
		while ((ch = getopt(argc, argv, letters)) != -1)
			if (ch == '?' || (!common_option(r, ch) && !(r->kind ==
			    USER ? user_option(r, ch) : group_option(r, ch))))
				usage(which);
		argc -= optind - 1;
		argv += optind - 1;
		if (argc <= 1)
			break;
		bare_word(r, argv[1], which);
		argv++;
		argc--;
	}
}

int
main(int argc, char **argv)
{
	struct request r = { .root = "", .etc = NULL };
	int ch, which;

	setprogname("pw");
	while ((ch = getopt(argc, argv, "+M:R:V:q")) != -1)
		switch (ch) {
		case 'M':
			r.metalog = optarg;
			break;
		case 'R':
			r.root = optarg;
			break;
		case 'V':
			r.etc = optarg;
			r.other_etc = true;
			break;
		case 'q':
			quiet = true;
			break;
		default:
			usage(-1);
		}
	if (!strcmp(r.root, "/"))
		r.root = "";
	if (!r.etc)
		r.etc = text("%s/etc", r.root);
	argc -= optind;
	argv += optind;
	ch = which_command(argv, argc, &which);
	argc -= ch;
	argv += ch;
	r.kind = commands[which].kind;
	r.act = commands[which].act;
	if (argc && !strcmp(*argv, "help"))
		usage(which);
	options(&r, argc + 1, argv - 1, which);

	if (r.act != SHOW && r.act != NEXT && !r.dry && geteuid() &&
	    !*r.root && !r.other_etc)
		fail(EX_NOPERM, "only root can do that");
	if (r.defaults)
		user_defaults(&r);
	else if (r.kind == USER)
		user_do(&r);
	else
		group_do(&r);
	if (fflush(stdout) || ferror(stdout))
		fail(EX_IOERR, "stdout: %s", strerror(errno));
	return 0;
}
