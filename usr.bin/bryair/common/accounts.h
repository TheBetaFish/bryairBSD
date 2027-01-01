/* SPDX-License-Identifier: 0BSD */
/* Giving an account a new password */
#ifndef ACCOUNTS_H
#define ACCOUNTS_H

#include <pwd.h>
#include <stdbool.h>

/* Asks for one, twice, and stores it. Once it has one, the process becomes root's alone,
 * with an empty environment and deaf to signals, and should end soon after. */
bool accounts_ask_new(const struct passwd *pw);

#endif
