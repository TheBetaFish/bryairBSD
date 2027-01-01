# SPDX-License-Identifier: 0BSD

PROG=	update
SRCS=	update.c index.c swap.c
MAN=	update.8
BINDIR=	/usr/sbin
LIBADD=	crypto fetch z

# Who may make updates. tools/bryair/release.sh makes this one.
.if exists(${.CURDIR}/bryair.pub)
FILES=	bryair.pub
FILESDIR=	/usr/share/keys/bryair
.endif

.include <bsd.prog.mk>
