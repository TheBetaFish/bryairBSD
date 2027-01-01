PACKAGE=geom
.PATH: ${SRCTOP}/sys/geom/eli

GEOM_CLASS=	eli
# bryair_crypto.c is instead of g_eli_crypto.c, which needs OpenSSL here.
SRCS=	bryair_crypto.c aes.c cipher.c hash.c base.c
SRCS+=	camellia.c camellia-api.c
SRCS+=	g_eli_hmac.c
SRCS+=	g_eli_key.c
SRCS+=	pkcs5v2.c

LIBADD=	md

CFLAGS+=-I${SRCTOP}/sys
.PATH:	${SRCTOP}/sys/crypto/camellia ${SRCTOP}/usr.bin/bryair/net
.for _f in aes cipher hash base
CFLAGS.${_f}.c+=	-I${SRCTOP}/usr.bin/bryair/net -fvisibility=hidden
.endfor
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers

.include <bsd.lib.mk>
