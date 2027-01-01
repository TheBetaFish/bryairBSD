# SPDX-License-Identifier: 0BSD

# "install" itself is something that make does.
PROG=	apps
PROGNAME= install
SRCS=	install.c
MAN=	install.1
LINKS=	${BINDIR}/install ${BINDIR}/uninstall
MLINKS=	install.1 uninstall.1

FILES=		pkg.sh openssl.sh
FILESNAME_pkg.sh=	pkg
FILESNAME_openssl.sh=	openssl
FILESDIR_openssl.sh=	/usr/libexec/bryair
FILESDIR=	/usr/libexec/bryair/sources
FILESMODE=	755

.include <bsd.prog.mk>
