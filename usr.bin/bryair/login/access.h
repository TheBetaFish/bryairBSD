/* SPDX-License-Identifier: 0BSD */
#ifndef ACCESS_H
#define ACCESS_H

#include <pwd.h>
#include <stdbool.h>

#include "user.h"

/* Where someone is logging in */
struct place {
	const char *tty;	/* without "/dev/" */
	const char *host;	/* of another computer, or NULL */
};

/* Why this user may not log in here and now, or NULL */
const char *access_refused(const struct user_class *c, const struct passwd *pw,
    const struct place *at);

#endif
