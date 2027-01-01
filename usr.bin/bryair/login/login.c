/* SPDX-License-Identifier: 0BSD */
/*
 * login: ask for a name and a password, and start that user's shell.
 *
 * getty(8) runs it on a terminal. This process stays there as root until the shell
 * ends, to write down when that was and to take the terminal back.
 */
#include <sys/param.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <glob.h>
#include <grp.h>
#include <paths.h>
#include <pwd.h>
#include <readpassphrase.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <termios.h>
#include <time.h>
#include <ttyent.h>
#include <unistd.h>
#include <utmpx.h>

#include "access.h"
#include "accounts.h"
#include "password.h"
#include "user.h"

enum { SECONDS = 300, DAY = 86400, WARN = 14 * DAY };

/* What stands for the password of somebody who doesn't exist. It takes as long to
 * check as a real one, and nothing fits. */
static const char nobody[] = "$6$0123456789abcdef$......................"
    "................................................................";

extern char **environ;

static struct place at;
static char tty_path[MAXPATHLEN];
static gid_t tty_gid;

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: login [-fp] [-h host] [user]\n");
	exit(1);
}

static void
too_slow(int signal)
{
	static const char text[] = "\nThis took too long.\n";
	struct termios t;

	(void)signal;
	(void)write(1, text, sizeof(text) - 1);
	/* It may have come while a password was typed. */
	if (!tcgetattr(0, &t)) {
		t.c_lflag |= ECHO;
		(void)tcsetattr(0, TCSANOW, &t);
	}
	_exit(1);
}

/* Without one for them, the kernel throws some signals away that are waited for. */
static void
no_op(int signal)
{
	(void)signal;
}

/* ---- Who is it? ---- */

/* Names with other letters can't be accounts, and would only do harm in the log. */
static bool
name_fits(const char *name)
{
	for (const char *p = name; *p; p++)
		if (*p <= ' ' || *p > '~' || *p == ':' || *p == '/')
			return false;
	return *name && *name != '-' && strlen(name) < MAXLOGNAME;
}

static void
ask_name(char *name, size_t size, const char *prompt)
{
	char line[256];

	for (;;) {
		fputs(prompt, stdout);
		fflush(stdout);
		if (!fgets(line, sizeof(line), stdin)) {
			putchar('\n');
			exit(0);
		}
		if (!strchr(line, '\n'))
			while (!feof(stdin) && getchar() != '\n')
				;
		line[strcspn(line, "\n")] = '\0';
		if (name_fits(line)) {
			strlcpy(name, line, size);
			return;
		}
		if (*line)
			puts("This can't be a user name.");
	}
}

/* A copy, as later calls of getpwnam(3) would overwrite it */
static struct passwd *
look_up(const char *name, struct passwd *pw, char *room, size_t size)
{
	struct passwd *found;

	explicit_bzero(room, size);
	return getpwnam_r(name, pw, room, size, &found) ? NULL : found;
}

static bool
password_right(const struct passwd *pw, const char *prompt)
{
	const char *stored = pw ? pw->pw_passwd : nobody;
	char given[PASSWORD_MOST + 2];
	bool right;

	if (!*stored)
		return true;	/* There is none: anybody can log in. */
	if (!readpassphrase(prompt, given, sizeof(given), RPP_ECHO_OFF |
	    RPP_REQUIRE_TTY))
		exit(1);
	if (password_known(stored))
		right = password_fits(given, stored);
	else {
		(void)password_fits(given, nobody);
		right = false;
		if (*stored != '*' && *stored != '!')
			syslog(LOG_AUTH | LOG_WARNING, "%s: the password is "
			    "stored in an old way. Set it again with passwd",
			    pw->pw_name);
	}
	explicit_bzero(given, sizeof(given));
	return right && pw;
}

static void
note_failures(const char *name, int n)
{
	/* The name may be a password that was typed too early. That's why only
	 * the log that nobody but root can read has it. */
	syslog(LOG_AUTHPRIV | LOG_NOTICE, "%d LOGIN FAILURE%s ON %s%s%s, %s", n,
	    n > 1 ? "S" : "", at.tty, at.host ? " FROM " : "", at.host ?
	    at.host : "", name);
}

