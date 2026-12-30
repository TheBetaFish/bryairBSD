.include <src.opts.mk>

PACKAGE=runtime
PROG=	ln
MAN=	ln.1 symlink.7

# toybox has this one.
.if ${MK_TOYBOX} == "no" || defined(RESCUE)
LINKS=	${BINDIR}/ln ${BINDIR}/link
MLINKS=	ln.1 link.1
.endif

HAS_TESTS=
SUBDIR.${MK_TESTS}+= tests

.include <bsd.prog.mk>
