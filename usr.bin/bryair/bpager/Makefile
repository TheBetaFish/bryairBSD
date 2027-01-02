# SPDX-License-Identifier: 0BSD
# less, more, and so on. bpager is its name here.

PROG=	less
SRCS=	bpager.c look.c options.c prompt.c term.c text.c
MAN=	less.1
SCRIPTS=	lesspipe.sh
SCRIPTSNAME_lesspipe.sh=	lesspipe.sh
.for _l in bpager more zless bzless xzless lzless zstdless
LINKS+=	${BINDIR}/less ${BINDIR}/${_l}
MLINKS+=	less.1 ${_l}.1
.endfor
MLINKS+=	less.1 lesspipe.sh.1

.include <bsd.prog.mk>