/* Shows the file if it's there. It's read with the rights of who runs this. */
static bool
show(const char *path)
{
	char buf[4096];
	FILE *f = fopen(path, "re");
	size_t n;

	if (!f)
		return false;
	while ((n = fread(buf, 1, sizeof(buf), f)) > 0)
		fwrite(buf, 1, n, stdout);
	fclose(f);
	return true;
}

static void
warn_before(const char *what, time_t when, long long notice)
{
	time_t now = time(NULL);
	char date[64];
	struct tm tm;

	if (!when || when <= now || when - now > notice ||
	    !localtime_r(&when, &tm))
		return;
	strftime(date, sizeof(date), "%A, %e %B %Y, %H:%M", &tm);
	printf("%s on %s.\n", what, date);
}

/* In a process of its own, as it gets rid of more than login can spare */
static bool
change_password(const struct passwd *pw)
{
	int status;
	pid_t pid;

	puts("This password has to be changed now.");
	fflush(stdout);
	if ((pid = fork()) < 0)
		return false;
	if (!pid) {
		signal(SIGALRM, SIG_DFL);
		alarm(SECONDS);
		_exit(!accounts_ask_new(pw));
	}
	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR)
			return false;
	return WIFEXITED(status) && !WEXITSTATUS(status);
}

/* Everything that's left to check once it's sure who it is */
static void
check_account(const struct user_class *c, const struct passwd *pw)
{
	const char *why = access_refused(c, pw, &at);
	char *path;

	if (why) {
		syslog(LOG_AUTH | LOG_NOTICE, "%s on %s refused: %s",
		    pw->pw_name, at.tty, why);
		puts(why);
		sleep(2);
		exit(1);
	}
	if (!class_has(c, "ignorenologin")) {
		path = class_text(c, "nologin", _PATH_NOLOGIN);
		if (path && !access(path, F_OK)) {
			puts("Nobody can log in at the moment.");
			show(path);
			fflush(stdout);
			sleep(2);
			exit(1);
		}
		free(path);
	}
	if (pw->pw_change && time(NULL) >= pw->pw_change) {
		if (!change_password(pw))
			exit(1);
	} else
		warn_before("This password expires", pw->pw_change, class_time(
		    c, "warnpassword", WARN));
	warn_before("This account expires", pw->pw_expire, class_time(c,
	    "warnexpire", WARN));
}

/* ---- The terminal ---- */

/* fbtab(5): devices that belong to who logs in on a certain terminal */
static void
give_devices(const struct passwd *pw)
{
	FILE *f = fopen("/etc/fbtab", "re");
	char *line = NULL, *next, *tty, *mode, *word, *end;
	size_t size = 0;

	while (f && getline(&line, &size, f) > 0) {
		glob_t found;
		long bits;

		line[strcspn(line, "#\n")] = '\0';
		next = line + strspn(line, " \t");
		tty = strsep(&next, " \t");
		if (!next || strcmp(tty, tty_path))
			continue;
		next += strspn(next, " \t");
		mode = strsep(&next, " \t");
		bits = strtol(mode, &end, 8);
		if (!next || *end || end == mode || bits < 0 || bits > 0777) {
			syslog(LOG_ERR, "/etc/fbtab: the line of %s isn't "
			    "right", tty);
			continue;
		}
		next += strspn(next, " \t");
		while ((word = strsep(&next, ": \t"))) {
			if (strncmp(word, "/dev/", 5) || strstr(word, "..") ||
			    glob(word, 0, NULL, &found))
				continue;
			for (size_t i = 0; i < found.gl_pathc; i++)
				if (chown(found.gl_pathv[i], pw->pw_uid,
				    pw->pw_gid) || chmod(found.gl_pathv[i],
				    (mode_t)bits))
					syslog(LOG_ERR, "%s: %m",
					    found.gl_pathv[i]);
			globfree(&found);
		}
	}
	free(line);
	if (f)
		fclose(f);
}

static void
give_terminal(uid_t uid, gid_t gid)
{
	/* By what's open, as the name could be another one's by now */
	if ((fchown(0, uid, gid) || fchmod(0, 0600)) && errno != EROFS &&
	    errno != ENXIO && errno != ENOTTY)
		syslog(LOG_ERR, "%s: %m", tty_path);
}

