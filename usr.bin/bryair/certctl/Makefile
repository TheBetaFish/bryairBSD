# SPDX-License-Identifier: 0BSD

# This is also one of the tools that the build needs: see Makefile.inc1.
PROG=	certctl
SRCS=	certctl.c base.c hash.c
MAN=	certctl.8
BINDIR=	/usr/sbin

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.include <bsd.prog.mk>
