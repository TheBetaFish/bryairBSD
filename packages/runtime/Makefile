WORLDPACKAGE=	runtime
SUBPACKAGES=	dbg dev man
COMPAT_PKGS=	dbg dev lib

.include <src.opts.mk>
.include <bsd.endian.mk>
PKG_UCLVARS+=	CAP_MKDB_ENDIAN "${CAP_MKDB_ENDIAN}"

PKG_SETS=	minimal minimal-jail
PKG_VITAL.runtime=
.if ${MK_TOYBOX} != "no"
PKG_DEPS.runtime+=	toybox
.endif
.if ${MK_BRYAIR_UTILS} != "no"
PKG_DEPS.runtime+=	bryair-utils
.endif

UCLSRC=		common.ucl
UCLSRC.runtime=	runtime.ucl

.include <bsd.pkg.mk>
