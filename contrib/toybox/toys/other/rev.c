/* rev.c - reverse lines of a set of given input files
 *
 * Copyright 2012 Elie De Brauwer <eliedebrauwer@gmail.com>

USE_REV(NEWTOY(rev, NULL, TOYFLAG_USR|TOYFLAG_BIN))

config REV
  bool "rev"
  default y
  help
    usage: rev [FILE...]

    Output each line reversed, when no files are given stdin is used.
*/

#include "toys.h"

static void rev_line(char **pline, long len)
{
  char *line, *out;
  long i;
  int width;
  unsigned wc;

  if (!pline) return;
  line = *pline;
  if (len && line[len-1]=='\n') len--;

  // Copy characters from the start of the line to the end of out[]. Bytes that
  // aren't part of a valid character are treated as characters of their own.
  out = xmalloc(len+1);
  out[len] = '\n';
  for (i = 0; i<len; i += width) {
    if (1>(width = utf8towc(&wc, line+i, len-i))) width = 1;
    memcpy(out+len-i-width, line+i, width);
  }
  if (len+1 != fwrite(out, 1, len+1, stdout)) perror_exit("write");
  free(out);
}

void rev_main(void)
{
  loopfiles_lines(toys.optargs, rev_line);
}
