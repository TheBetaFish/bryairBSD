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
	usage: make-image.sh [-h] [-b dir] [-f raw|qcow2] [-j jobs] [-k kernel]
	                     [-s size] [-w dir] [make argument ...]

	  -b dir     where clang, ld.lld and llvm-nm are (default: looked for)
	  -f format  kind of disk image: qcow2 (default) or raw
	  -j jobs    how much to build at the same time (default: every processor)
	  -k kernel  kernel configuration (default: GENERIC-NODEBUG)
	  -s size    size of the main file system (default: 3g)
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

bindir= format=qcow2 jobs=$(nproc 2>/dev/null || echo 2) kernel=GENERIC-NODEBUG
size=3g work=
while getopts b:f:hj:k:s:w: opt; do
	case $opt in
	b) bindir=$OPTARG ;;
	f) format=$OPTARG ;;
	h) usage; exit 0 ;;
	j) jobs=$OPTARG ;;
	k) kernel=$OPTARG ;;
	s) size=$OPTARG ;;
	w) work=$OPTARG ;;
	*) usage >&2; exit 2 ;;
	esac
done
shift $((OPTIND - 1))

case $format in
raw) ext=img ;;
qcow2) ext=qcow2 ;;
*) die "unknown format: $format (raw and qcow2 are possible)" ;;
esac
[ "$(uname -s)" = Linux ] ||
    die "this is for Linux. On FreeBSD, see vm-image in release(7)"

src=$(cd "$(dirname "$0")/../.." && pwd -P)
[ -f "$src/sys/amd64/conf/$kernel" ] || die "no such kernel: $kernel"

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
if [ -z "$bindir" ]; then
	missing=" clang ld.lld llvm-nm"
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
for header in archive.h bzlib.h openssl/ssl.h; do
	echo "#include <$header>" | cc -E -x c - >/dev/null 2>&1 ||
	    missing="$missing $header"
done
if [ -n "$missing" ]; then
	cat >&2 <<-X
	make-image.sh: missing:$missing
	On Arch Linux and CachyOS:
	  sudo pacman -S --needed base-devel bc clang inetutils libarchive lld llvm openssl python time
	On Ubuntu and Debian:
	  sudo apt install bc bzip2 clang g++ hostname libarchive-dev libbz2-dev libssl-dev lld llvm m4 patch python3 time xz-utils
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
# to save time.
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
	cat >"$root/etc/rc.conf" <<-'X'
	hostname="bryairBSD"
	ifconfig_DEFAULT="DHCP inet6 accept_rtadv"
	growfs_enable="YES"
	X
	cat >"$root/etc/fstab" <<-'X'
	/dev/gpt/rootfs	/	ufs	rw,noatime	1	1
	X
	cat >"$root/boot/loader.conf" <<-'X'
	boot_multicons="YES"
	autoboot_delay="3"
	X
	# With this file there, the first start grows the file system to
	# fill the disk.
	: >"$root/firstboot"
	for file in etc/rc.conf etc/fstab boot/loader.conf firstboot; do
		echo "./$file type=file uname=root gname=wheel mode=0644"
	done >>"$root/METALOG"
}

make_image()
{
	tools=$obj/tmp/legacy
	PATH=$tools/usr/sbin:$tools/usr/bin:$tools/bin:$PATH

	(cd "$root" && makefs -B little -D -N "$root/etc" -t ffs \
	    -o version=2,label=bryair,softupdates=1 -s "$size" \
	    "$work/root.ufs" METALOG)

	mkdir -p "$work/esp/EFI/BOOT"
	cp "$obj/stand/efi/loader_lua/loader_lua.efi" "$work/esp/EFI/BOOT/BOOTX64.EFI"
	# 33292k is the smallest FAT32, which is what UEFI asks for.
	makefs -t msdos -o fat_type=32,sectors_per_cluster=1,volume_label=EFISYS \
	    -s 33292k "$work/esp.fat" "$work/esp"

	mkimg -s gpt -f "$format" -b "$obj/stand/i386/pmbr/pmbr" \
	    -p freebsd-boot/bootfs:="$obj/stand/i386/gptboot/gptboot" \
	    -p efi/efiboot0:="$work/esp.fat" \
	    -p freebsd-ufs/rootfs:="$work/root.ufs" -o "$image.new"
	mv "$image.new" "$image"
	rm -f "$work/root.ufs" "$work/esp.fat"
}

echo "Building with clang $version from $bindir, in $work"
step world "Building the system" build buildworld "$@"
step kernel "Building the kernel" build buildkernel "$@"

# Start over with an empty folder, so that nothing stays from last time.
rm -rf "${work:?}/root"
mkdir "$root"
step installworld "Installing the system" install_target installworld "$@"
step installkernel "Installing the kernel" install_target installkernel "$@"
step distribution "Installing the settings" install_target distribution "$@"
step configure "Adding the image's own settings" configure
step image "Making the disk image" make_image

cat <<X
$(date +%H:%M:%S)  Done: $image

To start it:
  qemu-system-x86_64 -enable-kvm -cpu host -smp 2 -m 2G -drive file=$image,format=$format,if=virtio -nic user,model=virtio-net-pci

Log in as root. There is no password until you set one with passwd.
X
