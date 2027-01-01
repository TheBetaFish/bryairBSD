/* SPDX-License-Identifier: 0BSD */
#include "jails.h"

#include <sys/uio.h>

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/* Names and values take turns. */
static void
put(struct iovec *v, u_int *n, const char *name, const void *value,
    size_t size)
{
	v[(*n)++] = (struct iovec){ __DECONST(char *, name), strlen(name) + 1 };
	v[(*n)++] = (struct iovec){ __DECONST(void *, value), size };
}

int
jail_make(const struct jail_part *parts, size_t count, int flags,
    char why[JAIL_WHY])
{
	struct iovec v[2 * (JAIL_PARTS + 1)];
	u_int n = 0;

	*why = '\0';
	if (count > JAIL_PARTS) {
		errno = E2BIG;
		return -1;
	}
	for (size_t i = 0; i < count; i++)
		put(v, &n, parts[i].name, parts[i].value, parts[i].size);
	put(v, &n, JAIL_PARAM_ERRMSG, why, JAIL_WHY);
	return jail_set(v, n, flags);
}

int
jail_find(const char *word)
{
	struct iovec v[2];
	u_int n = 0;
	long id;
	int number;

	if (*word && word[strspn(word, "0123456789")] == '\0') {
		errno = 0;
		id = strtol(word, NULL, 10);
		if (errno || id < 1 || id > INT_MAX) {
			errno = ENOENT;
			return -1;
		}
		number = (int)id;
		put(v, &n, JAIL_PARAM_JID, &number, sizeof(number));
	} else
		put(v, &n, JAIL_PARAM_NAME, word, strlen(word) + 1);
	return jail_get(v, n, 0);
}

int
jail_name(int id, char name[MAXHOSTNAMELEN])
{
	struct iovec v[4];
	u_int n = 0;

	*name = '\0';
	put(v, &n, JAIL_PARAM_JID, &id, sizeof(id));
	put(v, &n, JAIL_PARAM_NAME, name, MAXHOSTNAMELEN);
	return jail_get(v, n, 0) < 0 ? -1 : 0;
}
