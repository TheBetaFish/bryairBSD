/* SPDX-License-Identifier: 0BSD */
#include "accounts.h"

#include <sys/param.h>
#include <sys/file.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <err.h>
#include <errno.h>
#include <fcntl.h>
#include <grp.h>
#include <limits.h>
#include <readpassphrase.h>
#include <signal.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "password.h"
#include "user.h"

#define ACCOUNTS "/etc/master.passwd"

enum { BIGGEST = 64 << 20, PATIENCE = 10 };
/* passwd(1) of FreeBSD, and the login window, take as many. */
enum { LONGEST = 127 };

extern char **environ;

/* From here on nothing that the caller set up can get in the way: limits, signals, the
 * environment and the user ID. */
static void
prepare(void)
{
	static char *none[] = { NULL };
	static const int most[] = { RLIMIT_CPU, RLIMIT_FSIZE, RLIMIT_DATA,
	    RLIMIT_STACK, RLIMIT_RSS, RLIMIT_NOFILE, RLIMIT_VMEM,
	    RLIMIT_SWAP };
	static const int ignored[] = { SIGHUP, SIGINT, SIGQUIT, SIGPIPE,
	    SIGALRM, SIGTERM, SIGTSTP, SIGTTOU, SIGXCPU, SIGXFSZ, SIGVTALRM,
	    SIGPROF, SIGUSR1, SIGUSR2 };
	struct rlimit r = { RLIM_INFINITY, RLIM_INFINITY };
	struct itimerval off = { 0 };

	environ = none;
	/* With the real ID of root, other programs of the caller can't send it signals. */
	if (setgid(0) || setgroups(0, NULL) || setuid(0))
		err(1, "setuid");
	for (size_t i = 0; i < nitems(ignored); i++)
		signal(ignored[i], SIG_IGN);
	signal(SIGCHLD, SIG_DFL);
	setitimer(ITIMER_REAL, &off, NULL);
	for (size_t i = 0; i < nitems(most); i++)
		if (setrlimit(most[i], &r))
			err(1, "setrlimit");
	r.rlim_cur = r.rlim_max = 0;
	setrlimit(RLIMIT_CORE, &r);
	setpriority(PRIO_PROCESS, 0, 0);
	umask(077);
	if (chdir("/"))
		err(1, "/");
}

/* The lock that pw(8), vipw(8) and chpass(1) use, too. They put a new file in its
 * place, and then the lock is on the old one. */
static int
lock_accounts(void)
{
	struct stat mine, now;
	int fd;

	for (int tries = 0;; tries++) {
		if ((fd = open(ACCOUNTS, O_RDONLY | O_CLOEXEC)) < 0) {
			warn(ACCOUNTS);
			return -1;
		}
		if (!flock(fd, LOCK_EX | LOCK_NB) && !fstat(fd, &mine) &&
		    !stat(ACCOUNTS, &now) && mine.st_ino == now.st_ino &&
		    mine.st_dev == now.st_dev)
			return fd;
		close(fd);
		if (tries == PATIENCE) {
			warnx("someone else is changing the accounts just now. "
			    "Try again later");
			return -1;
		}
		sleep(1);
	}
}

static void
forget(char *text, size_t n)
{
	explicit_bzero(text, n);
	free(text);
}

static char *
read_all(int fd, size_t *size)
{
	struct stat st;
	char *text = NULL;
	ssize_t n;

	*size = 0;
	if (fstat(fd, &st))
		return NULL;
	if (st.st_size < 0 || st.st_size > BIGGEST) {
		errno = EFBIG;
		return NULL;
	}
	if (!(text = malloc((size_t)st.st_size + 1)))
		return NULL;
	while (*size < (size_t)st.st_size && (n = read(fd, text + *size,
	    (size_t)st.st_size - *size)) != 0) {
		if (n < 0) {
			forget(text, (size_t)st.st_size + 1);
			return NULL;
		}
		*size += (size_t)n;
	}
	text[*size] = '\0';
	return text;
}

/* Where the line of an account begins, which is name:password:uid:gid:class:change:... */
static char *
find_line(char *text, const char *name)
{
	size_t n = strlen(name);

	for (char *p = text; p; p = strchr(p, '\n') ? strchr(p, '\n') + 1 : NULL)
		if (!strncmp(p, name, n) && p[n] == ':')
			return p;
	return NULL;
}

