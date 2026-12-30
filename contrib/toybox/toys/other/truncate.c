/* truncate.c - set file length, extending sparsely if necessary
 *
 * Copyright 2011 Rob Landley <rob@landley.net>

USE_TRUNCATE(NEWTOY(truncate, "<1s:r:l#o#<0dc[!srd]", TOYFLAG_USR|TOYFLAG_BIN))

config TRUNCATE
  bool "truncate"
  default y
  help
    usage: truncate [-c] {-s SIZE|-r FILE|-d [-o OFFSET] -l LENGTH} file...

    Set length of file(s), extending sparsely if necessary.

    -c	Don't create file if it doesn't exist
    -d	Zero LENGTH bytes at OFFSET instead, and free their disk space if possible
    -l	LENGTH for -d
    -o	OFFSET for -d (default 0)
    -r	New size is that of FILE
    -s	New size (with optional prefix and suffix)

    SIZE prefix: + add, - subtract, < shrink to, > expand to,
                 / multiple rounding down, % multiple rounding up
    SIZE suffix: k=1024, m=1024^2, g=1024^3, t=1024^4, p=1024^5, e=1024^6
*/

#define FOR_truncate
#include "toys.h"

GLOBALS(
  long o, l;
  char *r, *s;

  long long size;
  int type;
)

// Zero a part of the file that already exists, without changing the length.
static void do_dealloc(int fd, char *name)
{
  long long pos = TT.o, end = fdlength(fd);

  if (TT.l < end-pos) end = pos+TT.l;
#ifdef SPACECTL_DEALLOC
  while (pos<end) {
    struct spacectl_range range = {pos, end-pos};

    if (fspacectl(fd, SPACECTL_DEALLOC, &range, 0, &range)) {
      if (errno == EINTR) continue;
      return perror_msg_raw(name);
    }
    if (range.r_offset<=pos) break;
    pos = range.r_offset;
  }
#else
  memset(toybuf, 0, sizeof(toybuf));
  while (pos<end) {
    long len = pwrite(fd, toybuf, minof(sizeof(toybuf), end-pos), pos);

    if (len<1) return perror_msg_raw(name);
    pos += len;
  }
#endif
}

static void do_truncate(int fd, char *name)
{
  long long size;

  if (fd<0) return;
  if (FLAG(d)) return do_dealloc(fd, name);

  if (TT.type == -1) size = TT.size;
  else {
    size = fdlength(fd);
    if (TT.type<2) size += TT.size*(1-(2*TT.type));
    else if (TT.type<4) {
      if ((TT.type==2) ? (size <= TT.size) : (size >= TT.size)) return;
      size = TT.size;
    } else {
      size = (size+(TT.type-4)*(TT.size-1))/TT.size;
      size *= TT.size;
    }
    if (size<0) size = 0;
  }
  if (ftruncate(fd, size)) perror_msg("'%s' to '%lld'", name, size);
}

void truncate_main(void)
{
  int cr = !FLAG(c), len;
  struct stat st;

  if (FLAG(d) ? TT.l<1 : FLAG(l) || FLAG(o)) help_exit("-d needs -l above 0");
  TT.type = -1;
  if (FLAG(r)) {
    xstat(TT.r, &st);
    TT.size = st.st_size;
  } else if (FLAG(s)) {
    if (*TT.s && -1 != (TT.type = stridx("+-<>/%", *TT.s))) TT.s++;

    // Everywhere else b is 512 bytes, but nobody expects that in a file size.
    len = strlen(TT.s);
    if (len && tolower(TT.s[len-1])=='b' && strncasecmp(TT.s, "0x", 2))
      TT.s = xmprintf("%.*s", len-1, TT.s);
    TT.size = atolx(TT.s);
    if (TT.size<0 || (TT.type>3 && !TT.size)) error_exit("bad -s");
  } else if (!FLAG(d)) help_exit("Needs -s, -r or -d");

  // Create files with mask rwrwrw.
  // Nonexistent files are only an error if we're supposed to create them.
  loopfiles_rw(toys.optargs, O_WRONLY|O_CLOEXEC|(cr ? O_CREAT|WARN_ONLY : 0),
    0666, do_truncate);
}
