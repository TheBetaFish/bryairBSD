# SPDX-License-Identifier: 0BSD

PROG=	sysctl
SRCS=	sysctl.c
BINDIR=	/sbin
MAN=	sysctl.8
LIBADD=	jail

# The settings themselves are the same as FreeBSD's.
.PATH:	${SRCTOP}/sbin/sysctl
CONFS=	sysctl.conf

.include <bsd.prog.mk>
