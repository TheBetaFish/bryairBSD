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
#   bryair-install parts DISK	what's on it: see parts() for the lines
#   bryair-install DISK plan ITEM...	divide it as these say:
#	clear			delete all partitions
#	del:INDEX		delete this one
#	new:USE:START:SIZE	make one, in bytes, for "root" (the system), "home"
#				(the users' files), "swap", "efi" or "boot"
#	use:home:INDEX		use one that's there, with what is on it, for "home"
#				or "swap"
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
made=				# partitions made on it, to undo
disk=
done=no
planning=no			# changes to its table that aren't on the disk yet
fresh=no			# nothing of what was on the disk stays
esp= boot= root_part= home_part=
new_esp=no new_home=no
swaps=				# their labels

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
	if [ $planning = yes ]; then
		# None of it is on the disk yet. New partitions can have the numbers
		# of old ones that are back now, so those must not be deleted.
		gpart undo "$disk"
	elif [ $done = no ]; then
		# What was there before is as it was, so the new parts go again.
		for part in $made; do
			gpart delete -i "${part##*p}" "$disk"
		done
	fi
	rmdir "$mine/esp" "$mine/to" "$mine/from" "$mine"
	rm -f "$mine.log" "$mine.loader"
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

# As much swap as there is memory, but not too much of the room. In megabytes
swap_size()
{
	mb=$(($(sysctl -n hw.physmem) / 1048576 + 128))
	[ $mb -le $(($1 / 1048576 / 10)) ] || mb=$(($1 / 1048576 / 10))
	[ $mb -le 8192 ] || mb=8192
	echo $mb
}

# What's on a disk, with tabs between these. The first line is
#	disk TABLE FIRMWARE SWAP
# where TABLE is "gpt", "old" for one that can't be changed, or "none", FIRMWARE is
# "uefi" or "bios", and SWAP is a good size for that. Then, for each partition and
# what's free, in the order on the disk, in bytes:
#	part INDEX START SIZE KIND WORDS LABEL
#	free 0 START SIZE
parts()
{
	about=$(diskinfo "$1") || die "$1 can't be read"
	set -- "$1" $about
	name=$1 sector=$3 size=$4
	firmware=bios
	! uefi || firmware=uefi
	table=none
	if shown=$(gpart show "$name" 2>/dev/null); then
		case $shown in
		*CORRUPT*) table=old ;;
		*GPT*) table=gpt ;;
		*) table=old ;;
		esac
	elif [ -n "$(contents "$name")" ]; then
		table=old
	fi
	printf 'disk\t%s\t%s\t%s\n' $table $firmware \
	    $(($(swap_size "$size") * 1048576))
	[ -n "$shown" ] || return 0
	{
		gpart show -l "$name"
		echo ==
		printf '%s\n' "$shown"
	} | awk -v OFS='\t' -v sector="$sector" '
	    function bytes(n) {
		return sprintf("%.0f", n * sector)
	    }
	    function known(k, w) {
		kind = k
		words = w
	    }
	    $1 == "==" { second = 1; next }
	    $1 == "=>" || NF == 0 { next }
	    !second {
		name = $0
		sub(/^ *[0-9]+ +[0-9]+ +[^ ]+ +/, "", name)
		sub(/ +\([^()]*\)$/, "", name)
		sub(/ +\[[a-z,]*\]$/, "", name)
		gsub(/\t/, " ", name)
		label[$1] = name == "(null)" ? "" : name
		next
	    }
	    $3 == "-" { print "free", 0, bytes($1), bytes($2); next }
	    {
		known("other", $4)
		if ($4 == "efi") known("efi", "EFI, for starting")
		else if ($4 == "freebsd-boot") known("boot", "Boot code")
		else if ($4 == "bios-boot") known("other", "Boot code")
		else if ($4 == "freebsd-swap") known("swap", "Swap")
		else if ($4 == "freebsd-ufs" && label[$1] ~ /^bryair/)
			known("ufs", "bryairBSD")
		else if ($4 == "freebsd-ufs" && label[$1] ~ /^home-/)
			known("ufs", "Files")
		else if ($4 == "freebsd-ufs") known("ufs", "BSD")
		else if ($4 ~ /^freebsd/) known("other", "BSD")
		else if ($4 ~ /^ms-recovery/) known("windows", "Windows recovery")
		else if ($4 ~ /^ms-reserved/) known("windows", "Windows, reserved")
		else if ($4 ~ /^(ms-|ntfs)/) known("windows", "Windows")
		else if ($4 == "linux-swap") known("linux", "Linux swap")
		else if ($4 ~ /^linux/ || $4 ~ \
		    /^!(4f68bce3|8484680c|933ac7e1|3b8f8425|4d21b016|bc13c2ff)-/)
			known("linux", "Linux")
		else if ($4 ~ /^apple/) known("mac", "macOS")
		else if ($4 ~ /^!/) known("other", "Something else")
		print "part", $3, bytes($1), bytes($2), kind, words, label[$1]
	    }'
}

