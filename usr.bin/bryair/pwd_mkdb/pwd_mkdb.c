/* SPDX-License-Identifier: 0BSD */
/* pwd_mkdb: check a new master.passwd, and install it with the databases made of it */
#include <sys/file.h>

#include <err.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "people.h"

static _Noreturn void
usage(void)
{
	fprintf(stderr, "usage: pwd_mkdb [-CiNp] [-d directory] [-s cachesize] "
	    "[-u username] file\n");
	exit(1);
}

/* With "#" in front, or another shell than usual, root may not be able to log in. */
static void
look_at_root(const char *text)
{
	const char *line = !strncmp(text, "root:", 5) ? text :
	    strstr(text, "\nroot:"), *shell, *known;
	size_t n;

	if (!line)
		return;
	line += *line == '\n';
	n = strcspn(line, "\n");
	for (shell = line + n; shell[-1] != ':'; shell--)
		;
	n = (size_t)(line + n - shell);
	if (!n)
		return;
	while ((known = getusershell()))
		if (strlen(known) == n && !strncmp(known, shell, n))
			break;
	if (!known)
		warnx("the shell of root, %.*s, isn't in /etc/shells", (int)n,
		    shell);
	endusershell();
}

int
main(int argc, char **argv)
{
	struct people_install how = { .dir = "/etc" };
	bool check = false, alone = false, any_lock = false;
	const char *problem;
	size_t size;
	char *text;
	int ch, fd;

	while ((ch = getopt(argc, argv, "CNd:ips:u:")) != -1)
		switch (ch) {
		case 'C':
			check = true;
			break;
		case 'N':
			alone = true;
			break;
		case 'd':
			how.dir = optarg;
			break;
		case 'i':
			any_lock = true;
			break;
		case 'p':
			how.passwd = true;
			break;
		case 's':
			how.cache = (unsigned)strtonum(optarg, 1, 1024,
			    &problem);
			if (problem)
				errx(1, "-s %s: %s", optarg, problem);
			break;
		case 'u':
			/* All of them are made, which is as quick and leaves
			 * nothing of an old ID behind. */
			break;
		default:
			usage();
		}
	argc -= optind;
	argv += optind;
	if (argc != 1)
		usage();
	if (any_lock && !strcmp(how.dir, "/etc"))
		errx(1, "-i is only for another folder, with -d");

	how.from = how.called = *argv;
	if ((fd = open(how.from, O_RDONLY | O_CLOEXEC)) < 0)
		err(1, "%s", how.from);
	if (!check && flock(fd, LOCK_EX | (alone ? LOCK_NB : 0)) && !any_lock)
		err(1, "%s: lock", how.from);
	if (!(text = people_read(fd, &size)))
		err(1, "%s", how.from);
	if (!people_check(how.called, text, size))
		return 1;
	look_at_root(text);
	if (!check && !people_install(&how, text, size))
		return 1;
	people_forget(text, size);
	return 0;
}
