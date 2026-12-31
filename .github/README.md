# bryairBSD

A desktop operating system built on FreeBSD, with its own desktop, its own browser,
and support for Mac programs. Everything written for it is
[0BSD](https://opensource.org/license/0bsd), which we think is the one truly free
license.

**It's at the very beginning.** Right now this repository is FreeBSD 16-CURRENT with a
few utilities of our own, and the first of its commands replaced. It has its own boot loader,
login screen, desktop and installer, but has only been tested in virtual machines so far.

## The plan

| Part | State |
| --- | --- |
| Mac programs, through [PReV](https://github.com/TheBetaFish/PReV) | Runs many command-line programs on Linux. It compiles for bryairBSD, but hasn't been run there yet |
| Desktop environment, [BDE](https://github.com/TheBetaFish/BDE) | Works, with a terminal, files, a text editor and other small apps, and accounts |
| Web browser | Planned |
| Installer that sets up a desktop, not a server | Works in virtual machines, with partitioning |

The desktop, the browser and other large parts will have repositories of their own, as
PReV does. This one is the operating system underneath.

## Licenses

All new code written for bryairBSD is 0BSD: use it, change it, sell it, close it, and
you don't have to credit anyone.

The whole system can't be 0BSD, because it stands on FreeBSD. FreeBSD's code, and the
other software that comes with it, keeps its own licenses. Most of FreeBSD's is under
the 2-clause BSD license, which asks you to keep its copyright notice. See
[COPYRIGHT](../COPYRIGHT) and the notices in the files themselves. Changes made to one
of those files stay under that file's license.

## Our own utilities

These are written from scratch, from manual pages and system headers, and are 0BSD:

- `bedit`, a text editor with the keys desktop programs use (Ctrl-S saves, Ctrl-Z undoes)
- `bpager`, for reading text a screen at a time
- `pidof`, which FreeBSD doesn't have
- `cat`, `hostname`, `id`, `kill`, `killall`, `mount`, `ps`, `sysctl` and `which`, which
  took the place of FreeBSD's. [REPLACING.md](REPLACING.md) is about that

They get everything from the kernel directly, and need no `/proc`. Building with
`WITHOUT_BRYAIR_UTILS` leaves them out, and FreeBSD's come back.

## Vulkan

Vulkan is how programs draw with the graphics card. The part of it that belongs to a
system is here, written from its public specification and 0BSD: the headers, and
`libvulkan`, which finds the drivers and connects programs to them.

Drivers aren't part of bryairBSD. They're add-ons that you install, under whatever license
they have, and `libvulkan` finds them where packages put them. Without one, programs are
told that there is none.

It has no layers yet, which developers use to check their programs, and the headers don't
have the extensions for coding video. `man libvulkan` has the details. Building with
`WITHOUT_VULKAN` leaves it out.

## The boot loader

`stand/bryair` has our own boot loader, written for bryairBSD and 0BSD. It starts with UEFI
and with older firmware (BIOS), reads the disk, and starts the kernel. Press a key while
the logo is there for a menu: it can show the kernel's messages, start for repairs, or
start the system from before an update. With UEFI it also has the other systems that the
firmware knows. "Start for repairs" gives whoever sits at the
computer full access without a password, as in FreeBSD.

It reads `/boot/loader.conf` like FreeBSD's does. `autoboot_delay` is how many seconds it
waits for a key. It only knows UFS so far, not ZFS or encrypted disks, and FreeBSD's loader
is still in the source for those.

Its background is the desktop's planet, in `/boot/bryair.art`, and the kernel keeps that on
the screen until the desktop comes. Escape shows the messages instead. `make art` in `stand/bryair` draws it again with the
desktop's source.

## toybox

[toybox](https://landley.net/toybox/) has 0BSD versions of many of the small commands
that come from FreeBSD. 37 of them, such as `mkdir`, `sleep`, `cut` and `wc`, have taken
the place of FreeBSD's. The others are in `/usr/libexec/toybox`, next to FreeBSD's, and
replace them one at a time, where they do the same job. Building with `WITHOUT_TOYBOX`
leaves it out, and brings FreeBSD's back.

[REPLACING.md](REPLACING.md) has the plan for replacing the rest of FreeBSD.

## Building

It builds the way FreeBSD does: see [FreeBSD's README](../README.md) and
[the handbook](https://docs.freebsd.org/en/books/handbook/cutting-edge/#makeworld).

## Putting it on a computer

bryairBSD is young. It has only been tested in virtual machines so far, so don't put it on
a computer that you need, and have a copy of what matters to you first.

This makes an installer for a USB stick, on Linux:

```sh
tools/bryair/make-image.sh -i
```

When it's done, it prints how to write it to the stick. That erases the stick. Then start
the computer from it, with Secure Boot turned off in the firmware's settings, because the
boot loader isn't signed. "Try It" opens the desktop without changing anything on the
computer, and keeps nothing. "Install" asks for the disk:

- **Use all of it** erases the disk. It needs at least 8 GB.
- **Use the free space** leaves what's on the disk alone and takes its biggest free part.
  That needs UEFI, and room that is free already: it doesn't shrink anything, so make that
  with the other system's own tools.
- **Choose the partitions** shows the disk and lets you delete partitions and make new ones,
  of the size you want: for the system, for everyone's files (`/home`) and for swap. What the
  computer needs to start is added when it's missing. A partition for files that is there
  already can stay, with what's in it, so the system can be installed again without losing
  them. Nothing is changed before the last question, which says what will be gone.

Next to other systems, its boot loader comes first, and its menu starts the others. For that,
press a key while the logo is there.

The first start from the disk asks for your name and a password. There is no encryption
yet. From a text console, `bryair-install` can erase a disk or use its free space as well, and
the beginning of that script says how it takes a plan for the partitions.
root has no password there.

## Trying it in a virtual machine

On Linux, this builds everything and makes a disk image that boots with BIOS or UEFI:

```sh
tools/bryair/make-image.sh
```

It needs no root, and first checks that everything it uses is installed. When it's done,
it prints the command that starts the image in QEMU. Everything it makes goes in
`bryairbsd-build`, next to the source. `tools/bryair/make-image.sh -h` has the options.

The image starts with [the desktop](https://github.com/TheBetaFish/BDE), which the script
gets from its own repository. The first time, it asks for your name and a password, and
makes your account. root gets the same password. After that there's a login screen, and
Settings, Accounts adds more people. Ctrl+Alt+F1 goes to a text console, and Alt+F9 back.
`-n` makes an image without the desktop, and `-d` uses a copy of its source that you have.

It's for testing. There is no compiler. Until there's an account, root has no
password, and an image without the desktop leaves it to you to set one.

## Thanks

To the FreeBSD Project, for more than thirty years of work that this starts from.

To Rob Landley and everyone who worked on toybox, for giving it away under 0BSD.

bryairBSD is a separate project, and isn't affiliated with or endorsed by FreeBSD.
Please don't send FreeBSD bug reports about bryairBSD.
