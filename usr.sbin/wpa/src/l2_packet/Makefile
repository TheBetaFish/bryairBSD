.include <src.opts.mk>

.include "../../Makefile.inc"

.include "../../Makefile.crypto"

LIB=	wpal2_packet
INTERNALLIB=

# bryairBSD's, which does without libpcap
SRCS=	bryair_l2.c

CFLAGS+=-DIEEE8021X_EAPOL

# We are only interested in includes at this point. Not libraries.
LIBADD=

.include <bsd.lib.mk>
