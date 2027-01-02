# Makefile for acpi tools
# $Id: Makefile,v 1.1 2000/07/14 18:16:22 iwasaki Exp $

.include <src.opts.mk>

SUBDIR= acpiconf acpidb acpidump einj iasl

.if ${MK_EXTRA_PROGRAMS} == "no"
.include "${SRCTOP}/usr.bin/bryair/left-out.mk"
.for _cmd in ${OUT_ACPI}
SUBDIR:=	${SUBDIR:N${_cmd}}
.endfor
.endif

.include <bsd.subdir.mk>
