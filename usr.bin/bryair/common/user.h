/* SPDX-License-Identifier: 0BSD */
/* What login.conf(5) says about a user, and becoming that user */
#ifndef USER_H
#define USER_H

#include <sys/types.h>

#include <pwd.h>
#include <stdbool.h>

struct user_class {
	char name[64];
	char *record;		/* NULL if there is none */
};

enum { NOT_LIMITED = -1 };

void class_open(struct user_class *c, const struct passwd *pw);
bool class_has(const struct user_class *c, const char *what);
/* Without an entry these return what comes last. Text is the caller's to free. */
char *class_text(const struct user_class *c, const char *what,
    const char *otherwise);
long long class_number(const struct user_class *c, const char *what,
    long long otherwise);
/* In seconds */
long long class_time(const struct user_class *c, const char *what,
    long long otherwise);

/* Groups, limits, priority and the rest, and then for good not root any more unless the
 * user is. What goes wrong is in the log. */
bool user_become(const struct user_class *c, const struct passwd *pw);
/* PATH, LANG and what else login.conf has for the environment, and then what the user's
 * own ~/.login_conf has. To be called as the user. */
void user_environment(const struct user_class *c, const struct passwd *pw);

#endif
