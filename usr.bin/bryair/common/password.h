/* SPDX-License-Identifier: 0BSD */
/* Is this the password? What's stored of it is how the system keeps passwords:
 * "$6$salt$..." with SHA-512, or "$5$salt$..." with SHA-256. */
#ifndef PASSWORD_H
#define PASSWORD_H

#include <stdbool.h>

enum { PASSWORD_MOST = 512 };	/* a longer one never fits */
enum { PASSWORD_STORED = 128 };

bool password_fits(const char *given, const char *stored);
/* Older kinds aren't known here, and no password fits those. */
bool password_known(const char *stored);
/* How to store a new one. It's at most PASSWORD_MOST long. */
void password_make(const char *given, char stored[PASSWORD_STORED]);

#endif
