/* SPDX-License-Identifier: 0BSD */
/*
 * root: run one command as root, for people who may change the system. It asks for
 * their own password, and then not again for a few minutes in the same terminal.
 */
#include <sys/param.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <sys/user.h>

#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <login_cap.h>
#include <paths.h>
#include <pwd.h>
#include <readpassphrase.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "password.h"

#define SETTINGS "/etc/root.conf"
#define REMEMBERED "/var/run/root"

enum { ALWAYS = 0, NEVER = -1 };

struct person {
	uid_t uid;
	gid_t gid;
	char name[MAXLOGNAME], home[MAXPATHLEN], shell[MAXPATHLEN], hash[256];
};

static char who[1024] = "wheel";
static long ask = 5;		/* minutes, ALWAYS or NEVER */

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: root [-u user] [command [argument ...]]\n"
	    "       root -k\n");
	exit(1);
}

/* Everything that goes wrong after the first check is also in the log. */
static _Noreturn void __printflike(2, 3)
refuse(const char *caller, const char *fmt, ...)
{
	char text[256];
	va_list ap;

	va_start(ap, fmt);
	vsnprintf(text, sizeof(text), fmt, ap);
	va_end(ap);
	syslog(LOG_AUTH | LOG_WARNING, "%s: %s", caller, text);
	errx(1, "%s", text);
}

static void
look_up(struct person *p, const struct passwd *pw)
{
	p->uid = pw->pw_uid;
	p->gid = pw->pw_gid;
	if (strlcpy(p->name, pw->pw_name, sizeof(p->name)) >=
	    sizeof(p->name) ||
	    strlcpy(p->home, pw->pw_dir, sizeof(p->home)) >=
	    sizeof(p->home) ||
	    strlcpy(p->shell, *pw->pw_shell ? pw->pw_shell : _PATH_BSHELL,
	    sizeof(p->shell)) >= sizeof(p->shell) ||
	    strlcpy(p->hash, pw->pw_passwd, sizeof(p->hash)) >=
	    sizeof(p->hash))
		errx(1, "%s: this account has something too long",
		    pw->pw_name);
}

/* "who = wheel, fred" and "ask = 5", "always" or "never" */
static void
read_settings(void)
{
	int fd = open(SETTINGS, O_RDONLY | O_NOFOLLOW | O_NONBLOCK |
	    O_CLOEXEC), n = 0;
	char line[1024], *key, *value, *end;
	struct stat st;
	FILE *f;

	if (fd < 0) {
		if (errno == ENOENT)
			return;
		err(1, "%s", SETTINGS);
	}
	if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_uid ||
	    (st.st_mode & (S_IWGRP | S_IWOTH)))
		errx(1, "%s: only root may be able to write it", SETTINGS);
	if (!(f = fdopen(fd, "r")))
		err(1, "%s", SETTINGS);
	while (fgets(line, sizeof(line), f)) {
		n++;
		if (!strchr(line, '\n') && !feof(f))
			errx(1, "%s, line %d: too long", SETTINGS, n);
		line[strcspn(line, "#\n")] = '\0';
		key = line + strspn(line, " \t");
		if (!*key)
			continue;
		if (!(value = strchr(key, '=')))
			errx(1, "%s, line %d: there's no \"=\"", SETTINGS, n);
		*value++ = '\0';
		key[strcspn(key, " \t")] = '\0';
		value += strspn(value, " \t");
		for (end = value + strlen(value); end > value &&
		    isspace((unsigned char)end[-1]); )
			*--end = '\0';
		if (!strcmp(key, "who"))
			strlcpy(who, value, sizeof(who));
		else if (!strcmp(key, "ask")) {
			errno = 0;
			if (!strcmp(value, "always"))
				ask = ALWAYS;
			else if (!strcmp(value, "never"))
				ask = NEVER;
			else if ((ask = strtol(value, &end, 10)) < 0 || *end ||
			    end == value || errno || ask > 24 * 60)
				errx(1, "%s, line %d: \"ask\" is always, "
				    "never, or minutes up to a day", SETTINGS,
				    n);
		} else
			errx(1, "%s, line %d: \"%s\" is unknown", SETTINGS, n,
			    key);
	}
	if (ferror(f))
		err(1, "%s", SETTINGS);
	fclose(f);
}

