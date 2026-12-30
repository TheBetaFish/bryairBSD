/* nice.c - Run a program at a different niceness level.
 *
 * Copyright 2010 Rob Landley <rob@landley.net>
 *
 * See http://opengroup.org/onlinepubs/9699919799/utilities/nice.html

USE_NICE(NEWTOY(nice, "?^<1n#", TOYFLAG_BIN))

config NICE
  bool "nice"
  default y
  help
    usage: nice [-n PRIORITY] COMMAND...

    Run a command line at an increased or decreased scheduling priority.

    Higher numbers make a program yield more CPU time, from -20 (highest
    priority) to 19 (lowest).  By default processes inherit their parent's
    niceness (usually 0).  By default this command adds 10 to the parent's
    priority.  Only root can set a negative niceness level.

    -n	Add given adjustment to priority (default 10)
*/

#define FOR_nice
#include "toys.h"

GLOBALS(
  long n;
)

void nice_main(void)
{
  char *s = *toys.optargs, *end;

  if (!toys.optflags) TT.n = 10;

  // Handle old "-5" and "--5" style arguments. Scripts still use them.
  if (*s == '-') {
    if (!FLAG(n)) TT.n = strtol(s+1, &end, 10);
    if (FLAG(n) || end == s+1 || *end) help_exit("Unknown option '%s'", s+1);
    if (!*++toys.optargs) help_exit("Needs 1 argument");
  }

  errno = 0;
  if (nice(TT.n)==-1 && errno) {
    toys.exitval = 125;
    perror_exit("Can't set priority");
  }
  xexec(toys.optargs);
}
