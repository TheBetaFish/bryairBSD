# bryairBSD

A desktop operating system built on FreeBSD, with its own desktop, its own browser,
and support for Mac programs. Everything written for it is
[0BSD](https://opensource.org/license/0bsd), which we think is the one truly free
license.

**It's at the very beginning.** Right now this repository is FreeBSD 16-CURRENT with a
few utilities of our own, and the first of its commands replaced. A disk image with the desktop can be made for a virtual machine,
but there is nothing to install yet.

## The plan

| Part | State |
| --- | --- |
| Mac programs, through [PReV](https://github.com/TheBetaFish/PReV) | Runs many command-line programs on Linux. It compiles for bryairBSD, but hasn't been run there yet |
| Desktop environment, [BDE](https://github.com/TheBetaFish/BDE) | Works, with a terminal, files, a text editor and other small apps. Only root can use it so far |
| Web browser | Planned |
| Installer that sets up a desktop, not a server | Planned |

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
- `ps`, `killall`, `sysctl` and `mount`, in `/usr/libexec/bryair` until they have proven
  themselves. FreeBSD's are still the ones you get by default

They get everything from the kernel directly, and need no `/proc`. Building with
`WITHOUT_BRYAIR_UTILS` leaves them out.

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

## toybox

[toybox](https://landley.net/toybox/) has 0BSD versions of many of the small commands
that come from FreeBSD. 24 of them, such as `mkdir`, `sleep`, `head` and `wc`, have taken
the place of FreeBSD's. The others are in `/usr/libexec/toybox`, next to FreeBSD's, and
replace them one at a time, where they do the same job. Building with `WITHOUT_TOYBOX`
leaves it out, and brings FreeBSD's back.

[REPLACING.md](REPLACING.md) has the plan for replacing the rest of FreeBSD.

## Building

It builds the way FreeBSD does: see [FreeBSD's README](../README.md) and
[the handbook](https://docs.freebsd.org/en/books/handbook/cutting-edge/#makeworld).

## Trying it in a virtual machine

On Linux, this builds everything and makes a disk image that boots with BIOS or UEFI:

```sh
tools/bryair/make-image.sh
```

It needs no root, and first checks that everything it uses is installed. When it's done,
it prints the command that starts the image in QEMU. Everything it makes goes in
`bryairbsd-build`, next to the source. `tools/bryair/make-image.sh -h` has the options.

The image starts with [the desktop](https://github.com/TheBetaFish/BDE), which the script
gets from its own repository. "Quit the Desktop" in the menu goes to a text console, and
there `service bde start` brings it back. `-n` makes an image without it, and `-d` uses a
copy of its source that you have.

It's for testing. The desktop starts as root without asking for a password, even if you
set one, because it has no login screen yet. `sysrc bde_enable=NO` turns that off. Root
has no password, and there is no installer or compiler.

## Thanks

To the FreeBSD Project, for more than thirty years of work that this starts from.

To Rob Landley and everyone who worked on toybox, for giving it away under 0BSD.

bryairBSD is a separate project, and isn't affiliated with or endorsed by FreeBSD.
Please don't send FreeBSD bug reports about bryairBSD.