/* After that many ":" in this line, or NULL */
static char *
field(char *p, int n)
{
	for (; n > 0; n--, p++)
		if (*(p += strcspn(p, ":\n")) != ':')
			return NULL;
	return p;
}

static bool
write_with(FILE *f, char *text, size_t size, char *line, const char *stored,
    time_t change)
{
	char *password = field(line, 1), *uid = field(line, 2),
	    *old = field(line, 5), *after = field(line, 6);

	if (!after) {
		warnx("%s: the line of this account is broken", ACCOUNTS);
		return false;
	}
	/* All the rest stays as it is, byte for byte. */
	if (fwrite(text, 1, (size_t)(password - text), f) != (size_t)(password -
	    text) || fprintf(f, "%s:%.*s%lld:", stored, (int)(old - uid), uid,
	    (long long)change) < 0 || fwrite(after, 1, size - (size_t)(after -
	    text), f) != size - (size_t)(after - text) || fflush(f) ||
	    fsync(fileno(f))) {
		warn("writing the accounts");
		return false;
	}
	return true;
}

/* It checks the file, puts it in its place, and makes what getpwnam(3) reads. */
static bool
install(const char *path, const char *name)
{
	char *const args[] = { __DECONST(char *, "pwd_mkdb"),
	    __DECONST(char *, "-p"), __DECONST(char *, "-u"),
	    __DECONST(char *, name), __DECONST(char *, path), NULL };
	char *const none[] = { NULL };
	int status;
	pid_t pid;

	if ((errno = posix_spawn(&pid, "/usr/sbin/pwd_mkdb", NULL, NULL, args,
	    none))) {
		warn("pwd_mkdb");
		return false;
	}
	while (waitpid(pid, &status, 0) < 0)
		if (errno != EINTR) {
			warn("pwd_mkdb");
			return false;
		}
	return WIFEXITED(status) && !WEXITSTATUS(status);
}

static bool
store(const char *name, const char *stored, time_t change)
{
	char path[] = "/etc/passwd.XXXXXX", *text, *line;
	bool ok = false;
	size_t size;
	int lock, fd;
	FILE *f;

	if ((lock = lock_accounts()) < 0)
		return false;
	if (!(text = read_all(lock, &size)))
		warn(ACCOUNTS);
	else if (!(line = find_line(text, name)))
		warnx("%s: this account isn't in %s", name, ACCOUNTS);
	else if ((fd = mkostemp(path, O_CLOEXEC)) < 0)
		warn("/etc");
	else {
		if ((f = fdopen(fd, "w"))) {
			ok = write_with(f, text, size, line, stored, change);
			ok = !fclose(f) && ok && install(path, name);
		} else {
			warn(NULL);
			close(fd);
		}
		if (!ok)
			(void)unlink(path);
	}
	if (text)
		forget(text, size + 1);
	close(lock);
	return ok;
}

bool
accounts_ask_new(const struct passwd *pw)
{
	char one[LONGEST + 2], two[LONGEST + 2], stored[PASSWORD_STORED], prompt[128];
	const char *problem = NULL;
	struct user_class class;
	long long lasts;
	bool ok = false;

	snprintf(prompt, sizeof(prompt), "New password of %s: ", pw->pw_name);
	for (int tries = 0; tries < 5; tries++) {
		if (!readpassphrase(prompt, one, sizeof(one), RPP_ECHO_OFF))
			break;
		problem = strlen(one) > LONGEST ? "it's too long. 127 letters "
		    "are the most" : *one ? NULL : "there has to be one";
		if (!problem) {
			if (!readpassphrase("Once more: ", two, sizeof(two),
			    RPP_ECHO_OFF))
				break;
			if (strcmp(one, two))
				problem = "these two aren't the same";
		}
		if (!problem) {
			ok = true;
			break;
		}
		warnx("%s", problem);
		explicit_bzero(one, sizeof(one));
		explicit_bzero(two, sizeof(two));
	}
	if (ok) {
		password_make(one, stored);
		prepare();
		class_open(&class, pw);
		lasts = class_time(&class, "passwordtime", 0);
		free(class.record);
		ok = store(pw->pw_name, stored, lasts > 0 ? time(NULL) +
		    lasts : 0);
	}
	explicit_bzero(one, sizeof(one));
	explicit_bzero(two, sizeof(two));
	explicit_bzero(stored, sizeof(stored));
	if (ok)
		syslog(LOG_AUTH | LOG_NOTICE, "new password for %s",
		    pw->pw_name);
	else
		warnx("the password is still the old one");
	return ok;
}
