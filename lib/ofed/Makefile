.include <src.opts.mk>

SUBDIR= \
	include \
	libibverbs \
	libibcm \
	libibumad \
	librdmacm \
	libibmad \
	complib \
	libvendor \
	libcxgb4 \
	libmlx4 \
	libmlx5 \
	libbnxtre \
	libirdma \
	libibnetdisc \
	libopensm

.if ${MK_OFED} == "no"
# QEMU and others from packages load these two, even on a computer without
# InfiniBand.
SUBDIR=	include \
	libibverbs \
	librdmacm
.endif

SUBDIR_DEPEND_libibcm= libibverbs
SUBDIR_DEPEND_librdmacm= libibverbs
SUBDIR_DEPEND_libibmad= libibumad
SUBDIR_DEPEND_libvendor= libibumad
SUBDIR_DEPEND_libbnxtre= libibverbs
SUBDIR_DEPEND_libcxgb4= libibverbs
SUBDIR_DEPEND_libmlx4= libibverbs
SUBDIR_DEPEND_libmlx5= libibverbs
SUBDIR_DEPEND_libirdma= libibverbs
SUBDIR_DEPEND_libibnetdisc= libibmad libibumad complib

SUBDIR_PARALLEL=

.include <bsd.subdir.mk>

