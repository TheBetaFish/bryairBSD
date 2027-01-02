# SPDX-License-Identifier: 0BSD
# One small program for archives. It does what its name says.

PROG=	tar
SRCS=	archive.c common.c cpio.c deflate.c disk_in.c disk_out.c filter.c flow.c \
	inflate.c iso_in.c lz4.c lzw.c main.c marks.c mtree_in.c number.c seven_in.c \
	seven_out.c small_in.c small_out.c tar.c tar_in.c tar_out.c unzip.c unzstd.c \
	zip_in.c zip_out.c
# For zip files with a password
SRCS+=	base.c cipher.c hash.c
MAN=	tar.1 cpio.1 unzip.1 bsdcat.1
LIBADD=	bz2 lzma

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net
# For the processor's AES: bytes are read with instructions that can start anywhere,
# and don't warn of what's in the compiler's own headers.
CFLAGS.cipher.c+=	-Wno-cast-align -Wno-system-headers

.for _l in bsdtar cpio bsdcpio unzip bsdunzip bsdcat
LINKS+=	${BINDIR}/tar ${BINDIR}/${_l}
.endfor
MLINKS=	tar.1 bsdtar.1 cpio.1 bsdcpio.1 unzip.1 bsdunzip.1

.include <bsd.prog.mk>
