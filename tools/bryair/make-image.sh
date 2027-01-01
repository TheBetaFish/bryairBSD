#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# make-image.sh: build bryairBSD on Linux, and make a disk image of it that
# boots in a virtual machine, with BIOS or UEFI. Needs no root. -h has the
# options.

set -eu

usage()
{
	cat <<-'X'
	usage: make-image.sh [-hin] [-b dir] [-d dir] [-f raw|qcow2] [-j jobs]
	                     [-k kernel] [-s size] [-w dir] [make argument ...]

	  -b dir     where clang, ld.lld and llvm-nm are (default: looked for)
	  -d dir     the desktop's source (default: the newest from GitHub)
	  -f format  kind of disk image: qcow2 (default) or raw
	  -i         an installer for a USB stick, instead of a disk that has
	             bryairBSD on it already. -f and -s have no effect then
	  -j jobs    how much to build at the same time (default: every processor)
	  -k kernel  kernel configuration (default: BRYAIR)
	  -n         no desktop
	  -s size    size of the disk, 4g or more (default: 16g). The image
	             is much smaller, as empty space takes none
	  -w dir     folder for everything it makes, about 6 GB
	             (default: bryairbsd-build, next to the source)

	Other arguments go to make, for example WITHOUT_TOYBOX=yes.
	Running it again builds only what changed.
	X
}

die()
{
	echo "make-image.sh: $*" >&2
	exit 1
}

bindir= format=qcow2 jobs=$(nproc 2>/dev/null || echo 2) kernel=BRYAIR
size=16g work= desktop=yes desktop_src= installer=no
desktop_url=https://github.com/TheBetaFish/BDE.git
while getopts b:d:f:hij:k:ns:w: opt; do
	case $opt in
	b) bindir=$OPTARG ;;
	d) desktop_src=$OPTARG ;;
	f) format=$OPTARG ;;
	h) usage; exit 0 ;;
	i) installer=yes ;;
	j) jobs=$OPTARG ;;
	k) kernel=$OPTARG ;;
	n) desktop=no ;;
	s) size=$OPTARG ;;
	w) work=$OPTARG ;;
	*) usage >&2; exit 2 ;;
	esac
done
shift $((OPTIND - 1))

[ $installer = no ] || format=raw
case $format in
raw) ext=img ;;
qcow2) ext=qcow2 ;;
*) die "unknown format: $format (raw and qcow2 are possible)" ;;
esac
[ "$(uname -s)" = Linux ] ||
    die "this is for Linux. On FreeBSD, see vm-image in release(7)"

src=$(cd "$(dirname "$0")/../.." && pwd -P)
[ -f "$src/sys/amd64/conf/$kernel" ] || die "no such kernel: $kernel"

if [ $desktop = yes ] && [ -n "$desktop_src" ]; then
	[ -f "$desktop_src/src/desk.c" ] || die "the desktop's source isn't in $desktop_src"
	desktop_src=$(cd "$desktop_src" && pwd -P)
fi

# FreeBSD's makefiles split on spaces.
work=${work:-$(dirname "$src")/bryairbsd-build}
mkdir -p "$work"
work=$(cd "$work" && pwd -P)
# Folders in it get deleted, so it has to be one that this script made.
if [ ! -e "$work/.bryairbsd-build" ]; then
	[ -z "$(ls -A "$work")" ] || die "$work has other files in it. Use an empty folder"
	: >"$work/.bryairbsd-build"
fi
case $src$work in
*[[:space:]]*) die "the source and work folders can't have spaces in their names" ;;
esac

