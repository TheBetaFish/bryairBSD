/* uniq.c - report or filter out repeated lines in a file
 *
 * Copyright 2012 Georgi Chorbadzhiyski <georgi@unixsol.org>
 *
 * See http://opengroup.org/onlinepubs/9699919799/utilities/uniq.html

USE_UNIQ(NEWTOY(uniq, ">2f(skip-fields)#<0s(skip-chars)#<0w#<0D(all-repeated):;z(zero-terminated)i(ignore-case)c(count)d(repeated)u(unique)[!Dc][!Du]", TOYFLAG_USR|TOYFLAG_BIN))

config UNIQ
  bool "uniq"
  default y
  help
    usage: uniq [-cduiz] [-D[HOW]] [-w MAXCHARS] [-f FIELDS] [-s CHAR] [INFILE [OUTFILE]]

    Report or filter out repeated lines in a file

    -c	Show counts before each line
    -d	Show only lines that are repeated
    -D	Show all copies of repeated lines. HOW to separate groups of them:
    	none (default), prepend (empty line before), separate (after each)
    -u	Show only lines that are unique
    -i	Ignore case when comparing lines
    -z	Lines end with \0 not \n
    -w	Compare maximum X chars per line
    -f	Ignore first X fields
    -s	Ignore first X chars
*/

#define FOR_uniq
#include "toys.h"

GLOBALS(
  char *D;
  long w, s, f;

  FILE *out;
)

struct line {
  char *str, *key;
  size_t size;
  long len, klen;
  int ended;
};

// Read a line, and find the part of it to compare. Returns 0 at the end.
static int get_line(struct line *ll, FILE *in, int eol)
{
  long fields = TT.f, chars = TT.s;
  char *s, *end;
  unsigned wc;

  if (0>=(ll->len = getdelim(&ll->str, &ll->size, eol, in))) return 0;
  s = ll->str;
  end = s+ll->len;
  if ((ll->ended = end[-1]==eol)) *--end = 0;

  while (fields-- && s<end) {
    while (s<end && isspace(*s)) s++;
    while (s<end && !isspace(*s)) s++;
  }
  while (chars-- && s<end) s += maxof(utf8towc(&wc, s, end-s), 1);
  if (FLAG(i)) {
    free(ll->key);
    ll->key = s = strlower(s);
    end = s+strlen(s);
  }
  ll->klen = end-s;
  if (FLAG(w)) ll->klen = minof(ll->klen, TT.w);
  if (!FLAG(i)) ll->key = s;

  return 1;
}

static void put_line(struct line *ll, int eol)
{
  if (ll->ended) ll->str[ll->len-1] = eol;
  if (ll->len != fwrite(ll->str, 1, ll->len, TT.out)) perror_exit("write");
}

void uniq_main(void)
{
  FILE *in = stdin;
  struct line lines[2], *old = lines, *new = lines+1, *temp;
  int eol = FLAG(z) ? 0 : '\n', more;
  unsigned long count = 1;

  if (TT.D && strcmp(TT.D, "none") && strcmp(TT.D, "prepend")
    && strcmp(TT.D, "separate")) error_exit("bad -D%s", TT.D);
  if (toys.optc && strcmp(*toys.optargs, "-")) in = xfopen(*toys.optargs, "r");
  TT.out = stdout;
  if (toys.optc>1 && strcmp(toys.optargs[1], "-"))
    TT.out = xfopen(toys.optargs[1], "w");

  memset(lines, 0, sizeof(lines));
  if (!get_line(old, in, eol)) return;
  do {
    more = get_line(new, in, eol);
    if (more && new->klen==old->klen && !memcmp(new->key, old->key, old->klen)) {
      if (FLAG(D)) {
        if (count==1) {
          if (TT.D && *TT.D=='p') fputc(eol, TT.out);
          put_line(old, eol);
        }
        put_line(new, eol);
      }
      count++;

      continue;
    }

    // The line is another one, or there are no more
    if (FLAG(D)) {
      if (count>1 && TT.D && *TT.D=='s') fputc(eol, TT.out);
    } else if (count>1 ? !FLAG(u) || FLAG(d) : !FLAG(d)) {
      if (FLAG(c)) fprintf(TT.out, "%4lu ", count);
      put_line(old, eol);
    }
    count = 1;
    temp = old;
    old = new;
    new = temp;
  } while (more);

  if (ferror(in)) perror_exit("read");
  if (TT.out != stdout && fclose(TT.out)) perror_exit("%s", toys.optargs[1]);
}
