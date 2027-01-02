# Replacing FreeBSD, piece by piece

bryairBSD starts from FreeBSD, and most of FreeBSD is under the 2-clause BSD license. The
goal is a desktop where as much as possible is
[0BSD](https://opensource.org/license/0bsd). A license can't be changed by editing files:
only whoever wrote them could do that. So pieces are replaced as a whole, by code that was
0BSD from the start, or that is written new without copying.

## How a piece is replaced

1. Find or write one that does the same job, and is 0BSD. What's written new comes from
   manual pages, standards and what the old one does, not from its source.
2. Compare them. For commands, `usr.bin/toybox/compare.sh` runs hundreds of small cases
   with both. The system's own scripts depend on these details.
3. Fix what's different and matters, and leave out what isn't ready.
4. Use the new one, build the whole system, and start it.

## Where it stands

| Part | State |
| --- | --- |
| Desktop ([BDE](https://github.com/TheBetaFish/BDE)) | Our own, 0BSD |
| Vulkan headers and loader | Our own, 0BSD |
| Boot loader | Our own, 0BSD, for UEFI and BIOS. It's in `stand/bryair` |
| Login screen and making accounts | Our own, 0BSD, part of the desktop. Our own `pw` writes the list of accounts |
| Small commands | 37 replaced by toybox's, see below |
| `bsdcat`, `bzip2`, `cat`, `certctl`, `cpio`, `fetch`, `getty`, `hostname`, `id`, `kill`, `killall`, `less`, `login`, `man`, `mount`, `ntpd`, `passwd`, `pkg` (that gets the real one), `ps`, `pw`, `pwd_mkdb`, `su`, `sysctl`, `tar`, `unzip`, `which` | Our own, 0BSD. They're in `usr.bin/bryair` |
| `install`, which gets apps | Our own, 0BSD. The apps come from FreeBSD's packages, with its `pkg`, but another source can take its place |
| `update`, for the system itself | Our own, 0BSD, in place of `freebsd-update` and packages of the system |
| Wi-Fi's own part for raw packets | Ours, `usr.sbin/wpa/src/l2_packet/bryair_l2.c`, instead of libpcap |
| OpenSSL | Not in the system any more. What used it has our own, 0BSD: see `usr.bin/bryair/net` and below |
| zlib and libfetch | `update`, `fetch` and `pkg` use our own, 0BSD. FreeBSD's other programs still use the old ones |
| libarchive and libbz2 | `tar` does without the first. The second is our own, 0BSD, with the same functions, so that apps and `gzip` can use it |
| `root`, instead of `sudo` or `doas` | Our own, 0BSD |
| `box`, which apps run in | Our own, 0BSD, on top of the kernel's jails |
| Wi-Fi and sound | The desktop's part is our own, 0BSD. The drivers and `wpa_supplicant`, which does the encryption, aren't |
| Compression with xz | FreeBSD already uses XZ Utils, whose library and main commands are 0BSD. `tar` uses it too |
| Other commands, start scripts, C library | FreeBSD's |
| Kernel | FreeBSD's, about 10 million lines with its drivers. This comes last, if ever |
| Compiler | LLVM, under the Apache license. It's a tool to build with, and isn't in the disk image |
| Drivers for graphics cards | Add-ons that you install, under their own licenses |

## What is left out

What a desktop doesn't need isn't replaced but left out: mail, NIS and NFS servers, ZFS and
DTrace, virtual machines, Kerberos servers, RAID tools, and so on. That is two lists:

- `share/mk/bryair.opts.mk` has the parts that FreeBSD has an option for.
- `usr.bin/bryair/left-out.mk` has the other programs, libraries and start scripts.

The source of all of that is still there, and `WITH_ZFS=yes`, for example, builds a part
again. `WITH_EXTRA_PROGRAMS=yes` does that for the second list. Leaving it in makes it easy
to take over FreeBSD's fixes.

Apps from packages load some of FreeBSD's libraries. So before a library is left out, look
which packages need it. Five are out of the system. Libarchive and those of OpenSSL and of Kerberos,
which Firefox needs, come with the first app: see below. Libpcap, and the ones for InfiniBand that
qemu loads, come with an app that needs them.

Different because of that:

- Messages from `periodic` go to `/var/log/daily.log`, `weekly.log` and `monthly.log`, and
  not to root's mail. What `cron` wants to send is dropped.
- There's no `/rescue`. Start from the installer's USB stick to repair a system.
- `iasl`, which writes and reads programs in a computer's ACPI tables, is a package:
  `install acpica-tools`. `acpidump -d` needs it. `acpidb` is gone.
- `vi` and `view` start `bedit`, which is no vi: it says so, and ^Q quits. For a real one there's
  `install vim` or `install nvi2`. `ex` is gone.
- There's no `make`, as FreeBSD's isn't for much but building FreeBSD. `install gmake` and
  `install ninja` have those that most other programs are built with.
- `pflogd` is gone, which wrote down what the firewall logs.
- There's no `csh`. Give accounts that use it another shell before the update:
  `pw usermod NAME -s /bin/sh`.

## OpenSSL

Nothing in the system uses it, and it isn't in the image. `WITH_OPENSSL=yes` builds it again, but
that makes no difference to what's here:

| What | How it does without |
| --- | --- |
| SSH, and security keys | `lib/libbryaircrypto`: ours, with the part of OpenSSL's interface that they need. Its functions have other names inside, so that an app's OpenSSL is never mixed up with it |
| `fetch`, `pkg`, `certctl` | Written new |
| Wi-Fi | `wpa_supplicant` has its own code for most, and `src/crypto/bryair_ec.c` is ours for WPA3 |
| Encrypted disks (`geli`), and zip files with a password | Ours, next to the library, and in `tar` |

Apps do use OpenSSL: a lot of them load FreeBSD's. So `install` gets its two libraries with the
first app, out of FreeBSD's packages, like any app: see `usr.bin/bryair/install/libs.sh`. It
does the same with Kerberos and libarchive.

What's no longer there because of that:

- SSH can't use 3DES, nor open private keys with a password in the oldest form (with `DES-EDE3`
  in them). `ssh-keygen -p` on a system that still can makes a newer form of it. RSA keys are made with a
  multiple of 128 bits.
- `fetch` has no FTP, no client certificates, and no switch to trust a server blindly.
- `ntp-keygen`, `dumpon` with encryption, and signing EFI programs.
- Wi-Fi with a user name and password (WPA Enterprise) only works with servers that take RSA or
  DHE for TLS 1.2.
- libfetch has no `https`. Few apps use it.

## Archives

`tar`, `cpio`, `unzip` and `bsdcat` are one program of 300 KB, in `usr.bin/bryair/tar`, and take the
options of FreeBSD's. It reads tar, cpio, zip, 7-zip, ar, deb, rpm, CD images and lists of `mtree`, and
writes all but the last four. What's packed is unpacked by our own code, except for xz, lzma and lzip,
which the 0BSD library of XZ Utils does. `tools/bryair/tests/tar.py` sends archives to the
programs of others and back, and opens damaged and nasty ones.

What FreeBSD's could and this can't:

- Reading RAR, Windows cabinet, xar, LHA and WARC files, 7-zip files with a password, and the PPMd method.
  `install 7-zip` has a program that can.
- Writing CD images, lists for `mtree`, and shell archives.
- `zstd`, `lzop`, `lrzip` and `grzip` files are made by the programs of that name. `zstd` is in the
  system.

`less` has `more`, `zless` and `bpager` as other names. It has no history file, keys can't be
changed with `lesskey`, and it doesn't open links.

## Manual pages

`man`, `mandoc`, `apropos`, `whatis`, `manpath` and `makewhatis` are one program, in
`usr.bin/bryair/man`. It reads both languages that pages are written in, with their tables and
equations, and writes text or web pages. Of the system's 3,405 pages, 3,369 come out exactly as
from FreeBSD's `mandoc`. The others have another blank or break somewhere, mostly in tables.

The list that `apropos` looks in is a text file now. What takes more than names, such as
`apropos Ev=EDITOR`, reads the pages.

What FreeBSD's could and this can't: PostScript, PDF and Markdown, turning one of the languages into the
other, and most of its advice about style. The pages about these languages, such as `man mdoc`, are still
FreeBSD's.

## The clock

`ntpd` is ours. It asks servers and keeps this computer's clock right, and reads the same
`/etc/ntp.conf`. `tools/bryair/tests/ntpd.sh` tries it with days of made-up clocks and networks.
It doesn't tell others what time it is, has no keys, and can't use a radio clock on a cable. Of
the programs around it, `ntpd -s` shows what `ntpq -p` did, and `ntpd -gq` sets the clock once as
`ntpdate` and `sntp` did. `ntpdc` and `ntptime` are gone.

## What our own programs still use of FreeBSD

Its C library. `tar` and `bzip2` also use our own libbz2, and `tar` the 0BSD one of XZ Utils. Nothing else is
linked into them.

`pw`, `passwd` and `pwd_mkdb` write the accounts with `common/people.c`. It also makes the two
databases that the C library looks them up in, as `pwd.h` and FreeBSD's own files show them.
`login` does what the limits and settings in `/etc/login.conf` say by itself, in
`common/user.c`, and `root` and `su` use the same. `getty` has a table of terminals of its own,
`/etc/gettytab`, with the same names in it.

Passwords are checked by our own `common/password.c`, and `common/jails.c` asks the kernel
about jails, in `usr.bin/bryair`. toybox doesn't need them either, as its `mkpasswd` is left
out. The two libraries are still in the system, for FreeBSD's programs that use them:

- libcrypt: `init`, PAM (for `sshd` and `cron`), `chpass`, `newgrp`, `csh`, `crypt`, and its SSH
- libjail: `jail`, `jls`, `jexec`, `ifconfig`, `route`, `arp`, `netstat`, `sockstat`, `top`,
  `pgrep`, `pkill`, `cpuset`, `pkg`, `zfs`, `bectl`, `ipfw` and a few rare ones

They can go once those are replaced.

Our own check knows passwords stored with SHA-512, as bryairBSD does, and with SHA-256. For
the older kinds (MD5, DES, Blowfish), set the password again with `passwd`.

## Commands

Replaced by our own: `apropos` `bsdcat` `bzip2` `bzip2recover` `cat` `certctl` `cpio` `fetch` `getty` `hostname` `id` `kill` `killall` `less` `login` `makewhatis` `man` `mandoc` `mount` `passwd` `pkg` `ps` `pw`
`pwd_mkdb` `su` `sysctl` `tar` `unzip` `whatis` `which`.
`man bryair-utils` says what's different about them.

Replaced by toybox's: `basename` `comm` `cut` `dirname` `echo` `expand` `false` `fsync` `groups`
`head` `link` `logname` `mkdir` `mkfifo` `nice` `nl` `nohup` `paste` `printenv` `pwd`
`rev` `rmdir` `seq` `sleep` `sync` `tee` `true` `truncate` `tsort` `tty` `uname`
`unexpand` `uniq` `unlink` `wc` `whoami` `yes`

A few things about toybox's are different:

- `wc` with a file doesn't put blanks before its numbers.
- `mkdir -v` says more, and to the standard error.
- `paste -s` always ends the last line.
- `seq` prints whole numbers as they are. FreeBSD's prints `1e+06` for 1000001.
- `tsort` has no `-d` and `-l`, and may choose another order that is right too.
- `uniq` doesn't have the old `-1` and `+1`. Use `-f 1` and `-s 1`.
- `cut` says so when a range is backwards, like `3-2`.
- Bytes that aren't text no longer stop `cut`, `expand` and `rev`.

Compared, and what toybox's lack before they can be next:

| Command | What's missing |
| --- | --- |
| `factor` | Numbers over 64 bits, and big primes take forever |

The ones that every script uses, like `ls`, `cp`, `rm`, `chmod`, `sed` and `grep`, need
a lot more cases before anyone can say what's missing.

FreeBSD's versions stay in the source, for the tools that the build itself uses, and for `WITHOUT_TOYBOX` and `WITHOUT_BRYAIR_UTILS`.
