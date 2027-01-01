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
/* The same for becoming that user where somebody has already logged in, where it doesn't
 * matter if the terminal is one for root. There may be none at all. */
const char *access_refused_to(const struct user_class *c,
    const struct passwd *pw, const struct place *at);

#endif
