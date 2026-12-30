.include <src.opts.mk>

PACKAGE=	runtime

PROG=	id
LINKS=	${BINDIR}/id ${BINDIR}/groups
MAN=	id.1 groups.1
# toybox has this one.
.if ${MK_TOYBOX} == "no"
LINKS+=	${BINDIR}/id ${BINDIR}/whoami
MAN+=	whoami.1
.endif

.if ${MK_AUDIT} != "no"
CFLAGS+=	-DUSE_BSM_AUDIT
.endif

.include <bsd.prog.mk>
