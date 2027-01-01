#!/bin/sh
# SPDX-License-Identifier: 0BSD
# USB sticks and the like: says which there are, and opens and ejects them.
#
#     disks changed		devd runs this when a disk comes or goes
#     disks mount PART USER	opens it at /media/NAME for that user
#     disks eject DISK		after this it can be taken out
#     disks logout		ejects all, for the next user
#
# What there is to open is in /var/run/bryair/disks, a line for each, with tabs
# in between: the partition, its disk, its kind, the size in bytes, its name, and
# where it's open. That's empty if it isn't, and "!" and the reason if it can't be.
#
# Disks that the system itself uses aren't shown, nor are those that are built in.
PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH
RUN=/var/run/bryair
tab='	'
mkdir -p -m 755 "$RUN/said" "$RUN/gone"

# Only names of disks, as this ends up in paths.
good() {
	case $1 in
	da[0-9]* | mmcsd[0-9]* | cd[0-9]*) ;;
	*) return 1 ;;
	esac
	case $1 in
	*[!a-zA-Z0-9.]*) return 1 ;;
	esac
	[ -c "/dev/$1" ]
}

disk_of() {
	expr "$1" : '\([a-z]*[0-9]*\)'
}

# Where a partition is open, if it's here that it was opened
open_at() {
	mount -p | awk -v d="/dev/$1" '$1 == d { print $2; exit }'
}

# The disks that the system is on, one in each line
used() {
	{
		mount -p | awk '$2 !~ /^\/media\// { print $1 }'
		swapinfo | awk 'NR > 1 { print $1 }'
	} | sed -n 's,^/dev/,,p' | while read -r dev; do
		case $dev in
		*/*) glabel status -s | awk -v n="$dev" '$1 == n { print $3 }' ;;
		*) echo "$dev" ;;
		esac
	done | while read -r dev; do
		disk_of "$dev"
	done | sort -u
}

# Everything of a disk that could have files on it
parts() {
	local all
	all=$(cd /dev && ls -d "$1"[ps][0-9]* 2>/dev/null)
	# "da0s1a" is in "da0s1", which has no files of its own then.
	for part in $all; do
		case "$all" in
		*"$part"[a-h]*) ;;
		*) echo "$part" ;;
		esac
	done
	[ -n "$all" ] || echo "$1"
}

# What a computer starts from isn't for anyone to look at.
boot_part() {
	gpart show -p 2>/dev/null | awk -v p="$1" '
	    { for (i = 1; i < NF; i++) if ($i == p &&
	    $(i + 1) ~ /^(efi|freebsd-boot|bios-boot|ms-reserved|freebsd-swap|linux-swap|apple-boot)$/)
	    found = 1 } END { exit !found }'
}

scan() {
	local taken disk part kind label size at new
	new=$RUN/disks.new
	# What's gone can't be used any more.
	mount -p | while read -r dev at kind; do
		case $at in
		/media/*)
			[ -e "$dev" ] || { umount -f "$at" && rmdir "$at"; } ;;
		esac
	done
	for disk in "$RUN/gone"/* "$RUN/said"/*; do
		[ -e "/dev/${disk##*/}" ] || rm -f "$disk"
	done
	taken=" $(used | tr '\n' ' ')"
	for disk in $(sysctl -n kern.disks | tr ' ' '\n' | sort); do
		good "$disk" || continue
		case "$taken" in *" $disk "*) continue ;; esac
		[ ! -e "$RUN/gone/$disk" ] || continue
		# An empty drive for discs, or cards
		size=$(diskinfo "$disk" 2>/dev/null | awk '{ print $3 }')
		[ "${size:-0}" -gt 0 ] || continue
		for part in $(parts "$disk"); do
			boot_part "$part" && continue
			at=$(open_at "$part")
			label=$(fstyp -l "/dev/$part" 2>/dev/null) || {
				# Nothing that's known is on it.
				[ "$part" = "$disk" ] || continue
				label=unknown
			}
			kind=${label%% *}
			label=${label#"$kind"}
			label=$(echo "${label# }" | tr -d '\000-\037\177' |
			    sed 's/ *$//')
			[ "$label" != "NO NAME" ] || label=
			size=$(diskinfo "$part" | awk '{ print $3 }')
			case $kind in
			msdosfs | ufs | ext2fs | cd9660 | udf) ;;
			*) at="!${kind}" ;;
			esac
			[ -n "$at" ] || at=$(cat "$RUN/said/$part" 2>/dev/null)
			printf '%s\t%s\t%s\t%s\t%s\t%s\n' "$part" "$disk" \
			    "$kind" "$size" "$label" "$at"
		done
	done >"$new"
	chmod 644 "$new"
	cmp -s "$new" "$RUN/disks" && rm -f "$new" || mv -f "$new" "$RUN/disks"
}

