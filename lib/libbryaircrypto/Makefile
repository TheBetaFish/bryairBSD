# SPDX-License-Identifier: 0BSD

# What OpenSSH and libfido2 need to calculate with, out of ../../usr.bin/bryair/net:
# our own code, with the names of functions that they know. Nothing else should use
# it, so it's private, and names.h gives all of it names that can't be mixed up.
PACKAGE=	ssh
LIB=	bryaircrypto
PRIVATELIB=
SHLIB_MAJOR=	1
NET=	${SRCTOP}/usr.bin/bryair/net

SRCS=	bn.c evp.c keys.c pem.c
SRCS+=	base.c big.c cipher.c hash.c nist.c public.c rsa.c sign.c
.PATH:	${NET}

CFLAGS+=	-I${.CURDIR}/include -I${NET}
# See usr.bin/bryair/update/Makefile.
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers
VERSION_MAP=	${.CURDIR}/version.map
WARNS?=	6
MAN=

.include <bsd.lib.mk>
