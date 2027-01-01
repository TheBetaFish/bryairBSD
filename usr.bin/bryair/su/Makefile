# SPDX-License-Identifier: 0BSD

PROG=	su
SRCS=	su.c access.c password.c hash.c user.c
BINOWN=	root
BINMODE=4555

.PATH:	${.CURDIR:H}/login ${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/login -I${.CURDIR:H}/net

.include <bsd.prog.mk>
