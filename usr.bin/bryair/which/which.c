/* SPDX-License-Identifier: 0BSD */
/* which: show where a command is. */
#include <sys/param.h>
#include <sys/stat.h>

#include <err.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int
runs(const char *path)
{
	struct stat st;

	/* To root everything looks like it can be run. */
	return !access(path, X_OK) && !stat(path, &st) &&
	    S_ISREG(st.st_mode) && (getuid() != 0 || (st.st_mode & 0111));
}

/* Returns whether it's there. */
static int
find(const char *name, const char *path, int all, int silent)
{
	char full[MAXPATHLEN];
	int found = 0;

	/* With a / in it, it isn't looked for. */
	if (strchr(name, '/')) {
		if (!runs(name))
			return 0;
		if (!silent)
			puts(name);
		return 1;
	}
	while (path) {
		int n = (int)strcspn(path, ":");

		/* An empty part of PATH is the folder we're in. */
		if (snprintf(full, sizeof(full), "%.*s/%s", n ? n : 1, n ? path :
		    ".", name) < (int)sizeof(full) && *name && runs(full)) {
			found = 1;
			if (!silent)
				puts(full);
			if (!all)
				break;
		}
		path = path[n] ? path + n + 1 : NULL;
	}
	return found;
}

int
main(int argc, char **argv)
{
	int ch, all = 0, silent = 0, missing = 0;
	const char *path = getenv("PATH");

	while ((ch = getopt(argc, argv, "as")) != -1)
		switch (ch) {
		case 'a': all = 1; break;
		case 's': silent = 1; break;
		default: argc = 0;
		}
	if (argc <= optind) {
		fprintf(stderr, "usage: which [-as] program ...\n");
		return 1;
	}
	for (argv += optind; *argv; argv++)
		if (strlen(*argv) >= FILENAME_MAX || !find(*argv, path, all,
		    silent))
			missing = 1;
	if (fflush(stdout))
		err(1, "stdout");
	return missing;
}
