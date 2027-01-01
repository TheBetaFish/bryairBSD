/* SPDX-License-Identifier: 0BSD */
/*
 * getty: open a terminal, show who and where this is, ask for a user name, and go on as
 * login(1) with it. init(8) runs one on each terminal, and the next when that ends.
 */
#include <sys/param.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/ttydefaults.h>
#include <sys/utsname.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <paths.h>
#include <regex.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

#include "name.h"
#include "table.h"

enum { BREAK = 0 };		/* how the kernel hands on a break */

static const char *tty = "";	/* without "/dev/" */

/* Nobody sees what it says before the terminal is open. */
static _Noreturn void __printflike(1, 2)
give_up(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vsyslog(LOG_ERR, fmt, ap);
	va_end(ap);
	/* init(8) tries it again at once. */
	sleep(5);
	exit(1);
}

/* ---- The terminal ---- */

static void
open_terminal(const char *name)
{
	char path[MAXPATHLEN];
	int fd, flags;

	if ((size_t)snprintf(path, sizeof(path), "%s%s", *name == '/' ? "" :
	    _PATH_DEV, name) >= sizeof(path))
		give_up("%s: %s", name, strerror(ENAMETOOLONG));
	/* Programs of who was here before can't use it any more. */
	if (chown(path, 0, 0) || chmod(path, 0600) || revoke(path))
		give_up("%s: %m", path);
	/* Without O_NONBLOCK this takes until a modem has a call. Many lines only have
	 * three wires, and can't tell. */
	fd = open(path, O_RDWR | O_NOCTTY | (table_has("nc") ? O_NONBLOCK : 0));
	if (fd < 0)
		give_up("%s: %m", path);
	if (!isatty(fd))
		give_up("%s isn't a terminal", path);
	/* It fails if this leads a session already, which is as good. */
	(void)setsid();
	if (ioctl(fd, TIOCSCTTY, NULL))
		give_up("%s: taking it over: %m", path);
	for (int i = 0; i < 3; i++)
		if (dup2(fd, i) < 0)
			give_up("%s: %m", path);
	if (fd > 2)
		close(fd);
	if ((flags = fcntl(0, F_GETFL)) < 0 || fcntl(0, F_SETFL, flags &
	    ~O_NONBLOCK))
		give_up("%s: %m", path);
}

static void
set_flag(tcflag_t *flags, tcflag_t which, bool on)
{
	*flags = on ? *flags | which : *flags & ~which;
}

static void
set_speed(struct termios *t)
{
	long n;

	/* 0 leaves it as it is. */
	if (table_number("sp", &n) && n > 0)
		cfsetspeed(t, (speed_t)n);
	if (table_number("is", &n) && n > 0)
		cfsetispeed(t, (speed_t)n);
	if (table_number("os", &n) && n > 0)
		cfsetospeed(t, (speed_t)n);
}

static void
set_keys(struct termios *t)
{
	static const struct { const char *name; int key; } keys[] = {
		{ "er", VERASE }, { "kl", VKILL }, { "we", VWERASE },
		{ "et", VEOF }, { "in", VINTR }, { "qu", VQUIT },
		{ "su", VSUSP }, { "ds", VDSUSP }, { "rp", VREPRINT },
		{ "ln", VLNEXT }, { "fl", VDISCARD }, { "xn", VSTART },
		{ "xf", VSTOP }, { "bk", VEOL2 },
	};

	for (size_t i = 0; i < nitems(keys); i++) {
		const char *text = table_text(keys[i].name);

		if (text)
			t->c_cc[keys[i].key] = *text ? (cc_t)*text :
			    _POSIX_VDISABLE;
	}
}

/* How login(1) gets it. What's in the table starts from the kernel's usual modes, and not
 * from what was left behind on this terminal. */
static void
modes_after(struct termios *t)
{
	struct termios now;
	long n;
	bool odd = table_has("op"), any = table_has("ap"), even =
	    table_has("ep");

	cfmakesane(t);
	if (tcgetattr(0, &now))
		give_up("%s: %m", tty);
	cfsetispeed(t, cfgetispeed(&now));
	cfsetospeed(t, cfgetospeed(&now));
	set_speed(t);
	set_keys(t);

	if ((odd || any || even) && !table_has("np")) {
		t->c_cflag = (t->c_cflag & ~(tcflag_t)CSIZE) | CS7 | PARENB;
		set_flag(&t->c_cflag, PARODD, odd && !even);
		/* With both, or any, nothing is checked. */
		set_flag(&t->c_iflag, INPCK | IGNPAR, !any && odd != even);
		t->c_iflag |= ISTRIP;
	}
	set_flag(&t->c_cflag, CLOCAL, table_has("nc") || (now.c_cflag &
	    CLOCAL));
	set_flag(&t->c_cflag, HUPCL, !table_has("hc"));
	set_flag(&t->c_cflag, CRTSCTS, table_has("hw"));
	set_flag(&t->c_cflag, MDMBUF, table_has("mb"));
	set_flag(&t->c_oflag, OXTABS, !table_has("ht"));
	set_flag(&t->c_iflag, IXANY, !table_has("dx"));
	set_flag(&t->c_lflag, ECHO, !table_has("ec"));
	set_flag(&t->c_lflag, ECHOCTL, !table_has("xc"));
	set_flag(&t->c_lflag, ECHOPRT, table_has("pe"));
	if (table_number("c2", &n))
		t->c_cflag = (tcflag_t)n;
	if (table_number("i2", &n))
		t->c_iflag = (tcflag_t)n;
	if (table_number("l2", &n))
		t->c_lflag = (tcflag_t)n;
	if (table_number("o2", &n))
		t->c_oflag = (tcflag_t)n;
}

