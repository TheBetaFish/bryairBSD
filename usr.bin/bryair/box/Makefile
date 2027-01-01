# SPDX-License-Identifier: 0BSD

PROG=	box
SRCS=	box.c jails.c
MAN=	box.8
BINDIR=	/usr/libexec/bryair
BINOWN=	root
BINMODE=4555

# What pw(8) is in a box for installing
SCRIPTS=	pw.sh
SCRIPTSNAME=	box-pw
SCRIPTSDIR=	/usr/libexec/bryair
SCRIPTSMODE=	555

.include <bsd.prog.mk>
