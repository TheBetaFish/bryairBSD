# SPDX-License-Identifier: 0BSD
#
# toybox: many small commands in one 0BSD program.
#
# It is installed as /usr/bin/toybox, with one link per command in
# /usr/libexec/toybox. That isn't in anybody's PATH, so FreeBSD's own commands
# stay in charge until they are replaced one by one.
#
# generated/ comes from update.sh. The list of commands is in toybox.config.

PACKAGE=	toybox

TOYBOXDIR=	${SRCTOP}/contrib/toybox
LINKDIR=	/usr/libexec/toybox

PROG=	toybox

.include "generated/toys.mk"

LIBSRCS=	args.c commas.c deflate.c dirtree.c elf.c env.c hash.c lib.c \
	llist.c net.c password.c portability.c tty.c utf8.c xwrap.c

# Some commands have the same file name as a library source, so the objects of
# commands get a prefix.
SRCS=	main.c ${LIBSRCS}
.PATH:	${TOYBOXDIR} ${TOYBOXDIR}/lib

.for _src in ${TOYSRCS}
OBJS+=	toy_${_src:T:R}.o
CLEANFILES+=	toy_${_src:T:R}.o
toy_${_src:T:R}.o: ${TOYBOXDIR}/${_src}
	${CC} ${CFLAGS} -c ${.ALLSRC:M*.c} -o ${.TARGET}
.endfor

.for _toy in ${TOYS}
SYMLINKS+=	../../bin/toybox ${LINKDIR}/${_toy}
.endfor

# "generated/..." is looked up here, everything else in contrib. toybox relies on
# char being unsigned and on type punning.
CFLAGS+=	-I${.CURDIR} -I${TOYBOXDIR} -funsigned-char -fno-strict-aliasing
WARNS?=	0

LIBADD=	crypt m

.include <bsd.prog.mk>
