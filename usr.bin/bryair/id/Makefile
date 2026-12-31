# SPDX-License-Identifier: 0BSD

.include <src.opts.mk>

PROG=	id
.if ${MK_AUDIT} != "no"
CFLAGS+=	-DAUDIT
.endif
.if ${MK_TOYBOX} == "no"
LINKS=	${BINDIR}/id ${BINDIR}/groups \
	${BINDIR}/id ${BINDIR}/whoami
.endif

.include <bsd.prog.mk>
