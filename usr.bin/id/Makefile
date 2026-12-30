.include <src.opts.mk>

PACKAGE=	runtime

PROG=	id
# toybox has the others.
.if ${MK_TOYBOX} == "no"
LINKS=	${BINDIR}/id ${BINDIR}/groups \
	${BINDIR}/id ${BINDIR}/whoami
MAN=	id.1 groups.1 whoami.1
.endif

.if ${MK_AUDIT} != "no"
CFLAGS+=	-DUSE_BSM_AUDIT
.endif

.include <bsd.prog.mk>
