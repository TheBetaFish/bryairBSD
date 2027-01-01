# SPDX-License-Identifier: 0BSD

PROG=	root
SRCS=	root.c password.c hash.c
MAN=	root.1 root.conf.5
BINMODE=4555
LIBADD=	util

# The hashes are those of update(8).
.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.include <bsd.prog.mk>
