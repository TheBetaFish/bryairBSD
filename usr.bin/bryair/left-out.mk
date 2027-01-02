# SPDX-License-Identifier: 0BSD
#
# Programs and libraries of FreeBSD that bryairBSD doesn't build, and that have
# no option of their own. Those that have one are in share/mk/bryair.opts.mk.
# WITH_EXTRA_PROGRAMS=yes builds all of these.
#
# Before a library goes in here, look if programs in packages load it.

# domainname is for NIS, and chio for tape robots.
OUT_BIN=	chio domainname

# A log of packets for tcpdump, which can look at pflog0 itself,
# repairing a file system by hand, backups onto tape, disks over the network,
# tunnels, IPsec, and network switches
OUT_SBIN=	clri comcontrol decryptcore dump etherswitchcfg ffsinfo fsdb \
		fsirand ggate mknod nfsiod nos-tun pfilctl pflowctl \
		pflogd recoverdisk restore setkey umbctl

# Who uses which computer in the building, NIS, NFS servers, and Windows 2000
OUT_USRBIN=	rpcinfo rup ruptime rusers rwall rwho showmount nfsstat \
		ypcat ypmatch ypwhich smbutil
# Modems and tape
OUT_USRBIN+=	chat tip mt tcopy
# For writing programs. Compilers come from packages, with their own of these.
OUT_USRBIN+=	addr2line ar brandelf c89 c99 ctags cxxfilt dtc elfcopy elfctl \
		elfdump etdump file2c gprof indent lex lorder mkdep mkstr nm \
		readelf rpcgen size unifdef xstr yacc
# For building FreeBSD
OUT_USRBIN+=	mkcsmapper mkesdb mkimg mkuzip vtfontcvt
# Others
OUT_USRBIN+=	banner bsddialog bsdiff ctlstat enigma ktrdump leave lock mdo \
		ministat

# NFS, NIS and RPC servers. mount_nfs is still there.
OUT_USRSBIN=	gssd mountd nfscbd nfsd nfsdtop nfsdumpstate nfsrevoke \
		nfsuserd pnfsdscopymr pnfsdsfile pnfsdskill rpc.lockd \
		rpc.statd rpc.tlsclntd rpc.tlsservd \
		rpc.yppasswdd rpc.ypupdated rpc.ypxfrd rpcbind rwhod spray \
		clear_locks yp_mkdb ypbind ypldap yppoll yppush ypserv ypset
# Routers and network tests
OUT_USRSBIN+=	flowctl ftp-proxy ifmcstat mld6query mtest ndp-proxy nghook \
		rarpd rip6query route6d rrenumd rtadvctl rtadvd tcpdrop \
		tcpdump tcpsso valectl
# Disks that are shared over the network, RAID cards, tape, and floppies
OUT_USRSBIN+=	camdd ctladm ctld mfiutil mlxcontrol mpsutil mptutil mrsasutil \
		rmt sesutil zonectl
# Hardware by hand
OUT_USRSBIN+=	boot0cfg cdcontrol dumpcis fwcontrol i2c iovctl lptcontrol \
		memcontrol mptable smbmsg spi spkrtest watchdogd
# Labels on files for MAC policies
OUT_USRSBIN+=	extattrctl getfmac getpmac setfmac setpmac ugidfw
# For building FreeBSD
OUT_USRSBIN+=	btxld config crunch etcupdate makefs zic
# Menus that the settings of the desktop have, and the programs for them
OUT_USRSBIN+=	kbdmap tzsetup
# Others
OUT_USRSBIN+=	binmiscctl boottrace ckdist dconschat fifolog \
		mount_smbfs prometheus_sysctl_exporter quot snapinfo trim watch

OUT_LIBEXEC=	flua mknetid pppoed revnetgroup rpc.rquotad rpc.rstatd \
		rpc.rusersd rpc.rwalld rpc.sprayd tftp-proxy ypxfr

# Only what's left out above uses these.
OUT_LIB=	lib9p libbegemot libbsddialog libdevdctl libevent1 libmt \
		libpjdlog libproc librtld_db libsmb libsqlite3 libtacplus \
		libugidfw libvgl libyaml nss_tacplus

# Our own tar reads and writes archives by itself. Apps that load libarchive get it with
# them: see install/libs.sh. lessecho was for FreeBSD's less.
OUT_LIB+=	libarchive
OUT_USRBIN+=	lessecho
# wpa_supplicant was the last to use this one, and has a part of our own for it. Apps that do
# get it too.
OUT_LIB+=	libpcap

# Kerberos servers and their tools. WITH_KERBEROS=yes alone only builds the libraries.
OUT_KRB5=	libexec plugins usr.bin usr.sbin
OUT_KRB5_UTIL=	ss verto
OUT_KRB5_LIB=	apputils kadm5clnt kadm5srv kadmin_common kdb kprop_util krad \
		rpc

# For writing the programs that a computer's ACPI tables have in them, and for running
# these without the computer. Both are the whole of ACPICA once more, which is in the
# kernel too. "install acpica-tools" has them.
OUT_ACPI=	acpidb iasl

# Sharing this computer's own Wi-Fi
OUT_WPA=	hostapd hostapd_cli

# Internet through a phone, with ppp
OUT_BLUETOOTH=	rfcomm_pppd

# The scripts in /etc/rc.d that start programs from above, and groups of them
OUT_RC=		cfumass ftp-proxy iovctl ipsec lockd mountd msgs nfscbd nfsd \
		nfsuserd pflog quota rarpd rfcomm_pppd_server rpcbind rtadvd statd \
		ugidfw virecover watchdogd
OUT_RC_GROUPS=	CTL GGATED GSSD HOSTAPD KRB5 KTLS NIS PPPOED RCMDS RIP

# These look after programs from above, every night.
OUT_PERIODIC=	140.clean-rwho 210.backup-aliases 410.status-mfi
