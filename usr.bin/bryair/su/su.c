/* SPDX-License-Identifier: 0BSD */
/*
 * su: go on as another user, whose password it asks for.
 *
 * There's no process of root's that waits behind the new shell. The shell takes the place
 * of this one, so signals, the exit status and jobs are what they'd be without su.
 */
#include <sys/param.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <paths.h>
#include <pwd.h>
#include <readpassphrase.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <ttyent.h>
#include <unistd.h>

#include "access.h"
#include "name.h"
#include "password.h"
#include "user.h"

enum { ROOM = 4096 };		/* for the text of an account */

/* What stands for the password of somebody who doesn't exist. It takes as long to
 * check as a real one, and nothing fits. */
static const char nobody[] = "$6$0123456789abcdef$......................"
    "................................................................";

extern char **environ;

static struct place at;

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: su [-] [-flms] [-c class] [user [argument ...]]"
	    "\n");
	exit(1);
}

/* ---- May they? ---- */

static const char *
where(void)
{
	static char text[MAXPATHLEN + 16];

	if (at.tty)
		snprintf(text, sizeof(text), " on %s%s", _PATH_DEV, at.tty);
	return text;
}

/* Everybody who's wrong gets the same answer. */
static _Noreturn void
refuse(const char *caller, const char *target, const char *why)
{
	/* What isn't a name may be a password that was typed in the wrong place. */
	syslog(LOG_AUTH | LOG_WARNING, "BAD SU %s to %s%s", caller,
	    name_fits(target) ? target : "?", where());
	errx(1, "%s", why);
}

static bool
in_wheel(const struct passwd *pw)
{
	struct group *g = getgrnam("wheel");

	if (!g)
		return false;
	for (char **who = g->gr_mem; *who; who++)
		if (!strcmp(*who, pw->pw_name))
			return true;
	return pw->pw_gid == g->gr_gid;
}

static bool
password_right(const char *name, const struct passwd *pw)
{
	const char *stored = pw ? pw->pw_passwd : nobody;
	char prompt[64], given[PASSWORD_MOST + 2];
	bool right = false;

	if (!*stored)
		return true;	/* There is none: anybody can. */
	if (name_fits(name))
		snprintf(prompt, sizeof(prompt), "%s's password: ", name);
	else
		strlcpy(prompt, "Password: ", sizeof(prompt));
	/* Without a terminal it's read from the input, which is what scripts and
	 * "ssh computer su" need. */
	if (!readpassphrase(prompt, given, sizeof(given), RPP_ECHO_OFF))
		errx(1, "there's no password");
	if (password_known(stored))
		right = password_fits(given, stored);
	else {
		(void)password_fits(given, nobody);
		if (pw && *stored != '*' && *stored != '!')
			syslog(LOG_AUTH | LOG_WARNING, "%s: the password is "
			    "stored in an old way. Set it again with passwd",
			    pw->pw_name);
	}
	explicit_bzero(given, sizeof(given));
	return right && pw;
}

/* root may become anybody. Others need the password, except for themselves, and only
 * members of wheel may become root at all. */
static void
check(const struct passwd *from, const char *name, const struct passwd *pw)
{
	if (!from->pw_uid) {
		if (!pw)
			errx(1, "%s: no such user", name);
		return;
	}
	if (pw && !pw->pw_uid && !in_wheel(from))
		refuse(from->pw_name, name, "only members of the group wheel "
		    "can become root");
	if (pw && pw->pw_uid == from->pw_uid)
		return;
	if (!password_right(name, pw)) {
		sleep(1);
		refuse(from->pw_name, name, "that isn't right");
	}
}

/* What pw(8) puts before the password of an account that's locked */
static bool
locked(const struct passwd *pw)
{
	static const char sign[] = "*LOCKED*";

	return !strncmp(pw->pw_passwd, sign, sizeof(sign) - 1);
}

/* ---- The shell ---- */

/* Is it one of those in /etc/shells? */
static bool
usual_shell(const char *shell)
{
	const char *s;
	bool found = false;

	setusershell();
	while (!found && (s = getusershell()))
		found = !strcmp(s, shell);
	endusershell();
	return found;
}

static const char *
file_name(const char *path)
{
	const char *slash = strrchr(path, '/');

	return slash ? slash + 1 : path;
}

static void
put(const char *name, const char *value)
{
	if (setenv(name, value, 1))
		err(1, "%s", name);
}

static void
new_environment(const struct user_class *c, const struct passwd *pw,
    const char *shell, bool login)
{
	static char *none[] = { NULL };
	const char *term = getenv("TERM");

	if (login) {
		if (term && !(term = strdup(term)))
			err(1, NULL);
		environ = none;
		if (term)
			put("TERM", term);
	}
	put("HOME", pw->pw_dir);
	put("SHELL", shell);
	/* Someone who just works as root for a while is still who they are. */
	if (login || pw->pw_uid) {
		put("USER", pw->pw_name);
		put("LOGNAME", pw->pw_name);
	}
	if (login)
		user_environment(c, pw);
}

