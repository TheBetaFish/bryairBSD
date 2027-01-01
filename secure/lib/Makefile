.include <src.opts.mk>

SUBDIR= libpkgecc
.if ${MK_OPENSSL} != "no"
SUBDIR+=libcrypto libssl
.endif
.if ${MK_OPENSSH} != "no"
SUBDIR+=libssh
.endif

SUBDIR.${MK_TESTS}+= tests

.include <bsd.subdir.mk>
