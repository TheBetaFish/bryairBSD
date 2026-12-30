/* echo.c - print the arguments
 *
 * Copyright 2007 Rob Landley <rob@landley.net>
 *
 * See http://opengroup.org/onlinepubs/9699919799/utilities/echo.html
 *
 * Posix leaves -n and backslashes to the system. This does what BSD's always
 * did: only -n as the first argument and \c at the very end are special, all
 * else is printed as it is, even --help. Use printf for escape sequences.

USE_ECHO(NEWTOY(echo, 0, TOYFLAG_BIN|TOYFLAG_NOHELP|TOYFLAG_MAYFORK|TOYFLAG_LINEBUF))

config ECHO
  bool "echo"
  default y
  help
    usage: echo [-n] [ARG...]

    Write each argument to stdout, one space between each, followed by a newline.

    -n	No trailing newline (only as the first argument)

    A last argument that ends in \c does the same as -n. All other options and
    backslashes are printed as they are, see printf.
*/

#include "toys.h"

void echo_main(void)
{
  char **arg = toys.optargs;
  int len, newline = 1;

  if (*arg && !strcmp(*arg, "-n")) newline = 0, arg++;
  for (; *arg; arg++) {
    len = strlen(*arg);
    if (!arg[1] && len>1 && !strcmp(*arg+len-2, "\\c")) newline = 0, len -= 2;
    xprintf("%.*s%s", len, *arg, arg[1] ? " " : "");
  }
  if (newline) xputc('\n');
}
