#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# bryair-install: put bryairBSD on a disk of this computer. It's on the USB stick
# with the installer, and nowhere else. The login screen runs it with arguments:
#
#   bryair-install list		a line for each disk: its name, its size, how much is
#				free for "free" (all in bytes), what it's called and
#				what's on it, with tabs between them
#   bryair-install DISK whole	erase the disk, and use all of it
#   bryair-install DISK free	keep what's on it, and use the biggest free part
#
# While it works, it writes a line for each step: how much is done, from 0 to 100,
# and what it's doing. If it fails, the last line is "!" and why. Without arguments
# it asks, for the text console.

set -u
set -o pipefail
export PATH=/sbin:/bin:/usr/sbin:/usr/bin LC_ALL=C.UTF-8

GB=1000000000
LEAST=$((8 * GB))		# for the system and some room to use it
mine=/var/run/bryair-install	# folder for mounting things
made=				# partitions made in the free part, to undo
disk=
done=no

warn()
{
	printf '! %s\n' "$*"
}

mounted()
{
	mount -p | grep -q "[[:space:]]$mine/$1[[:space:]]"
}

clean()
{
	for dir in esp to from; do
		mounted $dir && umount -f "$mine/$dir"
	done
	# What was there before is as it was, so the new parts go again.
	if [ $done = no ]; then
		for part in $made; do
			gpart delete -i "${part##*p}" "$disk"
		done
	fi
	rmdir "$mine/esp" "$mine/to" "$mine/from" "$mine"
} >/dev/null 2>&1

die()
{
	warn "$*"
	exit 1
}

say()
{
	printf '%s %s\n' "$1" "$2"
}

# try WHAT COMMAND...: if it fails, say what didn't work, and what it said
try()
{
	what=$1
	shift
	said=$("$@" 2>&1) || die "$what didn't work: $(printf %s "$said" |
	    tail -n 1)"
}

uefi()
{
	[ "$(sysctl -n machdep.bootmethod 2>/dev/null)" = UEFI ]
}

# The disk that this system runs from
own_disk()
{
	from=$(mount -p | awk '$2 == "/" { sub("^/dev/", "", $1); print $1 }')
	part=$(glabel status -s | awk -v label="$from" '$1 == label { print $3 }')
	printf %s "${part:-$from}" | sed 's/[ps][0-9]*$//'
}

# The biggest free part of a disk: where it starts, and its size in sectors
free_part()
{
	gpart show "$1" 2>/dev/null | awk '
	    $1 == "=>" { good = $5 == "GPT" && !/CORRUPT/ }
	    good && $3 == "-" && $4 == "free" && $2 > size { start = $1; size = $2 }
	    END { print start + 0, size + 0 }'
}

esp_of()
{
	gpart show -p "$1" 2>/dev/null | awk '$4 == "efi" { print $3; exit }'
}

# What's on a disk, in words, or nothing if it's empty. When in doubt, it's not.
contents()
{
	if ! table=$(gpart show "$1" 2>/dev/null); then
		# Without partitions, there can still be something on all of it.
		used=$(dd if="/dev/$1" bs=1m count=4 2>/dev/null | tr -d '\0' |
		    head -c 1 | wc -c) && [ "$used" -eq 0 ] || echo "something"
		return
	fi
	printf '%s\n' "$table" | awk '
	    function has(what) {
		if (!(what in seen)) {
			seen[what] = 1
			text = text (n++ ? "," : "") what
		}
	    }
	    $1 == "=>" || $3 == "-" || NF == 0 { next }
	    { other = 1 }
	    $4 ~ /^ms-(basic-data|reserved|recovery|ldm)|^ntfs/ { has("Windows") }
	    $4 ~ /^linux/ { has("Linux") }
	    # The types of root, /usr, /home, /srv, /var and /boot on newer ones
	    $4 ~ /^!(4f68bce3|8484680c|933ac7e1|3b8f8425|4d21b016|bc13c2ff)-/ {
		has("Linux") }
	    $4 ~ /^apple/ { has("macOS") }
	    $4 ~ /^freebsd-(ufs|zfs)|^freebsd$/ { has("BSD") }
	    END {
		if (n == 0 && other)
			text = "something"
		sub(/,[^,]*$/, " and&", text)
		sub(/ and,/, " and ", text)
		gsub(/,/, ", ", text)
		print text
	    }' || echo "something"
}

