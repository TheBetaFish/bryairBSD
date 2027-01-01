.include <src.opts.mk>

PACKAGE=	bsdconfig

.if ${MK_EXTRA_PROGRAMS} == "no"
# sysrc is made of these. Nothing else here is needed.
SUBDIR=	share
.else
SUBDIR=	console \
	datetime \
	diskmgmt \
	docsinstall \
	dot \
	include \
	includes \
	mouse \
	networking \
	packages \
	password \
	security \
	share \
	startup \
	timezone \
	ttys \
	usermgmt

.if ${MK_EXAMPLES} != "no"
SUBDIR+= examples
.endif
.endif

.if ${MK_EXTRA_PROGRAMS} != "no"
FILESDIR=	${LIBEXECDIR}/bsdconfig
FILES=		USAGE

SCRIPTS= bsdconfig

MAN= bsdconfig.8
.endif

HAS_TESTS=
SUBDIR.${MK_TESTS}+=	tests

.include <bsd.prog.mk>
