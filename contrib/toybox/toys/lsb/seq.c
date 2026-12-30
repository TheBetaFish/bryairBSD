/* seq.c - Count from first to last, by increment.
 *
 * Copyright 2006 Rob Landley <rob@landley.net>
 *
 * http://refspecs.linuxfoundation.org/LSB_4.1.0/LSB-Core-generic/LSB-Core-generic/seq.html

USE_SEQ(NEWTOY(seq, "<1>3?f(format):s(separator):t(terminator):w(fixed-width)(equal-width)", TOYFLAG_USR|TOYFLAG_BIN))

config SEQ
  bool "seq"
  depends on TOYBOX_FLOAT
  default y
  help
    usage: seq [-w|-f fmt_str] [-s sep_str] [-t end_str] [first] [increment] last

    Count from first to last, by increment. Omitted arguments default
    to 1, and increment to -1 if first is larger than last. Two arguments are
    used as first and last. Arguments can be negative or floating point.

    -f	Use fmt_str as a printf-style floating point format string
    -s	Use sep_str as separator, default is a newline character
    -t	Print separator and end_str after the last number
    -w	Pad to equal width with leading zeroes

    The strings can have escape sequences like \n and \t.
*/

#define FOR_seq
#include "toys.h"

GLOBALS(
  char *t, *s, *f;

  int precision, buflen;
)

// Ensure there's one %f escape with correct attributes
static void insanitize(char *f)
{
  char *s = next_printf(f, 0);

  if (!s) error_exit("bad -f no %%f");
  if (-1 == stridx("aAeEfFgG", *s) || (s = next_printf(s, 0)))
    error_exit("bad -f '%s'@%d", f, (int)(s-f+1));
}

// Parse a numeric argument, setting TT.precision to how many digits it has
// after the decimal point.
static double parsef(char *s)
{
  char *dp = strchr(s, '.'), *ee;
  long digits = dp ? strcspn(dp+1, "eE") : 0;

  if (!strcasestr(s, "0x")) {
    if ((ee = strpbrk(s, "eE"))) digits -= strtol(ee+1, 0, 10);
    TT.precision = maxof(TT.precision, minof(digits, 99));
  }

  return xstrtod(s);
}

static char *flush_toybuf(char *ss)
{
  if (ss-toybuf<TT.buflen) return ss;
  xwrite(1, toybuf, ss-toybuf);

  return toybuf;
}

// Replace escape sequences in place, the result is never longer.
static char *escapes(char *str)
{
  char *in = str, *out = str;

  while (*in) {
    if (*in=='\\' && in[1]>='0' && in[1]<='7') {
      int i, n = 0;

      for (in++, i = 0; i<3 && *in>='0' && *in<='7'; i++) n = n*8+*in++-'0';
      *out++ = n;
    } else *out++ = unescape2(&in, 0);
  }
  *out = 0;

  return str;
}

// Print a number with no more digits than it needs
static int shortest(char *buf, double dd)
{
  int len = sprintf(buf, "%.*f", TT.precision, dd);

  if (TT.precision) {
    while (buf[len-1]=='0') len--;
    if (buf[len-1]=='.') len--;
    buf[len] = 0;
    if (!strcmp(buf, "-0")) len = sprintf(buf, "0");
  }

  return len;
}

void seq_main(void)
{
  char fbuf[64], *ss;
  double first = 1, increment = 1, last, dd, slack;
  long ii, inc = 1, len, slen;

  // parse arguments
  TT.s = TT.s ? escapes(TT.s) : "\n";
  if (TT.t) escapes(TT.t);
  if (TT.f) escapes(TT.f);
  switch (toys.optc) {
    case 3: increment = parsef(toys.optargs[1]);
    case 2: first = parsef(*toys.optargs);
    default: last = xstrtod(toys.optargs[toys.optc-1]);
  }
  if (toys.optc<3 && first>last) increment = -1;
  if (!increment) error_exit("increment is 0");
  if (toys.optc==3 && first!=last && (first<last) != (increment>0))
    error_exit("increment has wrong sign");
  if (!isfinite(first) || !isfinite(last) || !isfinite(increment))
    error_exit("not a number");

  // The last number that is shown. 3*0.1 is a tiny bit more than 0.3, but
  // should count as that.
  last = first+increment*floor((last-first)/increment+1e-9);
  slack = fabs(increment)/2;

  // measure arguments
  if (FLAG(f)) insanitize(TT.f);
  for (ii = len = 0; ii<3; ii++) {
    dd = (double []){first, increment, last}[ii];
    if (FLAG(f)) len = maxof(len, snprintf(0, 0, TT.f, dd)+8);
    else if (ii != 1) len = maxof(len, snprintf(0, 0, "%.*f", TT.precision, dd));
    if (ii == 2) dd += increment;
    slen = dd;
    if (dd != slen) inc = 0;
  }
  if (!FLAG(f)) sprintf(TT.f = fbuf, "%%0%ld.%df", len, TT.precision);
  TT.buflen = sizeof(toybuf)-sizeof(fbuf)-len-TT.precision-strlen(TT.s);
  if (TT.buflen<0) error_exit("bad -s");

  // fast path: when everything fits in a long with no flags.
  if (!toys.optflags && inc) {
    ii = first;
    len = last;
    inc = increment;
    ss = toybuf;
    if (inc>0) for (; ii<=len; ii += inc)
      ss = flush_toybuf(ss+sprintf(ss, "%ld\n", ii));
    else if (inc<0) for (; ii>=len; ii += inc)
      ss = flush_toybuf(ss+sprintf(ss, "%ld\n", ii));
    if (ss != toybuf) xwrite(1, toybuf, ss-toybuf);

    return;
  }

  // Slow path, floating point and fancy sprintf() patterns
  for (ii = 0, ss = toybuf;; ii++) {
    // Multiply to avoid accumulating rounding errors from increment.
    dd = first+ii*increment;
    if ((increment<0 && dd<last-slack) || (increment>0 && dd>last+slack)) break;
    if (ii) ss = flush_toybuf(stpcpy(ss, TT.s));
    ss += FLAG(f) || FLAG(w) ? sprintf(ss, TT.f, dd) : shortest(ss, dd);
  }
  if (TT.t) {
    ss = stpcpy(ss, TT.s);
    xwrite(1, toybuf, ss-toybuf);
    xwrite(1, TT.t, strlen(TT.t));
    ss = toybuf;
  }
  *ss++ = '\n';
  xwrite(1, toybuf, ss-toybuf);
}
