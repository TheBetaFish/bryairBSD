#
# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2025 FreeBSD Foundation
#
# This sofware was developed by Cy Schubert <cy@FreeBSD.org>
# under sponsorship from the FreeBSD Foundation.
#

.include <src.opts.mk>

SUBDIR=	crypto krb5 gssapi rpc kdb kadm5clnt kadm5srv apputils krad kadmin_common kprop_util

# SUBDIR_PARALLEL=

.if ${MK_EXTRA_PROGRAMS} == "no"
# A desktop doesn't need these.
.include "${SRCTOP}/usr.bin/bryair/left-out.mk"
.for _cmd in ${OUT_KRB5_LIB}
SUBDIR:=	${SUBDIR:N${_cmd}}
.for _dir in ${SUBDIR:N.WAIT} ${SUBDIR.yes}
.if defined(SUBDIR_DEPEND_${_dir})
SUBDIR_DEPEND_${_dir}:=	${SUBDIR_DEPEND_${_dir}:N${_cmd}}
.endif
.endfor
.endfor
.endif

.include <bsd.subdir.mk>
