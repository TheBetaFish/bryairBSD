# SPDX-License-Identifier: 0BSD
.include <src.opts.mk>
.include <src.tools.mk>

PROG=	login
SRCS=	login.c access.c accounts.c people.c password.c hash.c user.c

.PATH:	${.CURDIR:H}/net
CFLAGS+=	-I${.CURDIR:H}/net

.if ${MK_SETUID_LOGIN} != "no"
BINOWN=	root
BINMODE=4555
.endif

# The settings are the same as FreeBSD's.
.PATH:	${SRCTOP}/usr.bin/login
CONFS=	fbtab login.conf motd.template login.access

.include <bsd.endian.mk>
afterinstallconfig:
	${CAP_MKDB_CMD} ${CAP_MKDB_ENDIAN} ${DESTDIR}/etc/login.conf
.if defined(NO_ROOT) && defined(METALOG)
	echo ".${DISTBASE}/etc/login.conf.db type=file mode=0644 uname=root gname=wheel" | \
		cat -l >> ${METALOG}
.endif

.include <bsd.prog.mk>
