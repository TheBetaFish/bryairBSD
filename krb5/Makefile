.include <src.opts.mk>

SUBDIR=	util .WAIT \
	include .WAIT \
	lib .WAIT\
	plugins libexec usr.bin usr.sbin
# SUBDIR_PARALLEL=

.if ${MK_EXTRA_PROGRAMS} == "no"
# A desktop doesn't need these.
.include "${SRCTOP}/usr.bin/bryair/left-out.mk"
.for _cmd in ${OUT_KRB5}
SUBDIR:=	${SUBDIR:N${_cmd}}
.endfor
.endif

.include <bsd.subdir.mk>
