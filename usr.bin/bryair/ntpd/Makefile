# SPDX-License-Identifier: 0BSD

PROG=	ntpd
SRCS=	ntpd.c keep.c message.c system.c
MAN=	ntpd.8 ntp.conf.5
CONFS=	ntp.conf
BINDIR=	/usr/sbin
LIBADD=	m

FILESGROUPS=	FILES RC
RC=		ntpd.rc
RCNAME=		ntpd
RCDIR=		/etc/rc.d
RCMODE=		${BINMODE}

# When there were leap seconds. It comes with the time zones.
FILES=		leap-seconds.list
FILESNAME=	leap-seconds
FILESDIR=	/usr/share/misc
.PATH:		${SRCTOP}/contrib/tzdata

.include <bsd.prog.mk>
