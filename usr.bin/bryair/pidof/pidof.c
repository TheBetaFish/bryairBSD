/* SPDX-License-Identifier: 0BSD */
/* pidof: print the process IDs of the programs with the given names. */
#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "proc.h"

static int
newest_first(const void *a, const void *b)
{
	const struct kinfo_proc *x = a, *y = b;

	if (timercmp(&x->ki_start, &y->ki_start, !=))
		return timercmp(&x->ki_start, &y->ki_start, <) ? 1 : -1;
	return (x->ki_pid < y->ki_pid) - (x->ki_pid > y->ki_pid);
}

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: pidof [-qsx] [-d separator] [-j jail] "
	    "[-o pid[,pid ...]] name ...\n");
	exit(2);
}

int
main(int argc, char **argv)
{
	const char *separator = " ";
	int ch, jail = -1, quiet = 0, single = 0, found = 0;
	size_t n, omitted = 1;
	pid_t *omit = xrealloc(NULL, 1, sizeof(*omit));
	struct kinfo_proc *list;

	omit[0] = getpid();
	while ((ch = getopt(argc, argv, "d:j:o:qsx")) != -1) {
		switch (ch) {
		case 'd':
			separator = optarg;
			break;
		case 'j':
			jail = parse_jail(optarg);
			break;
		case 'o':
			for (char *s; (s = strsep(&optarg, ", "));) {
				if (!*s)
					continue;
				omit = xrealloc(omit, omitted + 1, sizeof(*omit));
				omit[omitted++] = strcmp(s, "%PPID") ?
				    parse_pid(s) : getppid();
			}
			break;
		case 'q':
			quiet = 1;
			break;
		case 's':
			single = 1;
			break;
		case 'x':	/* Scripts are always found by their own name. */
			break;
		default:
			usage();
		}
	}
	argv += optind;
	if (!*argv)
		usage();

	list = proc_list(0, &n);
	qsort(list, n, sizeof(*list), newest_first);
	for (; *argv; argv++) {
		for (size_t i = 0; i < n; i++) {
			struct kinfo_proc *p = &list[i];
			size_t o = 0;

			/* A process can match two names, but is printed once. */
			if (p->ki_stat == SZOMB || p->ki_pid < 0 ||
			    (jail >= 0 && p->ki_jid != jail))
				continue;
			while (o < omitted && omit[o] != p->ki_pid)
				o++;
			if (o < omitted || !proc_named(p, *argv))
				continue;
			if (!quiet)
				printf("%s%d", found ? separator : "", p->ki_pid);
			p->ki_pid = -1;
			found = 1;
			if (single)
				break;
		}
	}
	if (found && !quiet)
		putchar('\n');
	if (fflush(stdout))
		err(2, "stdout");
	return !found;
}