# add TYPE LABEL ARGUMENT...: make a partition, whose name is then in $part
add()
{
	type=$1 label=$2
	shift 2
	try "Making a partition" gpart add -t "$type" -l "$label" "$@" "$disk"
	part=${said%% *}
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

# Erase the disk, and begin a new table.
erase()
{
	if gpart show "$disk" >/dev/null 2>&1; then
		try "Erasing the disk" gpart destroy -F "$disk"
	fi
	# What other systems left at both ends could confuse later ones.
	try "Erasing the disk" dd if=/dev/zero of="/dev/$disk" bs=1m count=2
	try "Erasing the disk" dd if=/dev/zero of="/dev/$disk" bs=1m \
	    count=1 oseek=$((size / 1048576 - 1))
	try "Dividing the disk" gpart create -s gpt "$disk"
	fresh=yes
}

divide_whole()
{
	erase
	add freebsd-boot "boot-$id" -a 4k -s 1m
	boot=$part
	add efi "efi-$id" -a 1m -s 260m
	esp=$part new_esp=yes
	add freebsd-swap "swap-$id" -a 1m -s "$(swap_size "$size")m"
	swaps=swap-$id
	add freebsd-ufs "$root" -a 1m
	root_part=$part
}

divide_free()
{
	set -- $(free_part "$disk")
	start=$1 room=$(($2 * sector))
	[ "$room" -ge $LEAST ] || die "There isn't enough free space."
	esp=$(esp_of "$disk")
	# Whole megabytes, with sectors as the unit
	mb=$((1048576 / sector))
	end=$(((start + room / sector) / mb * mb))
	start=$(((start + mb - 1) / mb * mb))
	swap=$(($(swap_size "$room") * mb))
	add freebsd-swap "swap-$id" -b $start -s $swap
	swaps=swap-$id
	start=$((start + swap))
	add freebsd-ufs "$root" -b $start -s $((end - start))
	root_part=$part
}

# type_of INDEX
type_of()
{
	gpart show "$disk" 2>/dev/null | awk -v n="$1" '
	    $1 != "=>" && $3 == n { print $4; exit }'
}

label_of()
{
	parts "$disk" | awk -F '\t' -v n="$1" '
	    $1 == "part" && $2 == n { print $7; exit }'
}

is_number()
{
	case $1 in
	""|*[!0-9]*|????????????????*) return 1 ;;
	esac
}

# Look at all of the plan first, so that a wrong one changes nothing.
plan_check()
{
	roots=0 homes=0 clear=no
	for item in "$@"; do
		case $item in
		clear) clear=yes ;;
		del:*)
			is_number "${item#*:}" && [ -n "$(type_of "${item#*:}")" ] ||
			    die "There is no partition ${item#*:}." ;;
		new:*:*:*)
			long=${item##*:}
			at=${item%:*}
			at=${at##*:}
			is_number "$at" && is_number "$long" && [ "$at" -gt 0 ] &&
			    [ $((at % 1048576)) = 0 ] &&
			    [ "$long" -ge 1048576 ] &&
			    [ $((long % 1048576)) = 0 ] &&
			    [ $((at + long)) -le $((size - sector - 16384)) ] ||
			    die "A partition can't be there: $item"
			case $item in
			new:root:*)
				roots=$((roots + 1))
				[ "$long" -ge $LEAST ] || die "The system" \
				    "needs a partition with 8 GB or more." ;;
			new:home:*) homes=$((homes + 1)) ;;
			new:swap:*|new:efi:*|new:boot:*) ;;
			*) die "This isn't understood: $item" ;;
			esac ;;
		use:home:*)
			homes=$((homes + 1))
			[ "$(type_of "${item##*:}")" = freebsd-ufs ] ||
			    die "Partition ${item##*:} can't be used for files."
			# Is it one, and can it be read? This changes nothing.
			try "Looking at the files that should stay" \
			    mount -r "/dev/${disk}p${item##*:}" "$mine/to"
			try "Looking at the files that should stay" \
			    umount "$mine/to" ;;
		use:swap:*)
			[ "$(type_of "${item##*:}")" = freebsd-swap ] ||
			    die "Partition ${item##*:} can't be used for swap." ;;
		*) die "This isn't understood: $item" ;;
		esac
	done
	[ $roots = 1 ] || die "The system needs one partition."
	[ $homes -le 1 ] || die "There can only be one partition for files."
	case $clear,$* in
	yes,*new:efi:*new:boot:*|yes,*new:boot:*new:efi:*|no,*) ;;
	*) die "An empty disk needs partitions to start from." ;;
	esac
	[ $clear = yes ] || [ "$(parts "$disk" | awk 'NR == 1 { print $2 }')" = \
	    gpt ] || die "This disk's table can't be changed, only cleared."
	# Nothing may be where something else is.
	{
		[ $clear = yes ] || parts "$disk"
		printf 'item\t%s\n' "$@"
	} | awk -F '\t' '
	    $1 == "part" { old[$2] = $3 "\t" $4 }
	    $1 == "item" {
		split($2, a, ":")
		if (a[1] == "del") delete old[a[2]]
		if (a[1] == "new") { at[++n] = a[3]; long[n] = a[4] }
	    }
	    END {
		for (i in old) { split(old[i], a, "\t"); at[++n] = a[1]; long[n] = a[2] }
		for (i = 1; i <= n; i++)
			for (j = 1; j < i; j++)
				if (at[i] + 0 < at[j] + long[j] && at[j] + 0 < at[i] + long[i])
					exit 1
	    }' || die "Two partitions can't be in the same place."
}

