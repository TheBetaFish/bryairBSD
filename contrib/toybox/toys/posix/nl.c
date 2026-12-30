/* nl.c - print line numbers
 *
 * Copyright 2013 CE Strake <strake888@gmail.com>
 *
 * See http://pubs.opengroup.org/onlinepubs/9699919799/utilities/nl.html
 *
 * Deviations from posix: add -E, support multiple FILE, -n output is long not
 * int. The lines that separate sections aren't in the output, like on BSD.

USE_NL(NEWTOY(nl, "v#=1l#=1w#<1=6i#=1h:f:d:b:n:s:pE", TOYFLAG_USR|TOYFLAG_BIN))

config NL
  bool "nl"
  default y
  help
    usage: nl [-Ep] [-bfh MODE] [-d DELIM] [-i #] [-l #] [-n STYLE]
              [-s SEPARATOR] [-v #] [-w WIDTH] [FILE...]

    Number lines of input.

    -E	Use extended regex syntax (when doing -b pREGEX)
    -b	Which lines to number: a (all) t (non-empty, default) pREGEX (pattern)
    	n (none)
    -d	The two characters that section lines are made of (default \:)
    -f	Like -b, for footers (default n)
    -h	Like -b, for headers (default n)
    -i	Add this to the number for each line (default 1)
    -l	With mode a, only number last of this many consecutive blank lines
    -n	Number STYLE: ln (left justified) rn (right justified) rz (zero pad)
    -s	Separator to use between number and line (instead of TAB)
    -p	Don't start from -v again in each section
    -v	Starting line number for each section (default 1)
    -w	Width of line numbers (default 6), longer ones lose their first digits

    A line with nothing but \: three times starts a header, twice the body, and
    once a footer.
*/

#define FOR_nl
#include "toys.h"

GLOBALS(
  char *s, *n, *b, *d, *f, *h;
  long i, w, l, v;

  // Count of consecutive blank lines for -l has to persist between files
  long lcount, num;
  char *mode[3], delim[3];
  int section;
  regex_t reg[3];
)

static void do_nl(char **pline, long len)
{
  char *line, *mode;
  int match, blank, i;

  if (!pline) return;
  line = *pline;

  // Does a new section start? Those are footer, body and header.
  for (i = 0; i<3 && 2*i<len && !memcmp(line+2*i, TT.delim, 2); i++);
  if (i && (2*i==len || (2*i==len-1 && line[2*i]=='\n'))) {
    TT.section = i-1;
    TT.lcount = 0;
    if (!FLAG(p)) TT.num = TT.v;

    return;
  }

  mode = TT.mode[TT.section];
  blank = *line=='\n';
  if (*mode=='p') {
    if (line[len-1]=='\n') line[len-1] = 0;
    match = !regexec(TT.reg+TT.section, line, 0, 0, 0);
    if (!line[len-1]) line[len-1] = '\n';
  } else if (*mode=='t') match = !blank;
  else match = *mode=='a';
  if (!blank) TT.lcount = 0;
  else if (*mode=='a' && ++TT.lcount<TT.l) match = 0;

  if (match) {
    TT.lcount = 0;
    i = sprintf(toybuf, !TT.n || !strcmp(TT.n, "rn") ? "%*ld" :
      *TT.n=='l' ? "%-*ld" : "%0*ld", (int)TT.w, TT.num);
    printf("%s%s", toybuf+i-TT.w, TT.s);
    TT.num += TT.i;
  } else printf("%*s%s", (int)TT.w, "", TT.s);
  if (len != fwrite(line, 1, len, stdout)) perror_exit("write");
}

void nl_main(void)
{
  char *c = "fbh", *s;
  int i;

  if (!TT.s) TT.s = "\t";
  if (TT.n && strcmp(TT.n, "ln") && strcmp(TT.n, "rn") && strcmp(TT.n, "rz"))
    error_exit("bad -n '%s'", TT.n);
  if (TT.w>sizeof(toybuf)-32) error_exit("bad -w");

  strcpy(TT.delim, "\\:");
  if (TT.d) {
    if (strlen(TT.d)>2) error_exit("bad -d '%s'", TT.d);
    memcpy(TT.delim, TT.d, strlen(TT.d));
  }

  TT.mode[0] = TT.f ? : "n";
  TT.mode[1] = TT.b ? : "t";
  TT.mode[2] = TT.h ? : "n";
  for (i = 0; i<3; i++) {
    s = TT.mode[i];
    if (*s=='p' && s[1]) xregcomp(TT.reg+i, s+1, REG_NOSUB|FLAG(E)*REG_EXTENDED);
    else if (!*s || s[1] || !strchr("atn", *s))
      error_exit("bad -%c '%s'", c[i], s);
  }
  TT.section = 1;
  TT.num = TT.v;

  loopfiles_lines(toys.optargs, do_nl);
}
