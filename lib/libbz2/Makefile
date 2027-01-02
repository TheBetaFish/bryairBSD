# SPDX-License-Identifier: 0BSD
# bryairBSD's own: the same functions as the library of that name from elsewhere.

PACKAGE=	bzip2
LIB_PACKAGE=

LIB=		bz2
SHLIB_MAJOR=	4
SRCS=		common.c compress.c decompress.c file.c sort.c
INCS=		bzlib.h
WARNS?=		6

bzip2.pc: bzip2.pc.in
	sed -e 's,@prefix@,/usr,g ; \
		s,@exec_prefix@,$${prefix},g ; \
		s,@libdir@,${LIBDIR},g ; \
		s,@sharedlibdir@,${SHLIBDIR},g ; \
		s,@includedir@,${INCLUDEDIR},g ; \
		s,@VERSION@,1.0.8,g ;' \
		${.ALLSRC} > ${.TARGET}

PCFILES=	bzip2.pc

.include <bsd.lib.mk>