# The compiler. The C++ library in the source needs clang 19 or newer.
clang_version()
{
	[ -x "$1/clang" ] && [ -x "$1/ld.lld" ] && [ -x "$1/llvm-nm" ] &&
	    echo __clang_major__ | "$1/clang" -E -P -x c - 2>/dev/null
}
if [ -z "$bindir" ]; then
	best=0
	for dir in /usr/bin /usr/local/bin /usr/lib/llvm-*/bin /usr/lib/llvm/*/bin; do
		version=$(clang_version "$dir") || continue
		[ "$version" -gt "$best" ] || continue
		best=$version bindir=$dir
	done
fi
missing=
version=
if [ -z "$bindir" ]; then
	missing=" clang ld.lld llvm-nm"
elif [ ! -x "$bindir/lld-link" ]; then
	missing=" lld-link"
else
	version=$(clang_version "$bindir") || die "no clang, ld.lld and llvm-nm in $bindir"
	[ "$version" -ge 19 ] || die "clang 19 or newer is needed, and $bindir has $version"
fi

# What the build uses of this system. It is all checked now, because the build
# itself would stop at the first one missing. "command -v" would find the
# shell's own time.
in_path()
{
	(IFS=:; for dir in $PATH; do [ -x "$dir/$1" ] && exit 0; done; exit 1)
}
for tool in python3 cc c++ cpp bash bc bunzip2 bzip2 cmp comm fmt gzip hostname \
    m4 patch stat strip time unxz which xz; do
	in_path $tool || missing="$missing $tool"
done
if [ $desktop = yes ] && [ -z "$desktop_src" ]; then
	in_path git || missing="$missing git"
fi
for header in archive.h bzlib.h openssl/ssl.h; do
	echo "#include <$header>" | cc -E -x c - >/dev/null 2>&1 ||
	    missing="$missing $header"
done
if [ -n "$missing" ]; then
	cat >&2 <<-X
	make-image.sh: missing:$missing
	On Arch Linux and CachyOS:
	  sudo pacman -S --needed base-devel bc clang git inetutils libarchive lld llvm openssl python time
	On Ubuntu and Debian:
	  sudo apt install bc bzip2 clang g++ git hostname libarchive-dev libbz2-dev libssl-dev lld llvm m4 patch python3 time xz-utils
	X
	exit 1
fi

export MAKEOBJDIRPREFIX="$work/obj"
export XNM="$bindir/llvm-nm" XAR="$bindir/llvm-ar" XRANLIB="$bindir/llvm-ranlib"
export XOBJCOPY="$bindir/llvm-objcopy" XSIZE="$bindir/llvm-size"
export XSTRINGS="$bindir/llvm-strings" XSTRIPBIN="$bindir/llvm-strip"
obj=$MAKEOBJDIRPREFIX$src/amd64.amd64
root=$work/root
image=$work/bryairBSD.$ext
[ $installer = no ] || image=$work/bryairBSD-installer.img
mkdir -p "$MAKEOBJDIRPREFIX" "$work/log"

# step NAME DESCRIPTION COMMAND...: run it, with its output in a file
step()
{
	log=$work/log/$1.log
	echo "$(date +%H:%M:%S)  $2"
	shift 2
	# Not "if ! command": that would turn off set -e inside the command.
	set +e
	(set -e; "$@") >"$log" 2>&1
	status=$?
	set -e
	if [ $status -ne 0 ]; then
		# With several jobs the error isn't at the end.
		grep -E -m 10 'error: |\*\*\* |[Cc]annot find' "$log" >&2 ||
		    tail -n 25 "$log" >&2
		die "that failed. All of its output is in $log"
	fi
}

# The compiler, the debugger, 32-bit programs and the test suite are left out
# to save time, and FreeBSD's loader is because we have our own.
build()
{
	target=$1
	shift
	python3 "$src/tools/build/make.py" --cross-bindir="$bindir" \
	    TARGET=amd64 TARGET_ARCH=amd64 KERNCONF="$kernel" -s -j "$jobs" \
	    WITHOUT_CLANG_BOOTSTRAP=yes WITHOUT_LLD_BOOTSTRAP=yes \
	    WITHOUT_LLVM_BINUTILS_BOOTSTRAP=yes \
	    WITH_DISK_IMAGE_TOOLS_BOOTSTRAP=yes \
	    WITHOUT_CLANG=yes WITHOUT_LLD=yes WITHOUT_LLDB=yes \
	    WITHOUT_LLVM_BINUTILS=yes WITHOUT_LIB32=yes WITHOUT_TESTS=yes \
	    WITHOUT_DEBUG_FILES=yes WITHOUT_KERNEL_SYMBOLS=yes WITHOUT_CTF=yes \
	    WITHOUT_BOOT=yes \
	    "$target" "$@"
}

# Files are installed as the user who runs this. METALOG lists the owners and
# permissions that they get in the image.
install_target()
{
	build "$@" DESTDIR="$root" -DNO_ROOT -DDB_FROM_SRC
}

configure()
{
	# What bryairBSD sets differently is in vendor.conf, which updates replace.
	# rc.conf belongs to who uses the computer.
	cat >"$root/etc/defaults/vendor.conf" <<-'X'
	# What bryairBSD sets for every computer. Change it in /etc/rc.conf.
	hostname="bryairBSD"
	ifconfig_DEFAULT="DHCP inet6 accept_rtadv"
	growfs_enable="YES"
	ntpd_enable="YES"
	ntpd_sync_on_start="YES"
	bryair_update_enable="YES"
	X
	cat >"$root/etc/rc.conf" <<-'X'
	# The settings of this computer. /etc/defaults has what they are without this.
	X
	cat >"$root/etc/fstab" <<-'X'
	/dev/gpt/rootfs	/	ufs	rw,noatime	1	1
	X
	echo 'boot_multicons="YES"' >"$root/boot/loader.conf"
	# After a crash of the kernel, start again. Otherwise it waits for someone
	# to look into that, and that isn't visible on the desktop.
	echo 'debug.debugger_on_panic="0"' >>"$root/boot/loader.conf"
	# Messages would only be in the way of the desktop. The loader's menu
	# can show them, and so does Escape.
	if [ $desktop = yes ]; then
		echo 'boot_mute="YES"' >>"$root/boot/loader.conf"
	fi
	cp "$src/sys/amd64/conf/GENERIC.hints" "$root/boot/device.hints"
	# With this file there, the first start grows the file system to
	# fill the disk.
	: >"$root/firstboot"
	for file in etc/defaults/vendor.conf etc/rc.conf etc/fstab boot/loader.conf boot/device.hints \
	    firstboot; do
		echo "./$file type=file uname=root gname=wheel mode=0644"
	done >>"$root/METALOG"
}

# Wi-Fi works without anything to set up first. The networks that someone joined
# are in wpa_supplicant.conf, with their passwords, so it's only for root.
wifi()
{
	mkdir -p "$root/etc/rc.conf.d" "$root/usr/libexec/bryair"
	cp "$src/tools/bryair/network.conf" "$root/etc/rc.conf.d/network"
	cp "$src/tools/bryair/wifi.sh" "$root/usr/libexec/bryair/wifi"
	cat >"$root/etc/wpa_supplicant.conf" <<-'X'
	ctrl_interface=/var/run/wpa_supplicant
	update_config=1
	X
	while read -r file mode; do
		echo "./$file type=file uname=root gname=wheel mode=$mode"
	done >>"$root/METALOG" <<-'X'
	etc/rc.conf.d/network 0644
	etc/wpa_supplicant.conf 0600
	usr/libexec/bryair/wifi 0755
	X
}

# What update(8) needs, besides the program itself
updates()
{
	cp "$src/tools/bryair/update.rc" "$root/etc/rc.d/bryair_update"
	cp "$src/tools/bryair/update.conf" "$root/etc/update.conf"
	echo "./etc/rc.d/bryair_update type=file uname=root gname=wheel mode=0755
	./etc/update.conf type=file uname=root gname=wheel mode=0644" |
	    tr -d '\t' >>"$root/METALOG"
}

# The list of everything in this system, to see later what an update changes. It
# says when this was built, and release.sh takes the same time.
index()
{
	echo "$(date +%s) $(git -C "$src" rev-parse --short HEAD 2>/dev/null ||
	    :)" >"$work/bryairBSD.built"
	read -r built name <"$work/bryairBSD.built"
	python3 "$src/tools/bryair/release.py" -t "$built" -n "$name" "$root" \
	    "$work/index"
	mkdir -p "$root/var/db/update"
	cp "$work/index" "$root/var/db/update/index"
	cat >>"$root/METALOG" <<-'X'
	./var/db/update type=dir uname=root gname=wheel mode=0755
	./var/db/update/index type=file uname=root gname=wheel mode=0644
	X
}

# Our own loader, in stand/bryair. The system has a copy, to put on other disks.
loader()
{
	env -u MAKEOBJDIRPREFIX "$MAKEOBJDIRPREFIX/bmake-install/bin/bmake" \
	    -C "$src/stand/bryair" BIN="$bindir/" O="$work/loader" all
	cp "$src/stand/bryair/bryair.art" "$work/loader/"
	for file in boot.efi boot.mbr boot.bin bryair.art; do
		cp "$work/loader/$file" "$root/boot/$file"
		echo "./boot/$file type=file uname=root gname=wheel mode=0444"
	done >>"$root/METALOG"
}

# The desktop has a repository of its own. This gets a copy to build in.
desktop_get()
{
	copy=$work/desktop
	if [ -n "$desktop_src" ]; then
		rm -rf "${copy:?}"
		mkdir "$copy"
		(cd "$desktop_src" && tar cf - --exclude=.git .) | tar xf - -C "$copy"
	elif [ -d "$copy/.git" ]; then
		git -C "$copy" fetch --depth 1 origin HEAD
		git -C "$copy" reset --hard FETCH_HEAD
		git -C "$copy" clean -fdx
	else
		rm -rf "${copy:?}"
		git clone --depth 1 "$desktop_url" "$copy"
	fi
}

# It goes in /usr, as it's a part of the system.
desktop_install()
{
	new=$work/desktop-root
	rm -rf "${new:?}"
	mkdir "$new"
	release=$(sed -n 's/^REVISION="\(.*\)"/\1/p' "$src/sys/conf/newvers.sh")
	set -- "$MAKEOBJDIRPREFIX/bmake-install/bin/bmake" -C "$work/desktop" \
	    CC="$bindir/clang --target=x86_64-unknown-freebsd$release --sysroot=$obj/tmp -B$bindir -fuse-ld=lld" \
	    HOSTCC="$bindir/clang" AR="$bindir/llvm-ar" CFLAGS=-O2 PREFIX=/usr DESTDIR="$new"
	env -u MAKEOBJDIRPREFIX "$@" clean
	env -u MAKEOBJDIRPREFIX "$@" -j "$jobs" all
	env -u MAKEOBJDIRPREFIX "$@" install
	"$bindir/llvm-strip" "$new"/usr/bin/*
	install -d "$new/etc/rc.d"
	install -m 755 "$src/tools/bryair/bde.rc" "$new/etc/rc.d/bde"
	install -m 755 "$src/tools/bryair/bootlogo.rc" "$new/etc/rc.d/bootlogo"
	# Programs from packages look for this one. 49 is where unknown fonts
	# become sans-serif, and 60 is where the packages' own choices start.
	install -d "$new/usr/local/etc/fonts/conf.d"
	install -m 644 "$src/tools/bryair/fonts.conf" \
	    "$new/usr/local/etc/fonts/conf.d/59-bryair.conf"
	# Each user's own apps get a copy of this one.
	install -m 644 "$src/tools/bryair/fonts.conf" \
	    "$new/usr/share/fonts/bryair/fonts.conf"
	install -d "$new/usr/libexec/bryair"
	install -m 755 "$src/tools/bryair/graphics.sh" \
	    "$new/usr/libexec/bryair/graphics"
	install -m 755 "$src/tools/bryair/graphics.rc" "$new/etc/rc.d/graphics"
	install -m 755 "$src/tools/bryair/disks.sh" \
	    "$new/usr/libexec/bryair/disks"
	install -m 755 "$src/tools/bryair/disks.rc" "$new/etc/rc.d/bryair_disks"
	install -d "$new/etc/devd"
	install -m 644 "$src/tools/bryair/disks.conf" \
	    "$new/etc/devd/bryair-disks.conf"

	(cd "$new" && find . -type d) | while read -r dir; do
		[ -d "$root/$dir" ] && continue
		mkdir "$root/$dir"
		echo "$dir type=dir uname=root gname=wheel mode=0755"
	done >>"$root/METALOG"
	(cd "$new" && find . -type f) | while read -r file; do
		[ ! -e "$root/$file" ] || die "$file is already in the system"
		mode=0644
		[ ! -x "$new/$file" ] || mode=0755
		cp "$new/$file" "$root/$file"
		echo "$file type=file uname=root gname=wheel mode=$mode"
	done >>"$root/METALOG"
	printf 'bde_enable="YES"\nbryair_disks_enable="YES"\n' \
	    >>"$root/etc/defaults/vendor.conf"
}

# What makes a system the one on the installer's USB stick. bryair-install leaves
# all of this out of the system that it puts on a disk.
installer_files()
{
	live=$src/tools/bryair/live
	mkdir -p "$root/etc/rc.conf.d" "$root/boot/loader.conf.d" "$root/home"
	cp "$live/bryair-install.sh" "$root/usr/sbin/bryair-install"
	cp "$live/bryair_live.rc" "$root/etc/rc.d/bryair_live"
	echo 'root_rw_mount="NO"' >"$root/etc/rc.conf.d/root"
	# Nothing on the stick changes, so there is no place to save this.
	printf 'entropy_file="NO"\nentropy_boot_file="NO"\n' \
	    >"$root/etc/rc.conf.d/random"
	# The stick stays as it is.
	echo 'bryair_update_enable="NO"' >"$root/etc/rc.conf.d/bryair_update"
	# USB sticks can take a while to show up.
	echo 'vfs.mountroot.timeout="30"' >"$root/boot/loader.conf.d/live.conf"
	echo '/dev/gpt/bryair-live	/	ufs	ro,noatime	1	1' >"$root/etc/fstab"
	{
		grep -q '^\./home ' "$root/METALOG" ||
		    echo "./home type=dir uname=root gname=wheel mode=0755"
		for file in usr/sbin/bryair-install etc/rc.d/bryair_live; do
			echo "./$file type=file uname=root gname=wheel mode=0755"
		done
		for file in etc/rc.conf.d/root etc/rc.conf.d/random \
		    etc/rc.conf.d/bryair_update boot/loader.conf.d/live.conf; do
			echo "./$file type=file uname=root gname=wheel mode=0644"
		done
	} >"$work/live.metalog"
	# A disk that's made to measure needs no growing.
	rm "$root/firstboot"
	grep -v '^\./firstboot ' "$root/METALOG" >"$work/metalog.new"
	cat "$work/metalog.new" "$work/live.metalog" >"$root/METALOG"
	rm "$work/metalog.new" "$work/live.metalog"
}

make_image()
{
	if [ $installer = yes ]; then
		label=bryair-live
		# Only as big as what's in it, so that writing it to the stick
		# doesn't take long
		set -- -b 3%
	else
		label=rootfs
		set -- -s 3g
	fi
	tools=$obj/tmp/legacy
	PATH=$tools/usr/sbin:$tools/usr/bin:$tools/bin:$PATH

	(cd "$root" && makefs -B little -D -N "$root/etc" -t ffs \
	    -o version=2,label=bryair,softupdates=1 "$@" \
	    "$work/root.ufs" METALOG)

	mkdir -p "$work/esp/EFI/BOOT"
	cp "$work/loader/boot.efi" "$work/esp/EFI/BOOT/BOOTX64.EFI"
	# 33292k is the smallest FAT32, which is what UEFI asks for.
	makefs -t msdos -o fat_type=32,sectors_per_cluster=1,volume_label=EFISYS \
	    -s 33292k "$work/esp.fat" "$work/esp"

	# There's room for a bigger one later.
	cp "$work/loader/boot.bin" "$work/boot.part"
	truncate -s 1m "$work/boot.part"

	# The first start grows the file system to the size of the disk.
	set -- --capacity "$size"
	[ $installer = no ] || set --
	mkimg -s gpt -f "$format" "$@" -b "$work/loader/boot.mbr" \
	    -p freebsd-boot/bootfs:="$work/boot.part" \
	    -p efi/efiboot0:="$work/esp.fat" \
	    -p freebsd-ufs/$label:="$work/root.ufs" -o "$image.new"
	mv "$image.new" "$image"
	rm -f "$work/root.ufs" "$work/esp.fat" "$work/boot.part"
}

echo "Building with clang $version from $bindir, in $work"
# This is first, so that it doesn't fail after an hour.
if [ $desktop = yes ]; then
	step desktop-get "Getting the desktop" desktop_get
fi
step world "Building the system" build buildworld "$@"
step kernel "Building the kernel" build buildkernel "$@"

# Start over with an empty folder, so that nothing stays from last time.
rm -rf "${work:?}/root"
mkdir "$root"
step installworld "Installing the system" install_target installworld "$@"
step installkernel "Installing the kernel" install_target installkernel "$@"
step distribution "Installing the settings" install_target distribution "$@"
step loader "Adding the loader" loader
step configure "Adding the image's own settings" configure
step wifi "Adding the settings for Wi-Fi" wifi
if [ $desktop = yes ]; then
	step desktop "Adding the desktop" desktop_install
fi
step updates "Adding the settings for updates" updates
step index "Making the list of files" index
if [ $installer = yes ]; then
	step installer "Adding the installer" installer_files
fi
step image "Making the disk image" make_image

if [ $installer = yes ]; then
	cat <<-X
	$(date +%H:%M:%S)  Done: $image

	To put it on a USB stick, which erases the stick, find its name with "lsblk -d".
	With sdX in place of that name:
	  sudo dd if=$image of=/dev/sdX bs=4M conv=fsync status=progress

	Then start the computer from it, with Secure Boot turned off.
	X
	exit 0
fi

cat <<X
$(date +%H:%M:%S)  Done: $image

To start it:
  qemu-system-x86_64 -enable-kvm -cpu host -smp 2 -m 2G -drive file=$image,format=$format,if=virtio -nic user,model=virtio-net-pci -device qemu-xhci -device usb-tablet

X
if [ $desktop = yes ]; then
	cat <<-'X'
	The first time, it asks for your name and a password, for you and for root.
	Ctrl+Alt+F1 goes to a text console, and Alt+F9 back. To always start with the
	text console, as root:
	  sysrc bde_enable=NO

	X
else
	echo "Log in as root. There is no password until you set one with passwd."
fi
