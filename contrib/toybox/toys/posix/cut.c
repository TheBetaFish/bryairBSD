/* cut.c - print selected ranges from a file
 *
 * Copyright 2016 Rob Landley <rob@landley.net>
 *
 * http://pubs.opengroup.org/onlinepubs/9699919799/utilities/cut.html
 *
 * Deviations from posix: added -CDFOw. We can only accept 512 selections, and
 * "-" counts as start to end.
 *
 * TODO: -s with -c

USE_CUT(NEWTOY(cut, "b*|c*|f*|F(regex-fields)*|C*|O(output-delimiter):d:wsD(allow-duplicates)n[!cbfFC][!dw]", TOYFLAG_USR|TOYFLAG_BIN))

config CUT
  bool "cut"
  default y
  help
    usage: cut [-Dsw] [-bcCfF LIST] [-dO DELIM] [FILE...]

    Print selected parts of lines from each FILE to standard output.

    Each selection LIST is separated by commas or spaces, either numbers (counting from 1)
    or dash separated ranges (inclusive, with X- meaning to end of line and -X
    from start). By default selection ranges are sorted and collated, use -D
    to prevent that.

    -b	Select bytes (with -n round start/end down to start of utf8 char)
    -c	Select UTF-8 characters
    -C	Select unicode columns
    -d	Input delimiter (default is TAB for -f, run of whitespace for -F)
    -D	Don't sort/collate selections or match -fF lines without delimiter
    -f	Select fields (words) separated by single DELIM character
    -F	Select fields separated by DELIM regex
    -O	Output separator (default one space for -F, input delim for -f)
    -s	Skip lines without delimiters
    -w	Fields are separated by any number of spaces and tabs, output uses TAB
*/
#define FOR_cut
#include "toys.h"

GLOBALS(
  char *d, *O;
  struct arg_list *select[5]; // we treat them the same, so loop through

  unsigned line;
  int pairs, dlen;
  regex_t reg;
)

// How many bytes has this character? A broken one counts as one byte.
static int char_len(char *s, char *end)
{
  unsigned wc;

  return maxof(utf8towc(&wc, s, end-s), 1);
}

// Find the next field separator in a line, return its length or 0 for none.
static int find_delim(char **s, char *end)
{
  char *ss;
  int len = TT.dlen;

  if (FLAG(w)) {
    for (ss = *s; ss<end && *ss!=' ' && *ss!='\t'; ss++);
    for (*s = ss; ss<end && (*ss==' ' || *ss=='\t'); ss++);

    return ss-*s;
  }

  // Bytes of one utf8 character can't show up in the middle of another
  for (ss = *s; end-ss>=len && (ss = memchr(ss, *TT.d, end-ss)); ss++) {
    if (end-ss<len) break;
    if (len==1 || !memcmp(ss, TT.d, len)) {
      *s = ss;

      return len;
    }
  }
  *s = end;

  return 0;
}

// Output the selected fields of a line for -f
static void cut_fields(char *line, long len)
{
  unsigned *pairs = (void *)toybuf, field = 1, first = 1;
  char *end = line+len, *s = line, *ss = s;
  int i, dlen = find_delim(&ss, end);

  if (!dlen) {
    if (FLAG(s)) return;
    if (!FLAG(D)) fwrite(line, len, 1, stdout);
    xputc('\n');

    return;
  }

  // The current field is s to ss, and dlen bytes of separator follow it.
  for (i = 0; i<TT.pairs; i++) {
    if (pairs[2*i]<field) {
      field = 1;
      ss = s = line;
      dlen = find_delim(&ss, end);
    }
    for (;;) {
      if (field>=pairs[2*i]) {
        if (!first) fputs(TT.O, stdout);
        first = 0;
        fwrite(s, ss-s, 1, stdout);
      }
      if (!dlen || field>=pairs[2*i+1]) break;
      field++;
      s = (ss += dlen);
      dlen = find_delim(&ss, end);
    }
  }
  xputc('\n');
}

