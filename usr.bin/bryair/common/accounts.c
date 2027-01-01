/* SPDX-License-Identifier: 0BSD */
#include "accounts.h"

#include <sys/param.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/time.h>

#include <err.h>
#include <grp.h>
#include <readpassphrase.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

#include "password.h"
#include "people.h"
#include "user.h"

#define ACCOUNTS "/etc/master.passwd"

enum { PATIENCE = 10 };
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

/* All the rest stays as it is, byte for byte. */
static char *
with_password(const char *text, size_t size, char *line, const char *stored,
    time_t change, size_t *new_size)
{
	char *password = field(line, 1), *uid = field(line, 2),
	    *old = field(line, 5), *after = field(line, 6), *new = NULL;
	FILE *f;

	if (!after) {
		warnx("%s: the line of this account is broken", ACCOUNTS);
		return NULL;
	}
	if (!(f = open_memstream(&new, new_size))) {
		warn(NULL);
		return NULL;
	}
	fwrite(text, 1, (size_t)(password - text), f);
	fprintf(f, "%s:%.*s%lld:", stored, (int)(old - uid), uid,
	    (long long)change);
	fwrite(after, 1, size - (size_t)(after - text), f);
	if (ferror(f) | fclose(f)) {
		warn(NULL);
		free(new);
		return NULL;
	}
	return new;
}

static bool
store(const char *name, const char *stored, time_t change)
{
	const struct people_install how = { .dir = "/etc", .called = ACCOUNTS,
	    .passwd = true };
	char *text, *line, *new = NULL;
	size_t size, new_size = 0;
	bool ok = false;
	int lock;

	if ((lock = people_lock(ACCOUNTS, PATIENCE)) < 0)
		return false;
	if (!(text = people_read(lock, &size)))
		warn(ACCOUNTS);
	else if (!(line = find_line(text, name)))
		warnx("%s: this account isn't in %s", name, ACCOUNTS);
	else if ((new = with_password(text, size, line, stored, change,
	    &new_size)))
		ok = people_install(&how, new, new_size);
	people_forget(text, size);
	people_forget(new, new_size);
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
