/* expand.c - expands tabs to space, and back
 *
 * Copyright 2012 Jonathan Clairembault <jonathan at clairembault dot fr>
 *
 * See http://pubs.opengroup.org/onlinepubs/9699919799/utilities/expand.html

USE_EXPAND(NEWTOY(expand, "?t*", TOYFLAG_USR|TOYFLAG_BIN))
USE_UNEXPAND(NEWTOY(unexpand, "at*", TOYFLAG_USR|TOYFLAG_BIN))

config EXPAND
  bool "expand"
  default y
  help
    usage: expand [-t TABLIST] [FILE...]

    Expand tabs to spaces according to tabstops.

    -t	TABLIST

    Specify tab stops, either a single number instead of the default 8,
    or a comma separated list of increasing numbers representing tabstop
    positions (absolute, not increments) with each additional tab beyond
    that becoming one space. The old way to write -t 4,8 is -4,8.

config UNEXPAND
  bool "unexpand"
  default y
  help
    usage: unexpand [-a] [-t TABLIST] [FILE...]

    Turn spaces at the start of lines into tabs.

    -a	All spaces, not just at the start of lines (two or more in a row)
    -t	TABLIST (see expand), also does -a
*/

#define FOR_expand
#include "toys.h"

GLOBALS(
  struct arg_list *t;

  unsigned tabcount, *tab;
)

// Where does a tab at this position go to? 0 if there are no more tab stops.
static long next_stop(long pos)
{
  long i, width = TT.tabcount ? *TT.tab : 8;

  if (TT.tabcount<2) return pos+width-pos%width;
  for (i = 0; i<TT.tabcount; i++) if (TT.tab[i]>pos) return TT.tab[i];

  return 0;
}

// Write one character, return how many bytes it has.
static int put_char(char *s, char *end, long *pos)
{
  unsigned wc;
  int len = utf8towc(&wc, s, end-s);

  if (len<1) {
    // A byte that isn't part of a character counts as one, a NUL doesn't
    if (len) ++*pos;
    len = 1;
  } else if (*s=='\b') *pos -= !!*pos;
  else *pos += maxof(wcwidth(wc), 0);
  fwrite(s, len, 1, stdout);

  return len;
}

static void expand_line(char **pline, long len)
{
  char *line, *end;
  long pos = 0, stop;

  if (!pline) return;
  for (line = *pline, end = line+len; line<end;) {
    if (*line=='\t') {
      if (!(stop = next_stop(pos))) stop = pos+1;
      printf("%*s", (int)(stop-pos), "");
      pos = stop;
      line++;
    } else line += put_char(line, end, &pos);
  }
  if (ferror(stdout)) perror_exit("write");
}

// Parse -t options to fill out unsigned array in tablist (if not NULL)
// return number of entries in tablist
static int parse_tablist(unsigned *tablist)
{
  struct arg_list *tabs;
  int tabcount = 0;

  for (tabs = TT.t; tabs; tabs = tabs->next) {
    char *s = tabs->arg;

    while (*s) {
      int count;
      unsigned x, *t = tablist ? tablist+tabcount : &x;

      if (tabcount >= sizeof(toybuf)/sizeof(unsigned)) break;
      if (sscanf(s, "%u%n", t, &count) != 1) break;
      if (tabcount++ && tablist && *(t-1) >= *t) break;
      s += count;
      if (*s==' ' || *s==',') s++;
      else break;
    }
    if (*s || s==tabs->arg || (tablist && !*tablist)) error_exit("bad tablist");
  }

  return tabcount;
}

static void get_tabs(void)
{
  TT.tabcount = parse_tablist(NULL);

  // Determine size of tablist, allocate memory, fill out tablist
  if (TT.tabcount) {
    TT.tab = xmalloc(sizeof(unsigned)*TT.tabcount);
    parse_tablist(TT.tab);
  }
}

void expand_main(void)
{
  struct arg_list *old = 0;
  char *s;

  // Handle old "-4" and "-4,8" style arguments
  while ((s = *toys.optargs) && *s=='-' && s[1]) {
    toys.optargs++;
    if (!isdigit(*++s)) help_exit("Unknown option '%s'", s);
    old = xzalloc(sizeof(*old));
    old->arg = s;
    old->next = TT.t;
    TT.t = old;
  }
  get_tabs();

  loopfiles_lines(toys.optargs, expand_line);
  if (CFG_TOYBOX_FREE) free(TT.tab);
}

#define CLEANUP_expand
#define FOR_unexpand
#include "generated/flags.h"

static void unexpand_line(char **pline, long len)
{
  char *line, *end;
  long pos = 0, stop, spaces;

  if (!pline) return;
  line = *pline;
  end = line+len;

  while (line<end) {
    // Spaces wait until it's known if they reach the next tab stop.
    for (spaces = 0; line<end && (*line==' ' || *line=='\t'); line++) {
      stop = next_stop(pos);
      if (*line=='\t') {
        // Without a tab stop it can't take the place of spaces before it
        if (!stop) printf("%*s", (int)spaces, "");
        pos = stop ? : pos+1;
        spaces = 0;
        xputc('\t');
      } else {
        spaces++;
        if (++pos==stop && (spaces>1 || (line+1<end && isblank(line[1])))) {
          spaces = 0;
          xputc('\t');
        }
      }
    }
    printf("%*s", (int)spaces, "");

    // Other characters up to the next space, or all if only the start counts
    while (line<end && ((*line!=' ' && *line!='\t') || !(FLAG(a)||FLAG(t))))
      line += put_char(line, end, &pos);
  }
  if (ferror(stdout)) perror_exit("write");
}

void unexpand_main(void)
{
  get_tabs();
  loopfiles_lines(toys.optargs, unexpand_line);
}