/* For who(1) and last(1) */
static void
note_login(const char *name, pid_t pid, bool in)
{
	struct utmpx ut = { .ut_type = in ? USER_PROCESS : DEAD_PROCESS,
	    .ut_pid = pid };
	size_t n = strlen(at.tty);

	gettimeofday(&ut.ut_tv, NULL);
	strlcpy(ut.ut_line, at.tty, sizeof(ut.ut_line));
	/* The end of the name is what's different from others. */
	memcpy(ut.ut_id, at.tty + (n > sizeof(ut.ut_id) ? n - sizeof(ut.ut_id) :
	    0), MIN(n, sizeof(ut.ut_id)));
	if (in) {
		strlcpy(ut.ut_user, name, sizeof(ut.ut_user));
		if (at.host)
			strlcpy(ut.ut_host, at.host, sizeof(ut.ut_host));
	}
	if (!pututxline(&ut))
		syslog(LOG_WARNING, "writing down the login: %m");
}

/* ---- The user's shell ---- */

static void
new_environment(const struct user_class *c, const struct passwd *pw, bool keep)
{
	static char *none[] = { NULL };
	char *term = getenv("TERM");
	struct ttyent *t;
	char dir[64];

	if (term && *term && !strchr(term, '/'))
		term = strdup(term);
	else if ((t = getttynam(at.tty)) && t->ty_type && *t->ty_type &&
	    strcmp(t->ty_type, "unknown"))
		term = strdup(t->ty_type);
	else
		term = class_text(c, "term", "dumb");
	if (!keep)
		environ = none;
	if (!term || setenv("TERM", term, 1) || setenv("HOME", pw->pw_dir, 1) ||
	    setenv("SHELL", *pw->pw_shell ? pw->pw_shell : _PATH_BSHELL, 1) ||
	    setenv("USER", pw->pw_name, 1) ||
	    setenv("LOGNAME", pw->pw_name, 1))
		err(1, NULL);
	user_environment(c, pw);
	/* The desktop's login uses the same one. */
	snprintf(dir, sizeof(dir), "/var/run/user/%u", pw->pw_uid);
	if (!access(dir, W_OK))
		setenv("XDG_RUNTIME_DIR", dir, 1);
}

static void
greet(const struct user_class *c, const char *last)
{
	const char *mail = getenv("MAIL");
	struct stat st;
	char *path;

	if (class_has(c, "hushlogin") || !access(".hushlogin", F_OK))
		return;
	fputs(last, stdout);
	path = class_text(c, "welcome", "/etc/motd");
	if (path)
		show(path);
	free(path);
	if (!class_has(c, "nocheckmail") && mail && !stat(mail, &st) &&
	    st.st_size > 0)
		printf("You have %smail.\n", timespeccmp(&st.st_mtim,
		    &st.st_atim, >) ? "new " : "");
}

static _Noreturn void
run_shell(const struct user_class *c, const struct passwd *pw, bool keep,
    const char *last)
{
	static const int plain[] = { SIGALRM, SIGHUP, SIGINT, SIGQUIT, SIGTERM,
	    SIGTSTP, SIGCHLD, SIGPIPE };
	char *shell, name[MAXPATHLEN];
	sigset_t all;

	/* A job of its own, as shells like it */
	setpgid(0, 0);
	signal(SIGTTOU, SIG_IGN);
	tcsetpgrp(0, getpid());
	signal(SIGTTOU, SIG_DFL);
	for (size_t i = 0; i < nitems(plain); i++)
		signal(plain[i], SIG_DFL);
	sigemptyset(&all);
	sigprocmask(SIG_SETMASK, &all, NULL);

	if (!user_become(c, pw))
		errx(1, "couldn't become %s", pw->pw_name);
	/* From here on it's the user who opens things. */
	new_environment(c, pw, keep);
	if (chdir(pw->pw_dir)) {
		if (class_has(c, "requirehome"))
			errx(1, "%s: can't be opened, and has to be",
			    pw->pw_dir);
		printf("There's no home folder %s, so this is / instead.\n",
		    pw->pw_dir);
		setenv("HOME", "/", 1);
		if (chdir("/"))
			err(1, "/");
	}
	greet(c, last);
	fflush(stdout);
	shell = class_text(c, "shell", *pw->pw_shell ? pw->pw_shell :
	    _PATH_BSHELL);
	if (!shell)
		err(1, NULL);
	snprintf(name, sizeof(name), "-%s", strrchr(shell, '/') ?
	    strrchr(shell, '/') + 1 : shell);
	closelog();
	endttyent();
	closefrom(3);
	execlp(shell, name, (char *)NULL);
	err(1, "%s", shell);
}