/* Whether "who" has the name, or a group they are in */
static int
allowed(const struct person *p)
{
	gid_t groups[NGROUPS_MAX + 1];
	int n = nitems(groups);
	char list[sizeof(who)], *next = list, *word;

	/* As it's written down, and not what this process happens to have */
	if (getgrouplist(p->name, p->gid, groups, &n) < 0)
		n = nitems(groups);
	strlcpy(list, who, sizeof(list));
	while ((word = strsep(&next, ", \t"))) {
		struct group *g;

		if (!*word)
			continue;
		if (!strcmp(word, p->name))
			return 1;
		if ((g = getgrnam(word)))
			for (int i = 0; i < n; i++)
				if (groups[i] == g->gr_gid)
					return 1;
	}
	return 0;
}

/*
 * What tells this terminal's session from any other: the terminal, the session, and
 * when its first process started, as numbers are used again.
 */
struct place {
	dev_t tty;
	pid_t session;
	struct timeval began;
};

static int
find_place(struct place *p)
{
	int mib[4] = { CTL_KERN, KERN_PROC, KERN_PROC_PID, getpid() };
	struct kinfo_proc k;
	size_t size = sizeof(k);

	memset(p, 0, sizeof(*p));
	if (sysctl(mib, nitems(mib), &k, &size, NULL, 0) || size != sizeof(k)
	    || k.ki_tdev == NODEV)
		return 0;
	p->tty = k.ki_tdev;
	p->session = mib[3] = k.ki_sid;
	size = sizeof(k);
	if (sysctl(mib, nitems(mib), &k, &size, NULL, 0) || size != sizeof(k))
		return 0;
	p->began = k.ki_start;
	return 1;
}

struct memory {
	struct place place;
	struct timespec when;	/* since the computer started */
};

static int
memory_path(char *path, size_t size, uid_t uid, const struct place *p)
{
	struct stat st;

	if (mkdir(REMEMBERED, 0700) && errno != EEXIST)
		return 0;
	if (lstat(REMEMBERED, &st) || !S_ISDIR(st.st_mode) || st.st_uid ||
	    (st.st_mode & (S_IRWXG | S_IRWXO)))
		return 0;
	return (size_t)snprintf(path, size, "%s/%u-%jx-%d", REMEMBERED, uid,
	    (uintmax_t)p->tty, (int)p->session) < size;
}

