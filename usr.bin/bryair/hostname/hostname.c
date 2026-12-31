/* SPDX-License-Identifier: 0BSD */
/* hostname: show or set what this computer is called. */
#include <sys/param.h>

#include <err.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

int
main(int argc, char **argv)
{
	char name[MAXHOSTNAMELEN], *dot, what = 'f';
	int ch, bad = 0;

	while ((ch = getopt(argc, argv, "dfs")) != -1) {
		/* It's either the first part or the rest. */
		bad |= ch == '?' || (what != 'f' && ch != 'f' && ch != what);
		if (ch != 'f')
			what = (char)ch;
	}
	argc -= optind;
	argv += optind;
	if (bad || argc > 1) {
		fprintf(stderr, "usage: hostname [-f] [-s | -d] "
		    "[name-of-host]\n");
		return 1;
	}
	if (argc == 1) {
		if (sethostname(*argv, (int)strlen(*argv)))
			err(1, "sethostname");
		return 0;
	}
	if (gethostname(name, sizeof(name)))
		err(1, "gethostname");
	name[sizeof(name) - 1] = '\0';
	dot = strchr(name, '.');
	if (what == 'd')
		puts(dot ? dot + 1 : name);
	else {
		if (what == 's' && dot)
			*dot = '\0';
		puts(name);
	}
	if (fflush(stdout))
		err(1, "stdout");
	return 0;
}