/* Until the shell ends. When the terminal is gone, or this is to stop, the shell is
 * told. */
static int
stay(pid_t shell, const sigset_t *awaited)
{
	int got, status;
	pid_t pid, front;

	for (;;) {
		while ((pid = waitpid(shell, &status, WNOHANG | WUNTRACED)) ==
		    shell) {
			if (!WIFSTOPPED(status))
				return WIFEXITED(status) ?
				    WEXITSTATUS(status) : 128 +
				    WTERMSIG(status);
			/* There's nobody else who could go on with it. */
			kill(-shell, SIGCONT);
		}
		if (pid < 0 && errno != EINTR)
			return 1;
		if (!sigwait(awaited, &got) && got != SIGCHLD) {
			/* and what it's running just now */
			if ((front = tcgetpgrp(0)) > 1 && front != shell &&
			    front != getpgrp())
				kill(-front, got);
			kill(-shell, got);
			kill(-shell, SIGCONT);
		}
	}
}

static const char *
last_login(const struct passwd *pw)
{
	static char text[256];
	struct utmpx *ut;
	char date[64];
	struct tm tm;

	*text = '\0';
	if (setutxdb(UTXDB_LASTLOGIN, NULL) == 0) {
		if ((ut = getutxuser(pw->pw_name)) &&
		    localtime_r(&ut->ut_tv.tv_sec, &tm)) {
			strftime(date, sizeof(date), "%A, %e %B %Y, %H:%M",
			    &tm);
			snprintf(text, sizeof(text), "Last login: %s, on %s%s"
			    "%s\n", date, ut->ut_line, *ut->ut_host ?
			    " from " : "", ut->ut_host);
		}
		endutxent();
	}
	return text;
}

/* /var/run/user/1001, for what programs of one user say to each other */
static void
make_run_folder(const struct passwd *pw)
{
	char dir[64];

	snprintf(dir, sizeof(dir), "/var/run/user/%u", pw->pw_uid);
	if ((mkdir("/var/run/user", 0755) && errno != EEXIST) ||
	    (mkdir(dir, 0700) && errno != EEXIST) ||
	    lchown(dir, pw->pw_uid, pw->pw_gid))
		syslog(LOG_WARNING, "%s: %m", dir);
}