/* While it asks, the kernel hands over whole lines, so everything that's good for editing
 * one works here too. */
static struct termios
modes_now(const struct termios *after)
{
	struct termios t = *after;

	t.c_lflag |= ICANON | ISIG;
	t.c_iflag |= ICRNL;
	t.c_cflag |= CREAD;
	/* A break also ends the line, and isn't a signal. */
	t.c_iflag &= ~(tcflag_t)(BRKINT | IGNBRK | PARMRK);
	/* In this order: for the kernel, a zero is the end of the list. */
	t.c_cc[VEOL] = after->c_cc[VEOL2];
	t.c_cc[VEOL2] = BREAK;
	t.c_cc[VSUSP] = t.c_cc[VDSUSP] = _POSIX_VDISABLE;
	return t;
}

/* ---- What it shows ---- */

/* The part that "he" is for, or all of it */
static void
put_host(const char *node)
{
	const char *name = table_text("hn"), *cut = table_text("he");
	regmatch_t m[2];
	regex_t r;
	int i = 0;

	if (!name)
		name = node;
	if (cut && regcomp(&r, cut, REG_EXTENDED)) {
		syslog(LOG_ERR, "gettytab: \"he\" can't be %s", cut);
		cut = NULL;
	}
	if (!cut || regexec(&r, name, nitems(m), m, 0)) {
		fputs(name, stdout);
		return;
	}
	if (r.re_nsub && m[1].rm_so >= 0)
		i = 1;
	printf("%.*s", (int)(m[i].rm_eo - m[i].rm_so), name + m[i].rm_so);
}

static void
put_date(void)
{
	const char *format = table_text("df"), *locale = table_text("Lo");
	time_t now = time(NULL);
	char text[256];
	struct tm tm;

	(void)setlocale(LC_TIME, locale ? locale : "C");
	if (localtime_r(&now, &tm) && strftime(text, sizeof(text), format ?
	    format : "%+", &tm))
		fputs(text, stdout);
}

static void
put_filled_in(const char *s)
{
	struct utsname u;

	if (uname(&u))
		memset(&u, 0, sizeof(u));
	for (; *s; s++) {
		if (*s != '%') {
			putchar(*s);
			continue;
		}
		switch (*++s) {
		case 'd': put_date(); break;
		case 'h': put_host(u.nodename); break;
		case 'm': fputs(u.machine, stdout); break;
		case 'r': fputs(u.release, stdout); break;
		case 's': fputs(u.sysname, stdout); break;
		case 't': fputs(tty, stdout); break;
		case 'v': fputs(u.version, stdout); break;
		case '%': putchar('%'); break;
		case '\0': putchar('%'); return;
		default: printf("%%%c", *s);
		}
	}
}

/* "50\E[H\E[J" is with 50 ms for a slow screen to get ready. */
static void
clear_screen(const char *s)
{
	unsigned long ms = 0;
	char *end;

	if (isdigit((unsigned char)*s)) {
		ms = strtoul(s, &end, 10);
		s = end;
	}
	fputs(s, stdout);
	fflush(stdout);
	(void)tcdrain(1);
	usleep((useconds_t)MIN(ms, 999) * 1000);
}

static void
show_greeting(void)
{
	const char *text;
	char *line = NULL;
	size_t size = 0;
	FILE *f;

	if ((text = table_text("cl")))
		clear_screen(text);
	if ((text = table_text("if")) && (f = fopen(text, "re"))) {
		while (getline(&line, &size, f) > 0)
			put_filled_in(line);
		fclose(f);
	}
	/* What a program prints stays as it is. */
	if ((text = table_text("iM"))) {
		fflush(stdout);
		if ((f = popen(text, "re"))) {
			while (getline(&line, &size, f) > 0)
				fputs(line, stdout);
			pclose(f);
		} else
			syslog(LOG_ERR, "%s: %m", text);
	}
	free(line);
	if ((text = table_text("im")))
		put_filled_in(text);
}

/* ---- Asking ---- */

enum answer { NAME, NOTHING, NEXT, END };

static void
no_op(int signal)
{
	(void)signal;
}

