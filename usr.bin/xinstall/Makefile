.include <src.opts.mk>

PACKAGE=	runtime

PROG=		xinstall
SRCS=		xinstall.c getid.c
.if ${MK_BRYAIR_UTILS} == "no" || defined(BOOTSTRAPPING)
PROGNAME=	install
MAN=		install.1
.else
# bryairBSD: install(1) gets apps, and hands over to this one to copy files.
PROGNAME=	install-files
BINDIR=		/usr/libexec/bryair
MAN=		install-files.1
CLEANFILES+=	install-files.1

install-files.1: install.1
	sed -e 's/^\.Dt INSTALL 1/.Dt INSTALL-FILES 1/' \
	    -e 's/^\.Nm install$$/.Nm install-files/' ${.ALLSRC} >${.TARGET}
.endif

.PATH:		${SRCTOP}/contrib/mtree
CFLAGS+=	-I${SRCTOP}/contrib/mtree
CFLAGS+=	-I${SRCTOP}/lib/libnetbsd

LIBADD=		md
CFLAGS+=	-DWITH_MD5 -DWITH_RIPEMD160

.ifdef BOOTSTRAPPING
# For the bootstrap we disable copy_file_range()
CFLAGS+=	-DBOOTSTRAP_XINSTALL
.endif

HAS_TESTS=
SUBDIR.${MK_TESTS}+= tests

.include <bsd.prog.mk>
