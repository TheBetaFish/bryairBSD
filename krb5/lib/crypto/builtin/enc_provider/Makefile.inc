#
# SPDX-License-Identifier: BSD-2-Clause
#
# Copyright (c) 2025 FreeBSD Foundation
#
# This sofware was developed by Cy Schubert <cy@FreeBSD.org>
# under sponsorship from the FreeBSD Foundation.
#

.PATH: ${KRB5_DIR}/lib/crypto/builtin/enc_provider

# lib/crypto/krb has files with the same names.
.for _f in aes camellia des3 rc4
SRCS+=	builtin_${_f}.c
CLEANFILES+=	builtin_${_f}.c

builtin_${_f}.c: ${KRB5_DIR}/lib/crypto/builtin/enc_provider/${_f}.c
	@cp ${.ALLSRC} ${.TARGET}
.endfor
