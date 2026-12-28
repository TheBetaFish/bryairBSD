/* SPDX-License-Identifier: 0BSD */
/* killall: send a signal to processes chosen by name. */
#include <ctype.h>
#include <err.h>
#include <errno.h>
#include <regex.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "proc.h"

static struct {
	int debug, effective, ask, regex, verbose, dry, quiet, zombies;
	int signal, jail, by_user, by_tty;
	uid_t user;
	dev_t tty;
	const char *command;
} opt = { .signal = SIGTERM, .jail = -1 };

static _Noreturn void
usage(int status)
{
	fprintf(status ? stderr : stdout,
	    "usage: killall [-delmqsvzI] [-help] [-SIGNAL] [-c name] [-j jail]\n"
	    "               [-t tty] [-u user] [name ...]\n"
	    "At least one of -c, -j, -t, -u or a name is required.\n");
	exit(status);
}

/* The number of a signal given as TERM, SIGTERM or 15, or -1. */
static int
signal_number(const char *s)
{
	const char *problem;
	int n;

	if (isdigit((unsigned char)*s)) {
		n = (int)strtonum(s, 0, sys_nsig - 1, &problem);
		return problem ? -1 : n;
	}
	if (!strncasecmp(s, "SIG", 3))
		s += 3;
	for (n = 1; n < sys_nsig; n++)
		if (sys_signame[n] && !strcasecmp(sys_signame[n], s))
			return n;
	return -1;
}

static void
list_signals(void)
{
	int column = 0;

	for (int n = 1; n < sys_nsig; n++) {
		int width = (int)strlen(sys_signame[n]) + 1;

		if (column && column + width > 72) {
			putchar('\n');
			column = 0;
		}
		column += printf("%s%s", column ? " " : "", sys_signame[n]);
	}
	putchar('\n');
}

/* Options are read by hand, because of -KILL and -help. Returns the rest. */
static char **
parse_options(char **arg)
{
	int n;

	for (; *arg && **arg == '-' && (*arg)[1]; arg++) {
		char *s = *arg + 1;

		if (!strcmp(s, "-"))
			return arg + 1;
		if (!strcmp(s, "help") || !strcmp(s, "-help"))
			usage(0);
		if ((n = signal_number(s)) >= 0) {
			opt.signal = n;
			continue;
		}
		if (isdigit((unsigned char)*s) || !strncmp(s, "SIG", 3))
			errx(1, "%s: no such signal; -l lists them", s);
		for (; *s; s++) {
			char letter = *s, *value = NULL;

			if (strchr("cjtu", letter)) {
				value = s[1] ? s + 1 : *++arg;
				if (!value) {
					warnx("-%c needs a value", letter);
					usage(1);
				}
			}
			switch (letter) {
			case 'c': opt.command = value; break;
			case 'd': opt.debug = opt.dry = 1; break;
			case 'e': opt.effective = 1; break;
			case 'I': opt.ask = 1; break;
			case 'j': opt.jail = parse_jail(value); break;
			case 'l': list_signals(); exit(0);
			case 'm': opt.regex = 1; break;
			case 'q': opt.quiet = 1; break;
			case 's': opt.verbose = opt.dry = 1; break;
			case 't': opt.by_tty = 1; opt.tty = parse_tty(value); break;
			case 'u': opt.by_user = 1; opt.user = parse_user(value); break;
			case 'v': opt.verbose = 1; break;
			case 'z': opt.zombies = 1; break;
			default:
				warnx("unknown option or signal: -%s", *arg + 1);
				usage(1);
			}
			if (value)
				break;
		}
	}
	return arg;
}

/* Everything but the name. */
static int
eligible(const struct kinfo_proc *p, uid_t me)
{
	uid_t owner = opt.effective ? p->ki_uid : p->ki_ruid;

	if (p->ki_pid == getpid() || (p->ki_flag & (P_KPROC | P_SYSTEM)))
		return 0;
	if (p->ki_stat == SZOMB && !opt.zombies)
		return 0;
	if (opt.by_user ? owner != opt.user : (me != 0 && p->ki_ruid != me))
		return 0;
	if (opt.by_tty && p->ki_tdev != opt.tty)
		return 0;
	if (opt.jail >= 0 && p->ki_jid != opt.jail)
		return 0;
	return !opt.command || proc_named(p, opt.command);
}

/* Returns whether the signal went out, or would have. */
static int
send_signal(const struct kinfo_proc *p, int *failed)
{
	char signame[16];

	if (opt.signal)
		snprintf(signame, sizeof(signame), "%s", sys_signame[opt.signal]);
	else
		strlcpy(signame, "0", sizeof(signame));
	for (char *s = signame; *s; s++)
		*s = (char)toupper((unsigned char)*s);

	if (opt.ask) {
		int c, first;

		printf("Send %s to %s (pid %d)? (y/N) ", signame, p->ki_comm,
		    p->ki_pid);
		fflush(stdout);
		first = c = getchar();
		while (c != '\n' && c != EOF)
			c = getchar();
		if (first != 'y' && first != 'Y')
			return 0;
	}
	if (opt.debug)
		printf("would send %s to %s (pid %d, user ID %u)\n", signame,
		    p->ki_comm, p->ki_pid, p->ki_ruid);
	else if (opt.verbose)
		printf("kill -%s %d\n", signame, p->ki_pid);
	if (opt.dry)
		return 1;
	fflush(stdout);
	if (!kill(p->ki_pid, opt.signal))
		return 1;
	/* One that ended by itself in the meantime isn't a failure. */
	if (errno != ESRCH) {
		warn("%s (pid %d)", p->ki_comm, p->ki_pid);
		*failed = 1;
	}
	return 0;
}

int
main(int argc __unused, char **argv)
{
	uid_t me = getuid();
	int failed = 0, any = 0;
	size_t n, mine = 0;
	struct kinfo_proc *list;
	char *no_name[] = { NULL, NULL };
	char **names = parse_options(argv + 1);

	if (!*names) {
		if (!opt.command && opt.jail < 0 && !opt.by_tty && !opt.by_user)
			usage(1);
		names = no_name;
	}

	list = proc_list(0, &n);
	for (size_t i = 0; i < n; i++)
		mine += eligible(&list[i], me);
	if (opt.debug)
		printf("%zu processes to choose from, for user ID %u\n", mine,
		    opt.by_user ? opt.user : me);

	do {
		int matched = 0;
		regex_t re;

		if (*names && opt.regex) {
			int e = regcomp(&re, *names, REG_EXTENDED | REG_NOSUB);

			if (e) {
				char why[128];

				regerror(e, &re, why, sizeof(why));
				errx(1, "%s: %s", *names, why);
			}
		}
		for (size_t i = 0; i < n; i++) {
			struct kinfo_proc *p = &list[i];

			if (p->ki_pid < 0 || !eligible(p, me))
				continue;
			if (*names && !(opt.regex ?
			    !regexec(&re, p->ki_comm, 0, NULL, 0) :
			    proc_named(p, *names)))
				continue;
			matched = 1;
			any |= send_signal(p, &failed);
			p->ki_pid = -1;		/* Only once. */
		}
		if (*names && opt.regex)
			regfree(&re);
		if (!matched) {
			failed = 1;
			if (!opt.quiet)
				warnx("no matching processes%s%s",
				    *names ? " for " : "", *names ? *names : "");
		}
	} while (*names && *++names);

	return failed || !any;
}
