# SPDX-License-Identifier: 0BSD

# It needs nothing but the C library: see ../net. Where the packages are, and whose
# they have to be, is in usr.sbin/pkg and share/keys.
PROG=	pkg
SRCS=	pkg.c
SRCS+=	base.c cert.c cipher.c hash.c http.c public.c tls.c url.c
MAN=	pkg.7
BINDIR=	/usr/sbin

CONFS=	${SRCTOP}/usr.sbin/pkg/FreeBSD.conf.latest
CONFSNAME=	FreeBSD.conf
CONFSDIR=	/etc/pkg
CONFSMODE=	644

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net
# See ../update/Makefile.
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers

.include <bsd.prog.mk>
