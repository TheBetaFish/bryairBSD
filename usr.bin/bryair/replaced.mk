# SPDX-License-Identifier: 0BSD
#
# bryairBSD's own utilities that are used instead of FreeBSD's. The Makefiles of
# bin, sbin, usr.bin, usr.sbin and libexec leave these out. FreeBSD's are still there for /rescue
# and for what the build itself needs.

OWN_BIN=	cat hostname kill ps
OWN_SBIN=	mount sysctl
OWN_USRBIN=	id killall login passwd su which
OWN_USRSBIN=	pw pwd_mkdb
OWN_LIBEXEC=	getty
