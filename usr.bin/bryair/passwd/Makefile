# SPDX-License-Identifier: 0BSD

PROG=	passwd
SRCS=	passwd.c accounts.c people.c password.c hash.c user.c
BINOWN=	root
BINMODE=4555

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.include <bsd.prog.mk>
