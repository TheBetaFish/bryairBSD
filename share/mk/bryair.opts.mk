# SPDX-License-Identifier: 0BSD
#
# The parts of FreeBSD that bryairBSD doesn't build, as a desktop doesn't need
# them. src.opts.mk and kern.opts.mk read this. Each of them can still be built:
# WITH_NAME=yes brings one back. What has no option of its own is in
# usr.bin/bryair/left-out.mk.

LEFT_OUT_OPTIONS=

# Servers, and what only makes sense with them
LEFT_OUT_OPTIONS+= \
	AUTHPF \
	BLACKLIST \
	BLOCKLIST \
	BOOTPARAMD \
	BOOTPD \
	BSNMP \
	FINGER \
	HAST \
	INETD \
	ISCSI \
	LPR \
	NS_CACHING \
	NUAGEINIT \
	PKGSERVE \
	RADIUS_SUPPORT \
	RBOOTD \
	ROUTED \
	TALK \
	TCP_WRAPPERS \
	TELNET \
	TFTP \
	UNBOUND

# Mail from the system to its users. Nobody reads that on a desktop, and an app
# sends its mail on its own.
LEFT_OUT_OPTIONS+= \
	DMAGENT \
	MAIL \
	MAILWRAPPER \
	SENDMAIL

# File systems and virtual machines
LEFT_OUT_OPTIONS+= \
	AUTOFS \
	BHYVE \
	CCD \
	CDDL \
	DTRACE \
	HYPERV \
	JAIL \
	QUOTAS \
	ZFS

# Hardware that a desktop doesn't have
LEFT_OUT_OPTIONS+= \
	APM \
	CXGBETOOL \
	FLOPPY \
	GPIO \
	MLX5TOOL \
	OFED

# One firewall is enough, and that is pf.
LEFT_OUT_OPTIONS+= \
	IPFILTER \
	IPFW

# bryairBSD has its own: bryair-install, update, and bedit
LEFT_OUT_OPTIONS+= \
	BSDINSTALL \
	EE \
	FREEBSD_UPDATE \
	VI

# For building FreeBSD's programs. Apps come as packages, and gmake and ninja are some too.
LEFT_OUT_OPTIONS+= \
	MAKE

# The system has its own crypto: usr.bin/bryair/net and lib/libbryaircrypto. Apps that
# need OpenSSL get it as a package, as they get everything else.
LEFT_OUT_OPTIONS+= \
	OPENSSL \
	OPENSSL_KTLS

# KERBEROS, for logging in at a company's server, is off in bsd.opts.mk. Apps that can do that
# get its libraries the same way.

# The clock is kept right by usr.bin/bryair/ntpd.
LEFT_OUT_OPTIONS+= \
	NTP

# Everything else
LEFT_OUT_OPTIONS+= \
	ACCT \
	AT \
	AUDIT \
	CALENDAR \
	DICT \
	EXAMPLES \
	FTP \
	GAMES \
	GOOGLETEST \
	LDNS \
	LDNS_UTILS \
	LOCATE \
	PKGCONF \
	PMC \
	PPP \
	RESCUE \
	SHAREDOCS \
	STATS \
	SYSCONS \
	TCSH

.for _opt in ${LEFT_OUT_OPTIONS}
.if !empty(__DEFAULT_YES_OPTIONS:M${_opt})
__DEFAULT_YES_OPTIONS:=	${__DEFAULT_YES_OPTIONS:N${_opt}}
__DEFAULT_NO_OPTIONS+=	${_opt}
.endif
.endfor
