# SPDX-License-Identifier: 0BSD
#
# bryairBSD's own utilities, written from scratch.
# replaced.mk says which ones FreeBSD has too.

SUBDIR=	apply bedit box bpager cat certctl fetch getty hostname id install kill killall login mount passwd pidof \
	pkg ps pw pwd_mkdb root su sysctl update which
.include <src.opts.mk>
.if ${MK_NTP} == "no"
SUBDIR+=	ntpd
.endif

SUBDIR_PARALLEL=

.include <bsd.subdir.mk>
