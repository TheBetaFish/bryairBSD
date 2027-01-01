.include <src.opts.mk>

SUBDIR=	src .WAIT \
	wpa_supplicant \
	wpa_cli \
	wpa_passphrase \
	hostapd \
	hostapd_cli

SUBDIR_PARALLEL=

.if ${MK_EXTRA_PROGRAMS} == "no"
# A desktop doesn't need these.
.include "${SRCTOP}/usr.bin/bryair/left-out.mk"
.for _cmd in ${OUT_WPA}
SUBDIR:=	${SUBDIR:N${_cmd}}
.endfor
.endif

.include <bsd.subdir.mk>
