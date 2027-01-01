# SPDX-License-Identifier: 0BSD

PROG=	pw
SRCS=	pw.c user.c group.c files.c conf.c home.c people.c password.c hash.c
MAN=	pw.8 pw.conf.5
BINDIR=	/usr/sbin

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.include <bsd.prog.mk>
