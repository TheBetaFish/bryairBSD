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
| Login screen and making accounts | Our own, 0BSD, part of the desktop. FreeBSD's `pw` writes the list of accounts |
| Small commands | 37 replaced by toybox's, see below |
| `ps`, `killall`, `sysctl`, `mount` | Ours are ready to be compared. FreeBSD's are still the default |
| Compression with xz | FreeBSD already uses XZ Utils, whose library and main commands are 0BSD |
| Other commands, start scripts, C library | FreeBSD's |
| Kernel | FreeBSD's, about 10 million lines with its drivers. This comes last, if ever |
| Compiler | LLVM, under the Apache license. It's a tool to build with, and isn't in the disk image |
| Drivers for graphics cards | Add-ons that you install, under their own licenses |

## Commands

Replaced: `basename` `comm` `cut` `dirname` `echo` `expand` `false` `fsync` `groups`
`head` `link` `logname` `mkdir` `mkfifo` `nice` `nl` `nohup` `paste` `printenv` `pwd`
`rev` `rmdir` `seq` `sleep` `sync` `tee` `true` `truncate` `tsort` `tty` `uname`
`unexpand` `uniq` `unlink` `wc` `whoami` `yes`

A few things about them are different now:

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
| `cat` | `-b`, `-l`, `-n` and `-s` |
| `factor` | Numbers over 64 bits, and big primes take forever |
| `id` | `-A`, `-M`, `-P`, `-c`, `-d`, `-p` and `-s` |

The ones that every script uses, like `ls`, `cp`, `rm`, `chmod`, `sed` and `grep`, need
a lot more cases before anyone can say what's missing.

FreeBSD's versions stay in the source, for `/rescue`, for the tools that the build itself
uses, and for `WITHOUT_TOYBOX`.
