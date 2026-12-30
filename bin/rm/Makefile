.include <src.opts.mk>

PACKAGE=runtime
PROG=	rm

# toybox has this one.
.if ${MK_TOYBOX} == "no" || defined(RESCUE)
LINKS=	${BINDIR}/rm ${BINDIR}/unlink
MLINKS=	rm.1 unlink.1
.endif

HAS_TESTS=
SUBDIR.${MK_TESTS}+= tests

.include <bsd.prog.mk>