static int
remembered(const char *path, const struct place *p)
{
	int fd = open(path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
	struct timespec now;
	struct memory m;
	ssize_t n;

	if (fd < 0)
		return 0;
	n = read(fd, &m, sizeof(m));
	close(fd);
	return n == (ssize_t)sizeof(m) && m.place.tty == p->tty &&
	    m.place.session == p->session &&
	    m.place.began.tv_sec == p->began.tv_sec &&
	    m.place.began.tv_usec == p->began.tv_usec &&
	    !clock_gettime(CLOCK_BOOTTIME, &now) && now.tv_sec >=
	    m.when.tv_sec && now.tv_sec - m.when.tv_sec < ask * 60;
}

static void
remember(const char *path, const struct place *p)
{
	struct memory m;
	int fd;

	memset(&m, 0, sizeof(m));
	m.place = *p;
	if (clock_gettime(CLOCK_BOOTTIME, &m.when))
		return;
	(void)unlink(path);
	fd = open(path, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
	    0600);
	if (fd < 0)
		return;
	if (write(fd, &m, sizeof(m)) != (ssize_t)sizeof(m))
		(void)unlink(path);
	close(fd);
}

static void
check_password(const struct person *p)
{
	char prompt[128], given[256];
	bool right;

	if (!*p->hash)
		return;		/* There is none: anybody can log in. */
	if (*p->hash == '*' || *p->hash == '!')
		refuse(p->name, "this account can't use a password");
	if (!password_known(p->hash))
		refuse(p->name, "this account's password is stored in an old "
		    "way. \"passwd\" can set it again");
	snprintf(prompt, sizeof(prompt), "Password of %s: ", p->name);
	for (int tries = 0; tries < 3; tries++) {
		if (!readpassphrase(prompt, given, sizeof(given),
		    RPP_REQUIRE_TTY))
			refuse(p->name, "there's no terminal to ask for the "
			    "password");
		right = password_fits(given, p->hash);
		explicit_bzero(given, sizeof(given));
		if (right)
			return;
		syslog(LOG_AUTH | LOG_WARNING, "%s: wrong password", p->name);
		sleep(1);
		warnx("that password isn't right");
	}
	exit(1);
}

/* What the command gets of the caller's environment */
static const char *const kept[] = { "TERM", "COLORTERM", "LANG", "LC_ALL",
    "LC_COLLATE", "LC_CTYPE", "LC_MESSAGES", "LC_MONETARY", "LC_NUMERIC",
    "LC_TIME", "http_proxy", "https_proxy", "ftp_proxy", "no_proxy",
    "HTTP_PROXY", "HTTPS_PROXY", "FTP_PROXY", "NO_PROXY" };

extern char **environ;

static void
new_environment(const struct person *from, const struct person *to)
{
	static char *none[] = { NULL };
	char *values[nitems(kept)];

	for (size_t i = 0; i < nitems(kept); i++) {
		values[i] = getenv(kept[i]);
		/* The first ones choose files, so they may only be names. */
		if (values[i] && i < 10 && strpbrk(values[i], "/%"))
			values[i] = NULL;
		if (values[i] && !(values[i] = strdup(values[i])))
			err(1, NULL);
	}
	environ = none;
	for (size_t i = 0; i < nitems(kept); i++)
		if (values[i] && setenv(kept[i], values[i], 1))
			err(1, NULL);
	if (setenv("PATH", "/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/sbin:"
	    "/usr/local/bin", 1) || setenv("HOME", to->home, 1) ||
	    setenv("SHELL", to->shell, 1) || setenv("USER", to->name, 1) ||
	    setenv("LOGNAME", to->name, 1) ||
	    setenv("ROOT_FROM", from->name, 1))
		err(1, NULL);
}

int
main(int argc, char **argv)
{
	const char *target = "root";
	struct person from, to;
	struct passwd *pw;
	struct place place;
	char path[MAXPATHLEN], cwd[MAXPATHLEN], line[1024] = "";
	int ch, forget = 0, known;

	/* Nothing may land in a file that takes the place of the first three. */
	while ((ch = open(_PATH_DEVNULL, O_RDWR)) >= 0 && ch <= 2)
		;
	if (ch > 2)
		close(ch);
	closefrom(3);
	setprogname("root");
	while ((ch = getopt(argc, argv, "+ku:")) != -1)
		switch (ch) {
		case 'k': forget = 1; break;
		case 'u': target = optarg; break;
		default: usage();
		}
	argc -= optind;
	argv += optind;
	if (geteuid())
		errx(1, "it can't work here: it isn't installed for root, or "
		    "this is an app's box");
	openlog("root", LOG_PID, LOG_AUTH);
	umask(022);
	if (!(pw = getpwuid(getuid())))
		errx(1, "there's no account with the ID %u", getuid());
	look_up(&from, pw);

	known = find_place(&place) &&
	    memory_path(path, sizeof(path), from.uid, &place);
	if (forget) {
		if (argc)
			usage();
		if (known && unlink(path) && errno != ENOENT)
			err(1, "%s", path);
		return 0;
	}
	if (!(pw = getpwnam(target)))
		errx(1, "%s: no such user", target);
	look_up(&to, pw);
	read_settings();
	if (from.uid) {
		if (!allowed(&from))
			refuse(from.name, "%s may not do this. Someone who can "
			    "change the system has to allow it", from.name);
		if (ask != NEVER) {
			if (!known || ask == ALWAYS || !remembered(path,
			    &place))
				check_password(&from);
			if (known && ask != ALWAYS)
				remember(path, &place);
		}
	}
	explicit_bzero(from.hash, sizeof(from.hash));
	explicit_bzero(to.hash, sizeof(to.hash));
	endpwent();

	for (int i = 0; i < argc; i++) {
		strlcat(line, " ", sizeof(line));
		strlcat(line, argv[i], sizeof(line));
	}
	if (!getcwd(cwd, sizeof(cwd)))
		strlcpy(cwd, "?", sizeof(cwd));
	syslog(LOG_AUTH | LOG_NOTICE, "%s in %s, as %s:%s", from.name, cwd,
	    to.name, argc ? line : " a shell");
	closelog();

	new_environment(&from, &to);
	if (!(pw = getpwuid(to.uid)) || setusercontext(NULL, pw, to.uid,
	    LOGIN_SETALL & ~(unsigned)(LOGIN_SETPATH | LOGIN_SETENV |
	    LOGIN_SETLOGIN)))
		err(1, "becoming %s", to.name);
	explicit_bzero(pw->pw_passwd, strlen(pw->pw_passwd));
	if (getuid() != to.uid || geteuid() != to.uid ||
	    getgid() != to.gid || getegid() != to.gid)
		errx(1, "couldn't become %s", to.name);
	if (argc) {
		execvp(*argv, argv);
		if (errno == ENOENT)
			errx(127, "%s: not found", *argv);
		err(126, "%s", *argv);
	}
	execl(to.shell, to.shell, (char *)NULL);
	err(126, "%s", to.shell);
}