static enum answer
ask(char *name, size_t size)
{
	const char *prompt = table_text("lm"), *other = table_text("bk");
	size_t n = 0;
	ssize_t got;
	char c;

	put_filled_in(prompt ? prompt : "login: ");
	if (table_has("co"))
		putchar('\n');
	fflush(stdout);
	/* The line can come in parts, as ^D hands over what there is so far. */
	for (;;) {
		got = read(0, &c, 1);
		if (got < 0 && errno == EINTR) {
			puts("");	/* ^C: from the start */
			return NOTHING;
		}
		if (got <= 0)
			return END;
		if (c == BREAK)
			return NEXT;
		if (c == '\n' || (other && *other && c == *other))
			break;
		if (n < size)
			name[n++] = c;
	}
	if (!n)
		return NOTHING;
	if (n < size) {
		name[n] = '\0';
		if (name_fits(name))
			return NAME;
	}
	puts("This can't be a user name.");
	return NOTHING;
}

/* ---- What comes after it ---- */

/* "TZ=UTC,EDITOR=bedit" */
static void
set_environment(void)
{
	const char *term = table_text("tt"), *list = table_text("ev");
	char *copy, *next, *word;

	if (term && setenv("TERM", term, 1))
		give_up("TERM: %m");
	if (!list)
		return;
	if (!(copy = next = strdup(list)))
		give_up("%m");
	while ((word = strsep(&next, ",")))
		if (strchr(word, '=') > word && putenv(word))
			give_up("%s: %m", word);
}

static _Noreturn void
go_on(const char *name, bool known, const struct termios *after)
{
	const char *program = table_text("lo");

	if (!program)
		program = "/usr/bin/login";
	set_environment();
	(void)tcsetattr(0, TCSADRAIN, after);
	alarm(0);
	signal(SIGINT, SIG_DFL);
	signal(SIGQUIT, SIG_DFL);
	closelog();
	execl(program, strrchr(program, '/') ? strrchr(program, '/') + 1 :
	    program, known ? "-fp" : "-p", name, (char *)NULL);
	give_up("%s: %m", program);
}

/* What isn't there any more: dialling, and guessing the speed */
static void
complain(const char *type)
{
	static const char *const gone[] = { "ac", "ic", "pp", "ps", "ab" };

	for (size_t i = 0; i < nitems(gone); i++)
		if (table_text(gone[i]) || table_has(gone[i]))
			syslog(LOG_WARNING, "gettytab: \"%s\" of %s isn't "
			    "known, and has no effect", gone[i], type ? type :
			    "default");
}

static void
load(const char *type)
{
	if (!table_open(type))
		syslog(LOG_ERR, "/etc/gettytab has no \"%s\". Taking the "
		    "default", type);
	complain(type);
}

int
main(int argc, char **argv)
{
	struct sigaction interrupt = { .sa_handler = no_op };
	const char *type, *user;
	struct termios after, now;
	char name[MAXLOGNAME], path[MAXPATHLEN];
	long n;
	int fd;

	while ((fd = open(_PATH_DEVNULL, O_RDWR)) >= 0 && fd <= 2)
		;
	closefrom(3);
	setprogname("getty");
	openlog("getty", LOG_PID, LOG_AUTH);
	if (argc > 3) {
		fprintf(stderr, "usage: getty [type [tty]]\n");
		return 1;
	}
	type = argc > 1 ? argv[1] : NULL;
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	load(type);
	if (argc > 2 && strcmp(argv[2], "-")) {
		tty = argv[2];
		open_terminal(tty);
	} else {
		if (ttyname_r(0, path, sizeof(path)))
			give_up("the input isn't a terminal");
		tty = path;
		if (dup2(0, 1) < 0 || dup2(0, 2) < 0)
			give_up("%s: %m", tty);
	}
	if (!strncmp(tty, _PATH_DEV, strlen(_PATH_DEV)))
		tty += strlen(_PATH_DEV);

	/* So that a call ends when nobody says who it is */
	if (table_number("to", &n) && n > 0)
		alarm((unsigned)n);
	for (;;) {
		modes_after(&after);
		now = modes_now(&after);
		if (tcsetattr(0, TCSANOW, &now) && errno != EINVAL)
			give_up("%s: %m", tty);
		if (table_number("de", &n) && n > 0) {
			sleep((unsigned)n);
			(void)tcflush(0, TCIFLUSH);
		}
		show_greeting();
		if ((user = table_text("al"))) {
			puts("");
			fflush(stdout);
			go_on(user, true, &after);
		}
		sigaction(SIGINT, &interrupt, NULL);
		switch (ask(name, sizeof(name))) {
		case NAME:
			go_on(name, false, &after);
		case END:
			return 0;
		case NEXT:
			/* The other side wants another speed. */
			if ((type = table_text("nx")))
				load(type);
			break;
		case NOTHING:
			break;
		}
		signal(SIGINT, SIG_IGN);
	}
}