/* The shell, its name, what su adds, and what came after the user */
static _Noreturn void
run(const char *shell, bool login, bool fast, bool keep, char **rest, int n)
{
	char **argv = calloc((size_t)n + 4, sizeof(*argv));
	const char *name = file_name(shell);
	bool csh = !strcmp(name, "csh") || !strcmp(name, "tcsh");
	int i = 0;

	if (!argv || asprintf(&argv[i++], "%s%s", login ? "-" : "", name) < 0)
		err(1, NULL);
	/* csh(1) doesn't read a .cshrc of someone else unless it's told so. */
	if (csh && (fast || keep))
		argv[i++] = __DECONST(char *, fast ? "-f" : "-m");
	memcpy(argv + i, rest, (size_t)n * sizeof(*argv));
	execv(shell, argv);
	err(errno == ENOENT ? 127 : 126, "%s", shell);
}

/* A copy, as later calls of getpwnam(3) would overwrite it */
static struct passwd *
look_up(const char *name, struct passwd *pw, char *room)
{
	struct passwd *found;

	return getpwnam_r(name, pw, room, ROOM, &found) ? NULL : found;
}

/* More than one name can have the same ID. Then it's the one that logged in. */
static struct passwd *
who_calls(struct passwd *pw, char *room)
{
	const char *name = getlogin();
	struct passwd *found = name ? look_up(name, pw, room) : NULL;

	if (found && found->pw_uid == getuid())
		return found;
	return getpwuid_r(getuid(), pw, room, ROOM, &found) ? NULL : found;
}

int
main(int argc, char **argv)
{
	static char room[2][ROOM], tty[MAXPATHLEN];
	struct passwd one, two, *from, *pw;
	bool login = false, fast = false, keep = false, label = false;
	const char *class_name = NULL, *name = "root", *shell, *why;
	struct user_class class;
	unsigned what;
	int ch;

	/* Nothing may land in a file that takes the place of the first three. The others
	 * are for the shell, and nothing here is opened for longer than it's read. */
	while ((ch = open(_PATH_DEVNULL, O_RDWR)) >= 0 && ch <= 2)
		;
	if (ch > 2)
		close(ch);
	setprogname("su");
	while ((ch = getopt(argc, argv, "-c:flms")) != -1)
		switch (ch) {
		case '-':
		case 'l': login = true; keep = false; break;
		case 'm': keep = true; login = false; break;
		case 'f': fast = true; break;
		case 's': label = true; break;
		case 'c': class_name = optarg; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	if (argc) {
		name = *argv++;
		argc--;
	}
	if (geteuid())
		errx(1, "it can't work here: it isn't installed for root, or "
		    "this is an app's box");
	if (class_name && getuid())
		errx(1, "only root can choose a class with -c. To run a "
		    "command, name the user first: su root -c command");
	openlog("su", LOG_PID, LOG_AUTH);
	if (!(from = who_calls(&one, room[0])))
		errx(1, "there's no account with the ID %u", getuid());
	explicit_bzero(from->pw_passwd, strlen(from->pw_passwd));
	for (int fd = 2; fd >= 0 && !at.tty; fd--)
		if (!ttyname_r(fd, tty, sizeof(tty)) && !strncmp(tty,
		    _PATH_DEV, strlen(_PATH_DEV)))
			at.tty = tty + strlen(_PATH_DEV);

	pw = look_up(name, &two, room[1]);
	check(from, name, pw);
	if (locked(pw))
		errx(1, "%s: this account is locked", name);
	explicit_bzero(pw->pw_passwd, strlen(pw->pw_passwd));
	if (class_name)
		pw->pw_class = __DECONST(char *, class_name);
	class_open(&class, pw);
	if (class_name && (!class.record || strcmp(class.name, class_name)))
		errx(1, "there's no class \"%s\" in /etc/login.conf",
		    class_name);
	if ((why = access_refused_to(&class, pw, &at))) {
		syslog(LOG_AUTH | LOG_NOTICE, "%s to %s%s refused: %s",
		    from->pw_name, name, where(), why);
		errx(1, "%s: %s", name, why);
	}
	shell = *pw->pw_shell ? pw->pw_shell : _PATH_BSHELL;
	if (keep) {
		/* An account whose shell isn't a usual one isn't for working with a
		 * shell, and its password doesn't change that. */
		if (from->pw_uid && !usual_shell(shell))
			errx(1, "%s: %s isn't in /etc/shells, so only root can "
			    "use another shell for this account", name, shell);
		shell = *from->pw_shell ? from->pw_shell : _PATH_BSHELL;
	}
	if (from->pw_uid)
		syslog(LOG_AUTH | LOG_NOTICE, "%s to %s%s", from->pw_name,
		    name, where());

	what = label ? USER_LABEL : 0;
	if (login)
		what |= USER_LIMITS | USER_MASK | USER_OWN;
	else if (class_name || !pw->pw_uid)
		what |= USER_LIMITS;
	if (!user_become(&class, pw, what))
		errx(1, "couldn't become %s", name);
	/* From here on it's the user who opens things. */
	if (login && chdir(pw->pw_dir))
		err(1, "the home folder %s", pw->pw_dir);
	if (!keep)
		new_environment(&class, pw, shell, login);
	endpwent();
	endgrent();
	endttyent();
	closelog();
	run(shell, login, fast, keep, argv, argc);
}
