# SPDX-License-Identifier: 0BSD
#
# toybox: many small commands in one 0BSD program.
#
# It is installed as /usr/bin/toybox, with one link per command in
# /usr/libexec/toybox, which isn't in anybody's PATH. The commands in replaced.mk
# take the place of FreeBSD's.
#
# generated/ comes from update.sh. The list of commands is in toybox.config.

PACKAGE=	toybox

TOYBOXDIR=	${SRCTOP}/contrib/toybox
LINKDIR=	/usr/libexec/toybox

PROG=	toybox

.include "replaced.mk"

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

# Those that replace FreeBSD's are hard links: with a symbolic link, ps(1) and
# others would call all of them toybox. /bin has a copy of its own, as /usr can be
# on another disk, which may not be there yet when these are needed.
SCRIPTS=	toybox
SCRIPTSDIR=	/bin
.for _cmd in ${REPLACED_BIN}
LINKS+=	/bin/toybox /bin/${_cmd}
.endfor
.for _cmd in ${REPLACED_USRBIN}
LINKS+=	${BINDIR}/toybox ${BINDIR}/${_cmd}
.endfor
.PATH:	${.CURDIR}/man
MAN=	toybox.1 ${REPLACED_BIN:=.1} ${REPLACED_USRBIN:=.1}

# "generated/..." is looked up here, everything else in contrib. toybox relies on
# char being unsigned and on type punning.
CFLAGS+=	-I${.CURDIR} -I${TOYBOXDIR} -funsigned-char -fno-strict-aliasing
WARNS?=	0

LIBADD=	crypt m

.include <bsd.prog.mk>