# Several events come at once for one stick. One look at the end is enough.
changed() {
	: >"$RUN/again"
	lockf -s -t 0 "$RUN/lock" sh -c '
	    while [ -e "$1/again" ]; do
		rm -f "$1/again"
		sleep 0.5
		"$0" scan
	    done' "$0" "$RUN" || true
}

say() {
	echo "$2" >"$RUN/said/$1"
}

open() {
	local part=$1 user=$2 line kind label uid gid at n id
	good "$part" && id=$(id -u "$user") && [ "$id" -ge 1000 ] || return 1
	line=$(awk -F "$tab" -v p="$part" '$1 == p' "$RUN/disks")
	[ -n "$line" ] && [ -z "$(open_at "$part")" ] || return 1
	rm -f "$RUN/said/$part"
	kind=$(echo "$line" | cut -f 3)
	label=$(echo "$line" | cut -f 5 | tr -c 'A-Za-z0-9._\200-\377\n-' _ |
	    sed 's/^[.-]*//' | cut -b 1-60)
	label=${label:-USB}
	at=/media/$label n=2
	while [ -e "$at" ]; do
		at=/media/$label-$n n=$((n + 1))
	done
	gid=$(id -g "$user")
	mkdir -m 755 "$at" || return 1
	for how in rw ro; do
		case $kind in
		msdosfs)
			mount_msdosfs -o "$how" -o nosuid -u "$id" -g "$gid" \
			    -m 600 -M 700 -L C.UTF-8 "/dev/$part" "$at" ;;
		ufs)
			# It may have been taken out before it was ejected.
			[ "$how" = ro ] || fsck_ufs -p "/dev/$part"
			mount -t ufs -o "$how,nosuid" "/dev/$part" "$at" ;;
		ext2fs)
			kldload -n ext2fs
			mount -t ext2fs -o "$how,nosuid" "/dev/$part" "$at" ;;
		cd9660)
			mount_cd9660 -o nosuid -C UTF-8 "/dev/$part" "$at" ;;
		udf)
			kldload -n udf
			mount_udf -o nosuid -C UTF-8 "/dev/$part" "$at" ;;
		*)
			false ;;
		esac && return 0
	done
	rmdir "$at"
	say "$part" '!broken'
	return 1
}

# Everything that's open of a disk is closed, and then it may go.
eject() {
	local disk=$1 dev at rest bad=0
	good "$disk" && [ "$(disk_of "$disk")" = "$disk" ] || return 1
	case " $(used | tr '\n' ' ')" in *" $disk "*) return 1 ;; esac
	sync
	for part in $(parts "$disk"); do
		rm -f "$RUN/said/$part"
		at=$(open_at "$part")
		[ -n "$at" ] || continue
		if umount "$at"; then
			rmdir "$at"
		else
			bad=1
		fi
	done
	[ "$bad" = 0 ] || return 1
	: >"$RUN/gone/$disk"
	case $disk in
	cd*) cdcontrol -f "$disk" eject ;;
	da*) camcontrol stop "$disk" ;;
	esac
	return 0
}

case $1 in
scan)
	scan ;;
changed)
	changed ;;
mount)
	lockf -s -t 20 "$RUN/work" "$0" mount-now "$2" "$3"
	changed ;;
eject)
	lockf -s -t 20 "$RUN/work" "$0" eject-now "$2"
	bad=$?
	changed
	# It's the same as before, and the desktop should see that.
	[ "$bad" = 0 ] || touch "$RUN/disks"
	exit $bad ;;
logout)
	for disk in $(cut -f 2 "$RUN/disks" 2>/dev/null | sort -u); do
		mount -p | awk -v d="/dev/$disk" 'index($1, d) == 1 &&
		    $2 ~ /^\/media\// { print $2 }' | while read -r at; do
			umount "$at" || umount -f "$at"
			rmdir "$at"
		done
	done
	# The next one who logs in sees them again.
	changed ;;
mount-now)
	open "$2" "$3" ;;
eject-now)
	eject "$2" ;;
*)
	echo "usage: disks changed | mount PART USER | eject DISK | logout" >&2
	exit 2 ;;
esac
