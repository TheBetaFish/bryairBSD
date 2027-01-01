/* SPDX-License-Identifier: 0BSD */
/* passwd: give an account a new password. Without being root, only to oneself. */
#include <sys/param.h>

#include <err.h>
#include <fcntl.h>
#include <paths.h>
#include <pwd.h>
#include <readpassphrase.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#include "accounts.h"
#include "password.h"

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: passwd [user]\n");
	exit(1);
}

static void
check_old(const char *name, const char *stored)
{
	char prompt[128], given[PASSWORD_MOST + 2];
	bool right;

	if (!*stored)
		return;
	if (!password_known(stored))
		errx(1, "%s has no password that could be checked. root can set "
		    "one, with \"passwd %s\"", name, name);
	snprintf(prompt, sizeof(prompt), "Old password of %s: ", name);
	for (int tries = 0; tries < 3; tries++) {
		if (!readpassphrase(prompt, given, sizeof(given),
		    RPP_ECHO_OFF))
			exit(1);
		right = password_fits(given, stored);
		explicit_bzero(given, sizeof(given));
		if (right)
			return;
		syslog(LOG_AUTH | LOG_WARNING, "%s: wrong password", name);
		sleep(1);
		warnx("that password isn't right");
	}
	exit(1);
}

int
main(int argc, char **argv)
{
	uid_t uid = getuid();
	struct passwd *pw, mine;
	const char *login;
	char room[4096];
	int ch;

	/* Nothing may land in a file that takes the place of the first three. */
	while ((ch = open(_PATH_DEVNULL, O_RDWR)) >= 0 && ch <= 2)
		;
	closefrom(3);
	setprogname("passwd");
	/* -l is from when there were other places for passwords than this computer. */
	while ((ch = getopt(argc, argv, "l")) != -1)
		if (ch != 'l')
			usage();
	argc -= optind;
	argv += optind;
	if (argc > 1)
		usage();
	if (geteuid())
		errx(1, "it can't work here: it isn't installed for root, or "
		    "this is an app's box");
	openlog("passwd", LOG_PID, LOG_AUTH);

	if (argc) {
		if (!(pw = getpwnam(*argv)))
			errx(1, "%s: no such user", *argv);
	} else if (!(login = getlogin()) || !(pw = getpwnam(login)) ||
	    pw->pw_uid != uid)
		/* Several names can have one ID, and then it's the one of the login. */
		if (!(pw = getpwuid(uid)))
			errx(1, "there's no account with the ID %u", uid);
	/* A copy, which later calls leave alone */
	if (getpwnam_r(pw->pw_name, &mine, room, sizeof(room), &pw) || !pw)
		errx(1, "this account can't be read");
	if (uid && pw->pw_uid != uid) {
		syslog(LOG_AUTH | LOG_WARNING, "%u wanted to change the "
		    "password of %s", uid, pw->pw_name);
		errx(1, "only root can change the password of someone else");
	}
	if (!strncmp(pw->pw_passwd, "*LOCKED*", 8))
		errx(1, "%s is locked. \"pw unlock %s\" opens it", pw->pw_name,
		    pw->pw_name);
	if (uid)
		check_old(pw->pw_name, pw->pw_passwd);
	explicit_bzero(pw->pw_passwd, strlen(pw->pw_passwd));
	if (!accounts_ask_new(pw))
		return 1;
	printf("%s has a new password.\n", pw->pw_name);
	return 0;
}
