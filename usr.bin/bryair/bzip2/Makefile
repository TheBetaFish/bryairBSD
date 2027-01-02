# SPDX-License-Identifier: 0BSD
# The library is ours too: see lib/libbz2.

PROG=	bzip2
MAN=	bzip2.1
LIBADD=	bz2
LINKS=	${BINDIR}/bzip2 ${BINDIR}/bunzip2 \
	${BINDIR}/bzip2 ${BINDIR}/bzcat \
	${BINDIR}/bzip2 ${BINDIR}/bzip2recover
MLINKS=	bzip2.1 bunzip2.1 \
	bzip2.1 bzcat.1 \
	bzip2.1 bzip2recover.1

.include <bsd.prog.mk>
