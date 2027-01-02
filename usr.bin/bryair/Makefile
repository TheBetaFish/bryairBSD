# SPDX-License-Identifier: 0BSD
#
# bryairBSD's own utilities, written from scratch.
# replaced.mk says which ones FreeBSD has too.

SUBDIR=	apply bedit box bpager bzip2 cat certctl fetch getty hostname id install kill killall login man mount passwd \
	pidof \
	pkg ps pw pwd_mkdb root su sysctl tar \
	update which
.include <src.opts.mk>
.if ${MK_NTP} == "no"
SUBDIR+=	ntpd
.endif

SUBDIR_PARALLEL=

.include <bsd.subdir.mk>