list()
{
	own=$(own_disk)
	for name in $(sysctl -n kern.disks | tr ' ' '\n' | sort); do
		case $name in
		cd[0-9]*|md[0-9]*|fd[0-9]*|"$own") continue ;;
		esac
		# A card reader without a card has no size.
		about=$(diskinfo "$name" 2>/dev/null) || continue
		set -- $about
		sector=$2 size=$3
		[ "$size" -ge $LEAST ] || continue
		label=$(diskinfo -v "$name" 2>/dev/null |
		    sed -n 's/^[[:space:]]*\(.*[^[:space:]]\)[[:space:]]*# Disk descr\.$/\1/p' |
		    tr '\t' ' ')
		free=0
		if uefi && [ -n "$(esp_of "$name")" ]; then
			set -- $(free_part "$name")
			free=$(($2 * sector))
			[ $free -ge $LEAST ] || free=0
		fi
		printf '%s\t%s\t%s\t%s\t%s\n' "$name" "$size" "$free" \
		    "${label:-$name}" "$(contents "$name")"
	done
}

# add TYPE LABEL ARGUMENT...: make a partition, whose name is then in $part
add()
{
	type=$1 label=$2
	shift 2
	try "Making a partition" gpart add -t "$type" -l "$label" "$@" "$disk"
	part=${said%% *}
	[ -c "/dev/$part" ] || die "Making a partition didn't work: $said"
	made="$made $part"
}

copy()
{
	total=$(df -k / | awk 'NR == 2 { print $3 }')
	(tar -cf - -C "$mine/from" . | tar -xpf - -C "$mine/to") \
	    2>"$mine.log" &
	pid=$!
	while kill -0 $pid 2>/dev/null; do
		now=$(df -k "$mine/to" | awk 'NR == 2 { print $3 }')
		now=$((now * 80 / total))
		say $((10 + (now < 80 ? now : 80))) "Copying the system"
		sleep 1
	done
	wait $pid
	worked=$?
	# The kernel lets go of a disk that has errors.
	mounted to || die "The disk stopped working in the middle of it. It may" \
	    "be broken."
	[ $worked = 0 ] || die "Copying didn't work: $(head -n 1 "$mine.log")"
	rm -f "$mine.log"
}

