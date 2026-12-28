# bryairBSD

A desktop operating system built on FreeBSD, with its own desktop, its own browser,
and support for Mac programs. Everything written for it is
[0BSD](https://opensource.org/license/0bsd), which we think is the one truly free
license.

**It's at the very beginning.** Right now this repository is FreeBSD 16-CURRENT, and
the parts that make it bryairBSD are still to come. There is nothing to install yet.

## The plan

| Part | State |
| --- | --- |
| Mac programs, through [PReV](https://github.com/TheBetaFish/PReV) | Runs many command-line programs on Linux. It compiles for bryairBSD, but hasn't been run there yet |
| Desktop environment | Planned |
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

## Building

It builds the way FreeBSD does: see [FreeBSD's README](../README.md) and
[the handbook](https://docs.freebsd.org/en/books/handbook/cutting-edge/#makeworld).

## Thanks

To the FreeBSD Project, for more than thirty years of work that this starts from.
bryairBSD is a separate project, and isn't affiliated with or endorsed by FreeBSD.
Please don't send FreeBSD bug reports about bryairBSD.