// Apply selections to an input line, producing output
static void cut_line(char **pline, long len)
{
  unsigned *pairs = (void *)toybuf;
  char *line;
  int i, j;

  if (!pline) return;
  line = *pline;
  if (len && line[len-1]=='\n') line[--len] = 0;
  TT.line++;
  if (FLAG(f) && *TT.d != '\n') return cut_fields(line, len);

  // Loop through selections
  for (i=0; i<TT.pairs; i++) {
    unsigned start = pairs[2*i], end = pairs[(2*i)+1], count;
    char *s = line, *ss, *sss;

    // when the delimiter is \n output lines.
    if (*TT.d == '\n') {
      if (TT.line<start || TT.line>end) {
        if (i+1 == TT.pairs) return;
        continue;
      }
      goto write_line;
    }

    // input: start/end position, count=difference between them
    // output: s = start of string, len = bytes to output

    if (start) start--;
    if (start>=len) continue;
    if (!end || end>len) end = len;
    count = end-start;

    // Find start and end of output string for the relevant selection type
    if (FLAG(b)) {
      if (!FLAG(n)) s += start;
      else {
        // A character counts if its last byte is selected
        for (sss = ss = s; ss-line<end;) {
          ss += char_len(ss, line+len);
          if (ss-line<=start) s = sss = ss;
          else if (ss-line<=end) sss = ss;
        }
        if (!(count = sss-s)) continue;
      }
    } else if (FLAG(C)) {
      // crunch_str() currently assumes that combining characters get
      // escaped, to provide an unambiguous visual representation.
      // This assumes the input string is null terminated.
      if (start) crunch_str(&s, start, 0, 0, 0);
      if (!*s) continue;
      start = s-line;
      ss = s;
      crunch_str(&ss, count, 0, 0, 0);
      count = ss-s;

    } else if (FLAG(c)) {

      // Find start
      ss = line+len;
      while (start-- && s<ss) s += char_len(s, ss);
      if (s == ss) continue;

      // Find end
      end = count;
      sss = s;
      while (end-- && sss<ss) sss += char_len(sss, ss);
      count = sss-s;
    } else {
      regmatch_t match;

      // Loop through skipping appropriate number of fields
      for (j = 0; j<2; j++) {
        ss = s;
        if (j) start = count;
        else end = start;
        while (*ss && start) {
          if (regexec(&TT.reg, ss, 1, &match, REG_NOTBOL|REG_NOTEOL)) {
            ss = line+len;
            continue;
          }
          if (!match.rm_eo) break; // zero length match == no delimiter
          ss += (!--start && j) ? match.rm_so : match.rm_eo;
        }
        if (!j && !*(s = ss)) break;
      }

      // If we never encountered even one separator, print whole line (posix!)
      if (!j && end == start) {
        if (FLAG(D)) break;
        if (FLAG(s)) return;
write_line:
        fwrite(line, len, 1, stdout);
        break;
      } else if (!*s) continue;
      count = ss-s;
    }
    if (i && TT.O) fputs(TT.O, stdout);
    fwrite(s, count, 1, stdout);
  }
  xputc('\n');
}

static int compar(unsigned *a, unsigned *b)
{
  if (*a<*b) return -1;
  if (*a>*b) return 1;
  if (a[1]<b[1]) return -1;
  if (a[1]>b[1]) return 1;

  return 0;
}

// parse A or A-B or A- or -B
static char *get_range(void *data, char *str, int len)
{
  char *end = str, *stop = str+len;
  unsigned *pairs = (void *)toybuf, i;

  // Using toybuf[] to store ranges means we can have 512 selections max.
  if (TT.pairs == sizeof(toybuf)/(2*sizeof(int))) error_exit("select limit");
  pairs += 2*TT.pairs++;

  pairs[0] = 0;
  pairs[1] = UINT_MAX;
  for (i = 0; i<2; i++) {
    if (isdigit(*end)) {
      long long ll = estrtol(end, &end, 10);

      if (ll<1 || ll>UINT_MAX || errno) return str;
      pairs[i] = ll;
      if (end==stop) {
        if (!i) pairs[1] = pairs[0];

        return pairs[0]>pairs[1] ? str : 0;
      }
    }
    if (i || *end++ != '-') break;
    if (end==stop) return 0;
  }

  return str;
}

void cut_main(void)
{
  int i;
  char buf[8], *s;
  unsigned wc;
  struct arg_list *al;

  // Parse command line arguments
  if ((toys.optflags&(FLAG_s|FLAG_f|FLAG_F))==FLAG_s)
    error_exit("-s needs -Ff");
  if ((toys.optflags&(FLAG_d|FLAG_f|FLAG_F))==FLAG_d)
    error_exit("-d needs -Ff");
  if (FLAG(w) && !FLAG(f)) error_exit("-w needs -f");
  if (!TT.d) TT.d = FLAG(F) ? "[[:space:]][[:space:]]*" : "\t";
  if (FLAG(F)) xregcomp(&TT.reg, TT.d, REG_EXTENDED);
  if (!TT.O) {
    if (FLAG(F)) TT.O = " ";
    else if (FLAG(f)) TT.O = TT.d;
  }
  if (FLAG(f)) {
    TT.dlen = strlen(TT.d);
    if (!TT.dlen || (TT.dlen>1 && TT.dlen != utf8towc(&wc, TT.d, TT.dlen)))
      error_exit("bad -d '%s'", TT.d);
  }

  // Parse ranges, which are attached to a selection type (only one can be set)
  for (i = 0; i<ARRAY_LEN(TT.select); i++) {
    sprintf(buf, "bad -%c", "CFfcb"[i]); // reverse order from newtoy optstr
    for (al = TT.select[i]; al; al = al->next)
      for (s = al->arg; *s; s++) if (isspace(*s)) *s = ',';
    if (TT.select[i]) comma_args(TT.select[i], 0, buf, get_range);
  }
  if (!TT.pairs) error_exit("no selections");

  // Sort and collate selections
  if (!FLAG(D)) {
    int from, to;
    unsigned *pairs = (void *)toybuf;

    qsort(toybuf, TT.pairs, 8, (void *)compar);
    for (to = 0, from = 2; from/2 < TT.pairs; from += 2) {
      if (pairs[from] > pairs[to+1]) {
        to += 2;
        memcpy(pairs+to, pairs+from, 2*sizeof(unsigned));
      } else if (pairs[from+1] > pairs[to+1]) pairs[to+1] = pairs[from+1];
    }
    TT.pairs = (to/2)+1;
  }

  // For each argument, loop through lines of file and call cut_line() on each
  loopfiles_lines(toys.optargs, cut_line);
}
