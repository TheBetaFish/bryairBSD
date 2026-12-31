/* SPDX-License-Identifier: 0BSD */
/* kill: send a signal to processes. Most shells have this built in. */
#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static _Noreturn void
usage(void)
{
	fprintf(stderr,
	    "usage: kill [-s signal_name] pid ...\n"
	    "       kill -l [exit_status]\n"
	    "       kill -signal_name pid ...\n"
	    "       kill -signal_number pid ...\n");
	exit(2);
}

static void
list(FILE *f)
{
	int half = (sys_nsig + 1) / 2;

	for (int n = 1; n < sys_nsig; n++)
		fprintf(f, "%s%c", sys_signame[n], n == half || n == sys_nsig -
		    1 ? '\n' : ' ');
}

static int
number(const char *s, int *n)
{
	char *end;
	long v;

	errno = 0;
	v = strtol(s, &end, 10);
	*n = (int)v;
	return *s && !*end && !errno && v >= INT_MIN && v <= INT_MAX;
}

static int
by_name(const char *s)
{
	int v;

	if (!strncasecmp(s, "SIG", 3))
		s += 3;
	for (int n = 1; n < sys_nsig; n++)
		if (!strcasecmp(sys_signame[n], s))
			return n;
	if (number(s, &v) && v >= 0 && v < sys_nsig)
		return v;
	warnx("unknown signal %s; valid signals:", s);
	list(stderr);
	exit(2);
}

int
main(int argc __unused, char **argv)
{
	int send = SIGTERM, n, failed = 0;
	const char *s;

	if (!*argv || !*++argv)
		usage();
	if (!strcmp(*argv, "-l")) {
		if (argv[1] && argv[2])
			usage();
		if (!argv[1])
			list(stdout);
		else {
			/* 143 is what a shell says of one that TERM ended. */
			if (!number(argv[1], &n))
				errx(2, "illegal signal number: %s", argv[1]);
			if (n >= 128)
				n -= 128;
			if (n > 0 && n < sys_nsig)
				puts(sys_signame[n]);
			else if (n == SIGRTMIN || n == SIGRTMAX)
				puts(n == SIGRTMIN ? "RTMIN" : "RTMAX");
			else if (n > SIGRTMIN && n < SIGRTMAX)
				/* From whichever end is closer */
				if (n <= (SIGRTMIN + SIGRTMAX) / 2)
					printf("RTMIN+%d\n", n - SIGRTMIN);
				else
					printf("RTMAX-%d\n", SIGRTMAX - n);
			else
				errx(2, "unknown signal %s", argv[1]);
		}
		return fflush(stdout) ? 1 : 0;
	}
	if (!strcmp(*argv, "-s")) {
		if (!(s = *++argv)) {
			warnx("option requires an argument -- s");
			usage();
		}
		send = strcmp(s, "0") ? by_name(s) : 0;
		argv++;
	} else if (**argv == '-' && (*argv)[1] && (*argv)[1] != '-') {
		s = *argv++ + 1;
		if (isalpha((unsigned char)*s))
			send = by_name(s);
		else if (!number(s, &send))
			errx(2, "illegal signal number: %s", s);
	}
	if (*argv && !strcmp(*argv, "--"))
		argv++;
	if (!*argv)
		usage();
	for (; *argv; argv++) {
		if (!number(*argv, &n))
			errx(2, "illegal process id: %s", *argv);
		if (kill((pid_t)n, send)) {
			warn("%s", *argv);
			failed = 1;
		}
	}
	return failed;
}
