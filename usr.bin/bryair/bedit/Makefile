# SPDX-License-Identifier: 0BSD

PROG=	bedit
SRCS=	bedit.c term.c
# For what starts vi when it wants an editor. Those who know vi's keys get a real one with
# "install vim", or nvi2 for the one that FreeBSD has.
LINKS=	${BINDIR}/bedit ${BINDIR}/vi ${BINDIR}/bedit ${BINDIR}/view
MLINKS=	bedit.1 vi.1 bedit.1 view.1

.include <bsd.prog.mk>