int
main(int argc, char **argv)
{
	char name[MAXLOGNAME] = "", room[4096];
	struct passwd mine, *pw = NULL;
	struct user_class class, usual;
	const char *last, *before;
	char *ask, *ask_password, old[MAXLOGNAME] = "";
	long long patience, most;
	struct group *g;
	struct stat st;
	sigset_t awaited;
	uid_t caller = getuid();
	bool known = false, keep = false;
	int ch, tries = 0, status;
	pid_t pid;

	/* Nothing may land in a file that takes the place of the first three. */
	while ((ch = open(_PATH_DEVNULL, O_RDWR)) >= 0 && ch <= 2)
		;
	closefrom(3);
	setprogname("login");
	while ((ch = getopt(argc, argv, "fh:p")) != -1)
		switch (ch) {
		case 'f': known = true; break;
		case 'h': at.host = optarg; break;
		case 'p': keep = true; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	if (argc > 1)
		usage();
	if (geteuid())
		errx(1, "only root can run it");
	if (caller && at.host)
		errx(1, "only root can say where somebody comes from");
	if (caller && keep)
		errx(1, "only root can keep the environment");
	if (ttyname_r(0, tty_path, sizeof(tty_path)) || strncmp(tty_path,
	    _PATH_DEV, strlen(_PATH_DEV)) || fstat(0, &st))
		errx(1, "this isn't a terminal");
	at.tty = tty_path + strlen(_PATH_DEV);
	tty_gid = (g = getgrnam("tty")) ? g->gr_gid : 0;
	openlog("login", LOG_PID, LOG_AUTH);
	umask(022);
	if (chdir("/"))
		err(1, "/");
	if (argc) {
		if (!name_fits(*argv))
			errx(1, "this can't be a user name");
		strlcpy(name, *argv, sizeof(name));
	}
	signal(SIGALRM, too_slow);
	alarm(SECONDS);

	/* How to ask is the same for everybody, as it isn't known yet who it is. */
	class_open(&usual, &(struct passwd){ .pw_name = name, .pw_uid = 1 });
	ask = class_text(&usual, "login_prompt", "login: ");
	ask_password = class_text(&usual, "passwd_prompt", "Password:");
	patience = class_number(&usual, "login-backoff", 3);
	most = class_number(&usual, "login-retries", 10);
	if (!ask || !ask_password)
		err(1, NULL);

	if (known) {
		if (!*name)
			usage();
		pw = look_up(name, &mine, room, sizeof(room));
		if (!pw || (caller && pw->pw_uid != caller))
			errx(1, "only root can log in others without their "
			    "password");
	}
	while (!known) {
		if (!*name)
			ask_name(name, sizeof(name), ask);
		pw = look_up(name, &mine, room, sizeof(room));
		known = password_right(pw, ask_password);
		if (known)
			break;
		puts("Login incorrect");
		tries++;
		note_failures(name, 1);
		if (most >= 0 && tries >= most) {
			syslog(LOG_AUTH | LOG_NOTICE, "REPEATED LOGIN FAILURES "
			    "ON %s", at.tty);
			sleep(10);
			return 1;
		}
		if (patience >= 0 && tries > patience) {
			fflush(stdout);
			sleep((unsigned)MIN(tries - patience, 12) * 5);
		}
		*name = '\0';
	}
	explicit_bzero(pw->pw_passwd, strlen(pw->pw_passwd));
	class_open(&class, pw);
	check_account(&class, pw);
	alarm(0);

	/* ---- From here on they are in. ---- */

	last = last_login(pw);
	make_run_folder(pw);
	give_devices(pw);
	give_terminal(pw->pw_uid, tty_gid);
	if ((before = getlogin()))
		strlcpy(old, before, sizeof(old));
	if (setlogin(pw->pw_name))
		syslog(LOG_ERR, "setlogin: %m");
	note_login(pw->pw_name, getpid(), true);
	syslog(LOG_AUTH | LOG_INFO, "login on %s%s%s as %s", at.tty, at.host ?
	    " from " : "", at.host ? at.host : "", pw->pw_name);
	if (!pw->pw_uid)
		syslog(LOG_AUTH | LOG_NOTICE, "ROOT LOGIN (%s) ON %s%s%s",
		    pw->pw_name, at.tty, at.host ? " FROM " : "", at.host ?
		    at.host : "");
	fflush(stdout);

	sigemptyset(&awaited);
	sigaddset(&awaited, SIGCHLD);
	sigaddset(&awaited, SIGHUP);
	sigaddset(&awaited, SIGTERM);
	sigprocmask(SIG_BLOCK, &awaited, NULL);
	signal(SIGCHLD, no_op);
	signal(SIGHUP, no_op);
	signal(SIGTERM, no_op);
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	signal(SIGTSTP, SIG_IGN);
	signal(SIGTTOU, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	if ((pid = fork()) < 0)
		syslog(LOG_ERR, "fork: %m");
	if (!pid)
		run_shell(&class, pw, keep, last);
	if (pid > 0) {
		setproctitle("%s on %s", pw->pw_name, at.tty);
		status = stay(pid, &awaited);
	} else
		status = 1;
	/* If a shell started this, its session goes on. If not, it ends with this process,
	 * and the kernel tells those who still use the terminal. */
	if (getsid(0) != getpid()) {
		(void)tcsetpgrp(0, getpgrp());
		if (*old)
			(void)setlogin(old);
	}
	note_login(pw->pw_name, getpid(), false);
	give_terminal(st.st_uid, st.st_gid);
	return status;
}
