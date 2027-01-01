# SPDX-License-Identifier: 0BSD

# It needs nothing but the C library: see ../net.
PROG=	fetch
SRCS=	fetch.c
SRCS+=	base.c cert.c cipher.c hash.c http.c public.c tls.c url.c
MAN=	fetch.1

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net
# See ../update/Makefile.
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers

.include <bsd.prog.mk>
