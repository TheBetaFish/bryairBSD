/* SPDX-License-Identifier: 0BSD */
/* The accounts in /etc/master.passwd, and what's made of them: /etc/passwd, and the two
 * databases where the C library looks for users */
#ifndef PEOPLE_H
#define PEOPLE_H

#include <sys/param.h>

#include <pwd.h>
#include <stdbool.h>
#include <stdint.h>

enum { NAME_MOST = MAXLOGNAME - 1 };

/* A line of master.passwd, see passwd(5) */
struct person {
	const char *name, *password, *class, *gecos, *dir, *shell;
	uint32_t uid, gid, change, expire;
	unsigned has;		/* _PWF_NAME and so on: what isn't empty */
	bool nis;		/* "+name" and "-name" stand for others */
};

/* Is there nothing in this line but a comment? */
bool line_empty(const char *line);
/* Takes a line apart, which it writes zeros into for that. It returns what's wrong with
 * the line, or NULL. */
const char *person_read(char *line, struct person *p);
/* What's wrong with this name for a user or a group, or NULL */
const char *name_problem(const char *name);
/* Digits only */
bool number_read(const char *text, uint32_t *n);

/* The file, locked for this process: vipw(8) and chpass(1) use the same lock. They put a
 * new file in its place, and the lock that counts is on the one that's there now.
 * It waits for so many seconds, and returns -1 if that wasn't enough. */
int people_lock(const char *path, int seconds);
/* All of it, with a zero at the end. To be freed with people_forget(). */
char *people_read(int fd, size_t *size);
void people_forget(char *text, size_t size);

/* Puts a new file in the place of this one. Whoever reads it has the old one or the new
 * one, and never a part. */
bool people_replace(const char *path, const char *text, size_t size,
    mode_t mode);

struct people_install {
	const char *dir;	/* /etc */
	const char *from;	/* the text is from this file, which gets moved there.
				 * NULL: make one */
	const char *called;	/* in messages */
	unsigned cache;		/* megabytes, or 0 */
	bool passwd;		/* make /etc/passwd as well */
};
/* master.passwd is checked, and then installed with all that's made of it. Without
 * "how", it's only checked. */
bool people_install(const struct people_install *how, const char *text,
    size_t size);
bool people_check(const char *called, const char *text, size_t size);

#endif
