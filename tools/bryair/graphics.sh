#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# graphics: the drivers for graphics cards. They are add-ons, under licenses of
# their own, and come from FreeBSD's packages. The desktop runs this as root.
#
#   graphics look    say which card there is, and how it's doing
#   graphics on      get what the card needs, and use it from the next start on
#   graphics off     don't use it any more
#
# A driver that crashes would do so at every start. So the first start with a new
# one is a try, and has worked when someone logs in, since they could see where. If
# that didn't happen, the next start goes without the driver. These are for that, and
# /etc/rc.d/graphics and the desktop run them:
#
#   graphics start | stop | worked | updated
#
# $TRY has where this is: "new", "trying", "failed", "good", or "again" for one that
# was good and hasn't been seen to work since this start.

PATH=/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/sbin:/usr/local/bin
SOURCE=/usr/libexec/bryair/sources/pkg
TRY=/var/db/graphics

# Each card that has a driver: "maker number name", like "0x1002 0x67df Radeon"
cards()
{
	pciconf -lv | awk '
	/^[^ \t]/ {
		if (is) print maker, number, name
		is = 0
		maker = number = name = ""
		for (i = 2; i <= NF; i++) {
			split($i, part, "=")
			if (part[1] == "class" && part[2] ~ /^0x03/) is = 1
			if (part[1] == "vendor") maker = part[2]
			if (part[1] == "device") number = part[2]
		}
		next
	}
	is && $1 == "device" {
		name = $0
		sub(/^[^\047]*\047/, "", name)
		sub(/\047[^\047]*$/, "", name)
	}
	END { if (is) print maker, number, name }' |
	    grep -E '^0x(8086|1002|10de) '
}

maker()
{
	case $1 in
	0x8086) echo Intel ;;
	0x1002) echo AMD ;;
	0x10de) echo NVIDIA ;;
	esac
}

# AMD's cards have two drivers. The numbers of the older ones, up to 2012, are in
# these ranges.
driver()
{
	case $1 in
	0x8086) echo i915kms ;;
	0x10de) echo nvidia-drm ;;
	0x1002)
		case $2 in
		0x[345]???|0x7[1289]??|0x9[4569]??|0x980?|0x67[0-7]?|\
		0x68[89a-f]?) echo radeonkms ;;
		*) echo amdgpu ;;
		esac ;;
	esac
}

look()
{
	list=$(cards)
	if [ -z "$list" ]; then
		echo "state=none"
		return
	fi
	echo "$list" | {
		read -r who _ name
		echo "name=$(maker "$who") $name"
	}
	if [ -e /dev/dri/card0 ]; then
		echo "state=works"
	elif [ -n "$(sysrc -n graphics_driver 2>/dev/null)" ]; then
		if [ "$(cat $TRY 2>/dev/null)" = new ]; then
			echo "state=restart"
		else
			echo "state=failed"
		fi
	else
		echo "state=missing"
	fi
}

on()
{
	list=$(cards)
	[ -n "$list" ] || { echo "graphics: no card needs a driver"; return 1; }
	$SOURCE ready || return 1
	want="mesa-dri"
	if echo "$list" | grep -qv '^0x10de'; then
		# drm-kmod stands for the drivers that fit this system, and for
		# the firmware of every card there is. Most need only theirs.
		firmware=$(fwget -n -q pci | tr ' ' '\n' | grep '^gpu-firmware')
		drivers=$(pkg rquery -U -r FreeBSD-ports %dn drm-kmod |
		    grep '^drm-')
		if [ -n "$drivers" ] && [ -n "$firmware" ]; then
			want="$want $drivers $firmware"
		else
			want="$want drm-kmod"
		fi
	fi
	echo "$list" | grep -q '^0x10de' && want="$want nvidia-drm-kmod"
	# shellcheck disable=SC2086
	$SOURCE add $want || return 1
	drivers=$(echo "$list" | while read -r who number _; do
	    driver "$who" "$number"; done |
	    sort -u | tr '\n' ' ')
	case $drivers in
	*nvidia*) grep -qs nvidiadrm /boot/loader.conf ||
		echo 'hw.nvidiadrm.modeset="1"' >>/boot/loader.conf ;;
	esac
	sysrc graphics_driver="${drivers% }"
	now new
}

off()
{
	sysrc -x graphics_driver 2>/dev/null
	rm -f $TRY
}

# It has to be on the disk before anything can go wrong.
now()
{
	echo "$1" >$TRY && fsync $TRY
}

start()
{
	drivers=$(sysrc -n graphics_driver 2>/dev/null)
	[ -n "$drivers" ] && [ -z "$(kenv -q kld_disable)" ] || return 0
	case $(cat $TRY 2>/dev/null) in
	new|again) now trying ;;	# "again": the computer went off. Once more
	good) now again ;;
	*)
		now failed
		echo "The graphics card's driver didn't work the last time." \
		    "Going on without it."
		return ;;
	esac
	for one in $drivers; do
		kldload -n "$one"
	done
	# Without a card there, it's no use the next time either.
	[ -e /dev/dri/card0 ] || now failed
}

stop()
{
	[ "$(cat $TRY 2>/dev/null)" != again ] || now good
}

worked()
{
	case $(cat $TRY 2>/dev/null) in
	trying|again) now good ;;
	esac
}

# There's another kernel now, and a driver can need a newer one for that.
updated()
{
	[ ! -e $TRY ] || now new
}

[ "$(id -u)" = 0 ] || { echo "graphics: only root can do this" >&2; exit 1; }
case $1 in
look|start|stop|worked|updated) "$1" ;;
on|off)
	echo "== $(date) graphics $1"
	"$1" ;;
*)	echo "usage: graphics look | on | off" >&2
	exit 2 ;;
esac
