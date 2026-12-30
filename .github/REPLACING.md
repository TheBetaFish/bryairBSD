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
| Small commands | 24 replaced by toybox's, see below |
| `ps`, `killall`, `sysctl`, `mount` | Ours are ready to be compared. FreeBSD's are still the default |
| Compression with xz | FreeBSD already uses XZ Utils, whose library and main commands are 0BSD |
| Other commands, start scripts, C library | FreeBSD's |
| Kernel | FreeBSD's, about 10 million lines with its drivers. This comes last, if ever |
| Compiler | LLVM, under the Apache license. It's a tool to build with, and isn't in the disk image |
| Drivers for graphics cards | Add-ons that you install, under their own licenses |

## Commands

Replaced: `basename` `dirname` `false` `fsync` `head` `link` `logname` `mkdir` `mkfifo`
`nice` `nohup` `paste` `printenv` `pwd` `rmdir` `sleep` `sync` `tee` `true` `tty`
`unlink` `wc` `whoami` `yes`

A few things about them are different now:

- `wc` with a file doesn't put blanks before its numbers.
- `mkdir -v` says more, and to the standard error.
- `paste -s` always ends the last line.

Compared, and what toybox's lack before they can be next:

| Command | What's missing |
| --- | --- |
| `cut` | `-w`, and `-s` with some lines |
| `comm` | `-i` |
| `echo` | It takes `-e` and `-E` as options, FreeBSD's prints them |
| `expand` | Widths like `-4` |
| `factor` | Numbers over 64 bits, and big primes take forever |
| `groups` | It doesn't show all of them |
| `nl` | `-i`, and lines without a number have other blanks |
| `rev` | It breaks letters that aren't English ones |
| `seq` | Counting down without being told to, and `-t` |
| `truncate` | `-r` |
| `tsort` | `-q`, and it has another order |
| `uname` | `-b`, `-i`, `-K` and `-U`, and `-p` doesn't know |
| `uniq` | `-D`, and `-c` has other blanks |

FreeBSD's versions stay in the source, for `/rescue`, for the tools that the build itself
uses, and for `WITHOUT_TOYBOX`.
