/* SPDX-License-Identifier: 0BSD */
/* For tar.py: what usr.bin/bryair/tar/marks.c does on FreeBSD, for a test on Linux. */
#include <fcntl.h>
#include <stdlib.h>
#include <sys/xattr.h>

#include "archive.h"

void
marks_read(int fd, const struct stat *st, struct entry *e, const struct walk *w)
{
	char names[4096], value[4096];
	ssize_t n = w->notes ? flistxattr(fd, names, sizeof(names)) : 0, k;

	(void)st;
	for (char *p = names; n > 0 && p < names + n; p += strlen(p) + 1)
		if ((k = fgetxattr(fd, p, value, sizeof(value))) >= 0)
			entry_note(e, p, value, (size_t)k);
}

const char *
marks_write(int fd, const struct entry *e, const struct extract *x)
{
	for (struct note *n = x->notes ? e->notes : NULL; n; n = n->next)
		if (fsetxattr(fd, n->name, n->p, n->n, 0))
			return "the attributes can't be set";
	return NULL;
}

const char *
flags_write(int fd, int folder, const char *name, const char *flags)
{
	(void)fd, (void)folder, (void)name, (void)flags;
	return NULL;
}

void
flags_clear(int folder, const char *name)
{
	(void)folder, (void)name;
}

bool
flags_nodump(const struct stat *st)
{
	(void)st;
	return false;
}

struct stamp
birth_time(const struct stat *st)
{
	(void)st;
	return (struct stamp){ 0, 0, 0 };
}
