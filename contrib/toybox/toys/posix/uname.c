/* uname.c - return system name
 *
 * Copyright 2008 Rob Landley <rob@landley.net>
 *
 * See http://opengroup.org/onlinepubs/9699919799/utilities/uname.html

USE_UNAME(NEWTOY(uname, ">0bUKipaomvrns", TOYFLAG_BIN))
USE_ARCH(NEWTOY(arch, 0, TOYFLAG_USR|TOYFLAG_BIN))

config ARCH
  bool "arch"
  default y
  help
    usage: arch

    Print machine (hardware) name, same as uname -m.

config UNAME
  bool "uname"
  default y
  help
    usage: uname [-asnrvmopiKUb]

    Print system information.

    -s	System name
    -n	Network (domain) name
    -r	Kernel Release number
    -v	Kernel Version
    -m	Machine (hardware) name
    -a	All of the above (in order)

    -o	Userspace type (same as -s on BSD)
    -p	Processor type

    Only on FreeBSD and systems made from it:

    -i	Kernel configuration
    -K	Version number of the kernel
    -U	Version number of the userspace
    -b	Build ID of the kernel

    An environment variable UNAME_X replaces what option -X shows.
*/

#define FOR_uname
#define FORCE_FLAGS
#include "toys.h"

#ifdef __FreeBSD__
#include <sys/param.h>
#include <sys/sysctl.h>

// Information that isn't in uname(2)
static char *extra(char c)
{
  char *name = 0;
  int num = __FreeBSD_version;
  size_t len = sizeof(libbuf)-1;

  if (c=='p') name = "hw.machine_arch";
  if (c=='i') name = "kern.ident";
  if (c=='b') name = "kern.build_id";
  if (c=='K') {
    len = sizeof(num);
    if (sysctlbyname("kern.osreldate", &num, &len, 0, 0)) perror_exit("-K");
  }
  if (c=='K' || c=='U') return xmprintf("%d", num);
  memset(libbuf, 0, sizeof(libbuf));
  if (sysctlbyname(name, libbuf, &len, 0, 0)) perror_exit("-%c", c);

  return xstrdup(libbuf);
}
#else
static char *extra(char c)
{
  if (c != 'p') error_exit("no -%c on this system", c);

  return "unknown";
}
#endif

// An environment variable can replace what each option shows.
static char *override(char c, char *s)
{
  char var[] = {'U','N','A','M','E','_',c,0};

  return getenv(var) ? : s ? : extra(c);
}

void uname_main(void)
{
  struct utsname uts;
  char *all[] = {uts.sysname, uts.nodename, uts.release, uts.version,
    uts.machine, "Toybox"}, *names = "snrvmopiKUb";
  unsigned flags[] = {FLAG_p, FLAG_i, FLAG_K, FLAG_U, FLAG_b};
  int i, space = 0;

  uname(&uts);
  if (!toys.optflags) toys.optflags = FLAG_s;
  if (FLAG(a)) toys.optflags |= FLAG_s|FLAG_n|FLAG_r|FLAG_v|FLAG_m;
#ifdef __FreeBSD__
  if (FLAG(o)) toys.optflags = (toys.optflags&~FLAG_o)|FLAG_s;
#else
  if (FLAG(a)) toys.optflags |= FLAG_o;
#endif
  for (i = 0; i<ARRAY_LEN(all); i++)
    if (toys.optflags&(1<<i)) xprintf("%s%s", space++ ? " " : "", override(names[i], all[i]));
  for (i = 0; i<ARRAY_LEN(flags); i++)
    if (toys.optflags&flags[i])
      xprintf("%s%s", space++ ? " " : "", override(names[i+6], 0));
  xputc('\n');
}

void arch_main(void)
{
  toys.optflags = FLAG_m;
  uname_main();
}