install()
{
	disk=$1 how=$2
	list | cut -f 1 | grep -qx -- "$disk" || die "$disk can't be used"
	set -- $(diskinfo "$disk")
	sector=$2 size=$3
	id=$(od -An -N 4 -t x4 /dev/urandom | tr -d ' ')
	root=bryair-$id swap=swap-$id
	mkdir -p "$mine/from" "$mine/to" "$mine/esp"
	trap clean EXIT
	trap 'exit 1' INT TERM HUP

	say 1 "Dividing the disk"
	if [ "$how" = whole ]; then
		if gpart show "$disk" >/dev/null 2>&1; then
			try "Erasing the disk" gpart destroy -F "$disk"
		fi
		# What other systems left at both ends could confuse later ones.
		try "Erasing the disk" dd if=/dev/zero of="/dev/$disk" bs=1m count=2
		try "Erasing the disk" dd if=/dev/zero of="/dev/$disk" bs=1m \
		    count=1 oseek=$((size / 1048576 - 1))
		try "Dividing the disk" gpart create -s gpt "$disk"
		room=$size
	else
		set -- $(free_part "$disk")
		start=$1 room=$(($2 * sector))
		[ "$room" -ge $LEAST ] || die "There isn't enough free space."
	fi
	# As much as there is memory, but not too much of the disk
	swap_mb=$(($(sysctl -n hw.physmem) / 1048576 + 128))
	most=$((room / 1048576 / 10))
	[ $swap_mb -le $most ] || swap_mb=$most
	[ $swap_mb -le 8192 ] || swap_mb=8192

	if [ "$how" = whole ]; then
		add freebsd-boot "boot-$id" -a 4k -s 1m
		try "Writing the boot loader" gpart bootcode -b /boot/boot.mbr \
		    -p /boot/boot.bin -i "${part##*p}" "$disk"
		add efi "efi-$id" -a 1m -s 260m
		esp=$part
		add freebsd-swap "$swap" -a 1m -s ${swap_mb}m
		add freebsd-ufs "$root" -a 1m
	else
		esp=$(esp_of "$disk")
		# Whole megabytes, with sectors as the unit
		mb=$((1048576 / sector))
		end=$(((start + room / sector) / mb * mb))
		start=$(((start + mb - 1) / mb * mb))
		add freebsd-swap "$swap" -b $start -s $((swap_mb * mb))
		start=$((start + swap_mb * mb))
		add freebsd-ufs "$root" -b $start -s $((end - start))
	fi
	root_part=$part

	say 5 "Making the file system"
	if [ "$how" = whole ]; then
		try "Making the file system" newfs_msdos -F 32 -c 1 -L EFISYS \
		    "/dev/$esp"
	fi
	try "Making the file system" newfs -U -j -L "b$id" "/dev/$root_part"
	try "Opening the file system" mount -o async,noatime "/dev/$root_part" \
	    "$mine/to"
	# Only what's on the stick itself, without what was changed since it started
	try "Reading the stick" mount_nullfs -o ro / "$mine/from"
	copy

	say 91 "Setting it up"
	(
		set -e
		cd "$mine/to"
		rm -f etc/rc.d/bryair_live etc/rc.conf.d/root etc/rc.conf.d/random \
		    boot/loader.conf.d/live.conf usr/sbin/bryair-install
		{
			printf '/dev/gpt/%s\t/\tufs\trw,noatime\t1\t1\n' "$root"
			printf '/dev/gpt/%s\tnone\tswap\tsw\t0\t0\n' "$swap"
		} >etc/fstab
	) >"$mine.log" 2>&1 ||
	    die "Setting it up didn't work: $(tail -n 1 "$mine.log")"

	say 93 "Adding the boot loader"
	try "Opening the EFI partition" mount -t msdosfs "/dev/$esp" "$mine/esp"
	if [ "$how" = whole ]; then
		folder=BOOT file=BOOTX64.EFI
	else
		folder=bryairBSD file=boot.efi
	fi
	try "Adding the boot loader" mkdir -p "$mine/esp/EFI/$folder"
	try "Adding the boot loader" cp /boot/boot.efi "$mine/esp/EFI/$folder/$file"
	if uefi; then
		# A new disk is found without this. Next to other systems, this
		# is the only way to it.
		said=$(efibootmgr -c -a -L bryairBSD -l \
		    "$mine/esp/EFI/$folder/$file" 2>&1) || [ "$how" = whole ] ||
		    die "The firmware doesn't take the boot loader: $said"
	fi

	say 96 "Writing it all to the disk"
	try "Writing to the disk" umount "$mine/esp"
	try "Writing to the disk" umount "$mine/to"
	try "Checking the disk" fsck_ffs -fn "/dev/$root_part"
	done=yes
	say 100 "Done"
}

ask()
{
	disks=$(list)
	[ -n "$disks" ] || die "There is no disk here that's big enough."
	echo "Where should bryairBSD go?"
	echo
	printf '%s\n' "$disks" | awk -F '\t' '{
		printf "  %s: %s, %d GB", $1, $4, $2 / 1000000000
		if ($5 != "") printf ", with %s on it", $5
		if ($3 > 0) printf ", %d GB free", $3 / 1000000000
		print ""
	}'
	echo
	printf 'The name of the disk: '
	read -r name || exit 1
	line=$(printf '%s\n' "$disks" | awk -F '\t' -v name="$name" '$1 == name')
	[ -n "$line" ] || die "There is no such disk."
	how=whole
	if [ "$(printf %s "$line" | cut -f 3)" -gt 0 ]; then
		printf 'Keep what is on it, and use only the free space? (yes/no) '
		read -r answer || exit 1
		case $answer in
		y|yes) how=free ;;
		esac
	fi
	if [ $how = whole ]; then
		printf 'EVERYTHING ON %s WILL BE GONE. To go on, type "erase": ' \
		    "$name"
		read -r answer || exit 1
		[ "$answer" = erase ] || die "Nothing was changed."
	fi
	install "$name" $how
}

[ "$(id -u)" = 0 ] || die "This has to run as root."
mount -p | grep -q "^/dev/gpt/bryair-live[[:space:]]*/[[:space:]]" ||
    die "This is only for the USB stick."
case $#,${2-} in
0,) ask ;;
1,) [ "$1" = list ] || die "It's \"list\", or a disk and \"whole\" or \"free\"."
    list ;;
2,whole|2,free) install "$1" "$2" ;;
*) die "It's \"list\", or a disk and \"whole\" or \"free\"." ;;
esac