divide_plan()
{
	plan_check "$@"
	number=
	[ $clear = no ] || erase
	# None of this is on the disk before the "commit", and if something
	# fails, clean() forgets it.
	planning=yes
	for item in "$@"; do
		[ "$item" != "${item#del:}" ] && [ $clear = no ] || continue
		try "Deleting a partition" gpart delete -f x -i "${item#del:}" \
		    "$disk"
	done
	for item in "$@"; do
		[ "$item" != "${item#new:}" ] || continue
		at=${item%:*}
		at=$((${at##*:} / sector))
		long=$((${item##*:} / sector))
		set_add() { add "$1" "$2" -f x -b $at -s $long; }
		case $item in
		new:root:*)
			set_add freebsd-ufs "$root"
			root_part=$part ;;
		new:home:*)
			set_add freebsd-ufs "home-$id"
			home_part=$part home=home-$id new_home=yes ;;
		new:swap:*)
			set_add freebsd-swap "swap$number-$id"
			swaps="$swaps swap$number-$id"
			number=$((${number:-1} + 1)) ;;
		new:efi:*)
			set_add efi "efi-$id"
			esp=$part new_esp=yes ;;
		new:boot:*)
			set_add freebsd-boot "boot-$id"
			boot=$part ;;
		esac
	done
	for item in "$@"; do
		[ "$item" != "${item#use:}" ] && [ $clear = no ] || continue
		index=${item##*:}
		label=$(label_of "$index")
		if [ -z "$label" ]; then
			label=${item#use:}
			label=${label%%:*}-$id
			try "Naming a partition" gpart modify -f x -i "$index" \
			    -l "$label" "$disk"
		fi
		case $item in
		use:home:*) home_part=${disk}p$index home=$label ;;
		use:swap:*) swaps="$swaps $label" ;;
		esac
	done
	[ -n "$esp" ] || esp=$(esp_of "$disk")
	if [ -z "$boot" ] && ! uefi; then
		boot=$(gpart show -p "$disk" | awk '$4 == "freebsd-boot" {
		    print $3; exit }')
		[ -n "$boot" ] || die "There is no partition to start from."
	fi
	[ -n "$esp" ] || ! uefi || die "There is no partition to start from."
	try "Dividing the disk" gpart commit "$disk"
	planning=no
}

# The loader looks for its own system first. This writes its number in a copy.
loader_for()
{
	cp "$1" "$mine.loader" &&
	    at=$(grep -abo 'bryairBSD root=' "$mine.loader" | head -n 1) &&
	    printf %s "$uuid" | dd of="$mine.loader" bs=1 conv=notrunc \
	    oseek=$((${at%%:*} + 15)) 2>/dev/null
}

# The firmware's numbers for our loader on this EFI partition
our_entries()
{
	efibootmgr -v 2>/dev/null | awk -v want="$1" '
	    /Boot[0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f][0-9A-Fa-f]/ {
		number = $0
		sub(/^.*Boot/, "", number)
		number = substr(number, 1, 4)
	    }
	    index(tolower($0), want) && \
	    index(tolower($0), "\\efi\\bryairbsd\\boot.efi") { print number }'
}

rawuuid()
{
	gpart list "$disk" 2>/dev/null | awk -v name="$1" '
	    / Name: / { mine = $NF == name }
	    mine && $1 == "rawuuid:" { print tolower($2); exit }'
}

loader_uefi()
{
	try "Opening the EFI partition" mount -t msdosfs "/dev/$esp" "$mine/esp"
	try "Preparing the boot loader" loader_for /boot/boot.efi
	name=bryairBSD
	if [ $fresh = yes ]; then
		to=$mine/esp/EFI/BOOT/BOOTX64.EFI
	else
		# Another bryairBSD can still need the one that's there.
		if [ -e "$mine/esp/EFI/bryairBSD/boot.efi" ]; then
			if [ "$(gpart show -p "$disk" | awk -v a="$root_part" \
			    -v b="$home_part" '$4 == "freebsd-ufs" &&
			    $3 != a && $3 != b' | wc -l)" -gt 0 ]; then
				number=2
				while [ -e "$mine/esp/EFI/$name-$number" ]; do
					number=$((number + 1))
				done
				name=$name-$number
			else
				for entry in $(our_entries "$(rawuuid "$esp")"); do
					efibootmgr -B -b "$entry" >/dev/null 2>&1
				done
			fi
		fi
		to=$mine/esp/EFI/$name/boot.efi
	fi
	try "Adding the boot loader" mkdir -p "${to%/*}"
	try "Adding the boot loader" cp "$mine.loader" "$to"
	if uefi; then
		# A new disk is found without this. Next to other systems, this
		# is the only way to it.
		said=$(efibootmgr -c -a -L "$name" -l "$to" 2>&1) ||
		    [ $fresh = yes ] ||
		    die "The firmware doesn't take the boot loader: $said"
	fi
	try "Writing to the disk" umount "$mine/esp"
}

install()
{
	disk=$1 how=$2
	shift 2
	list | cut -f 1 | grep -qx -- "$disk" || die "$disk can't be used"
	about=$(diskinfo "$disk") || die "$disk can't be read"
	size=$(printf %s "$about" | cut -f 3)
	sector=$(printf %s "$about" | cut -f 2)
	id=$(od -An -N 4 -t x4 /dev/urandom | tr -d ' ')
	root=bryair-$id
	mkdir -p "$mine/from" "$mine/to" "$mine/esp"
	trap clean EXIT
	trap 'exit 1' INT TERM HUP

	say 1 "Dividing the disk"
	"divide_$how" "$@"
	for part in $made; do
		[ -c "/dev/$part" ] || die "The partition $part isn't there."
	done
	uuid=$(rawuuid "$root_part")
	[ ${#uuid} = 36 ] || die "The new partition has no number."

	say 5 "Making the file system"
	if [ $new_esp = yes ]; then
		try "Making the file system" newfs_msdos -F 32 -c 1 -L EFISYS \
		    "/dev/$esp"
	fi
	if [ $new_home = yes ]; then
		try "Making the file system" newfs -U -j -L "h$id" \
		    "/dev/$home_part"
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
		    etc/rc.conf.d/bryair_update boot/loader.conf.d/live.conf \
		    usr/sbin/bryair-install
		{
			printf '/dev/gpt/%s\t/\tufs\trw,noatime\t1\t1\n' "$root"
			[ -z "$home_part" ] || printf \
			    '/dev/gpt/%s\t/home\tufs\trw,noatime\t2\t2\n' "$home"
			for swap in $swaps; do
				printf '/dev/gpt/%s\tnone\tswap\tsw\t0\t0\n' "$swap"
			done
		} >etc/fstab
		mkdir -p home
	) >"$mine.log" 2>&1 ||
	    die "Setting it up didn't work: $(tail -n 1 "$mine.log")"

	say 93 "Adding the boot loader"
	if [ -n "$boot" ]; then
		try "Preparing the boot loader" loader_for /boot/boot.bin
		try "Writing the boot loader" gpart bootcode -b /boot/boot.mbr \
		    -p "$mine.loader" -i "${boot##*p}" "$disk"
	fi
	[ -z "$esp" ] || loader_uefi

	say 96 "Writing it all to the disk"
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
case $#,${1-},${2-} in
0,,) ask ;;
1,list,) list ;;
2,parts,*)
	list | cut -f 1 | grep -qx -- "$2" || die "$2 can't be used"
	parts "$2" ;;
2,*,whole|2,*,free|[3-9],*,plan|[1-9][0-9],*,plan) install "$@" ;;
*) die "It's not used like that. The beginning of $0 says how it is." ;;
esac
