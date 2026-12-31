.include <src.opts.mk>

SUBDIR= cat \
	chflags \
	chio \
	chmod \
	cp \
	cpuset \
	date \
	dd \
	df \
	domainname \
	echo \
	ed \
	expr \
	freebsd-version \
	getfacl \
	hostname \
	kenv \
	kill \
	ln \
	ls \
	mkdir \
	mv \
	nproc \
	pax \
	pkill \
	ps \
	pwait \
	pwd \
	realpath \
	rm \
	rmdir \
	setfacl \
	sh \
	sleep \
	stty \
	sync \
	test \
	timeout \
	uuidgen

SUBDIR.${MK_SENDMAIL}+=	rmail
SUBDIR.${MK_TCSH}+=	csh
SUBDIR.${MK_TESTS}+=	tests

.if ${MK_TOYBOX} != "no"
# toybox has these.
.include "${SRCTOP}/usr.bin/toybox/replaced.mk"
.for _cmd in ${REPLACED_BIN}
SUBDIR:=	${SUBDIR:N${_cmd}}
.endfor
.endif

.if ${MK_BRYAIR_UTILS} != "no"
# bryairBSD has its own.
.include "${SRCTOP}/usr.bin/bryair/replaced.mk"
.for _cmd in ${OWN_BIN}
SUBDIR:=	${SUBDIR:N${_cmd}}
.endfor
.endif

.include <bsd.arch.inc.mk>

SUBDIR_PARALLEL=

.include <bsd.subdir.mk>
