# SPDX-License-Identifier: 0BSD
.include <src.opts.mk>

# This is also one of the tools that the build needs: see Makefile.inc1.
PROG=	man
SRCS=	main.c eqn.c find.c gz.c html.c keys.c man7.c mdoc.c paper.c roff.c tbl.c text.c
SRCS+=	base.c inflate.c
MAN=	man.1 mandoc.1 manpath.1 apropos.1 man.conf.5 makewhatis.8
.for _l in apropos makewhatis mandoc manpath whatis
LINKS+=	${BINDIR}/man ${BINDIR}/${_l}
.endfor
MLINKS=	apropos.1 whatis.1

# The languages that pages are written in, by those who made them. Nothing of theirs is in
# the program.
.SUFFIXES: .7
.PATH.7: ${SRCTOP}/contrib/mandoc
MAN+=	eqn.7 man.7 mandoc_char.7 mdoc.7 roff.7 tbl.7

FILESGROUPS=	TRIGGERS
TRIGGERS=	mandoc.ucl
TRIGGERSDIR=	/usr/share/pkg/triggers

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.include <bsd.prog.mk>
