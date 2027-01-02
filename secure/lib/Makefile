.include <src.opts.mk>

# libpkgecc is for FreeBSD's pkg, and usr.bin/bryair has one that needs no library.
SUBDIR=
.if ${MK_BRYAIR_UTILS} == "no"
SUBDIR+=libpkgecc
.endif
.if ${MK_OPENSSL} != "no"
SUBDIR+=libcrypto libssl
.endif
.if ${MK_OPENSSH} != "no"
SUBDIR+=libssh
.endif

SUBDIR.${MK_TESTS}+= tests

.include <bsd.subdir.mk>
