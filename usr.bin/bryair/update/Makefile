# SPDX-License-Identifier: 0BSD

# It needs nothing but the C library: see ../net.
PROG=	update
SRCS=	update.c index.c swap.c
SRCS+=	base.c cert.c cipher.c hash.c http.c inflate.c public.c sign.c tls.c url.c
MAN=	update.8
BINDIR=	/usr/sbin

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net
# For the processor's AES: bytes are read with instructions that can start anywhere,
# and don't warn of what's in the compiler's own headers.
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers

# Who may make updates. tools/bryair/release.sh makes this one.
.if exists(${.CURDIR}/bryair.pub)
FILES=	bryair.pub
FILESDIR=	/usr/share/keys/bryair
.endif

.include <bsd.prog.mk>
