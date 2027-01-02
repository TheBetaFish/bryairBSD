#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Gets libraries that apps need and the system hasn't got: libarchive and OpenSSL's,
# pkg(8) being the first to want them, and those of Kerberos. They're out of FreeBSD's packages, but go
# with the apps, in packages of their own: pkg only lets an app in if it knows who has its
# libraries.
#
# "libs get" does so if they aren't there, and "libs new" if there are newer ones. Others only come
# if there's an app that needs them, so "libs get" is done once more after new apps.
# The next argument is the pkg to do it with. This is for root, or for a user in a box,
# where /usr/local is their own.

PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH BRYAIR_LIBS=busy ASSUME_ALWAYS_YES=yes
FROM=FreeBSD-base
TO=/usr/local/lib/compat/pkg
how=$1
pkg=${2:-/usr/local/sbin/pkg-static}

[ -x "$pkg" ] || exit 0
[ "$(id -u)" = 0 ] || export INSTALL_AS_USER=yes
tmp= listed=
trap '[ -z "$tmp" ] || rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM

fail()
{
	echo "Couldn't get the libraries of $title, which some apps need: $*" >&2
	exit 1
}

# What's in the system if it was made with them, FreeBSD's package, ours, the license, the
# website, and the name. Then, which of its files, if not all libraries.
get()
{
	local has in_system only license mine name version www

	in_system=$1 name=$2 mine=$3 license=$4 www=$5 title=$6
	only=${7:-lib*.so.*}
	[ ! -e "$in_system" ] || return 0
	has=$("$pkg" query %v $mine 2>/dev/null)
	[ "$how" = new ] || [ -z "$has" ] || return 0

	if [ -z "$listed" ]; then
		"$pkg" update -q -r $FROM || fail "there's no list of them"
		listed=yes
	fi
	version=$("$pkg" rquery -U -r $FROM %v $name | tail -n 1)
	[ -n "$version" ] || fail "$FROM hasn't got them"
	[ "$version" != "$has" ] || return 0

	[ -z "$tmp" ] || rm -rf "$tmp"
	tmp=$(mktemp -d /var/tmp/libs.XXXXXX) || exit 1
	# pkg looks at its signature.
	"$pkg" fetch -q -y -U -r $FROM -o "$tmp" $name || fail "they don't come"
	file=$(find "$tmp" -type f -name '*.pkg' | head -n 1)
	mkdir -p "$tmp/all" "$tmp/new$TO"
	tar -xf "$file" -C "$tmp/all" --no-fflags --include "*/$only" 2>/dev/null || fail "they can't be unpacked"

	{
		cat <<-END
		name: $mine
		origin: bryair/${mine#bryair-}
		version: "$version"
		comment: "The libraries of $title, for apps"
		desc: "FreeBSD's $name, in a folder for apps. The system doesn't use it."
		maintainer: "FreeBSD"
		www: "$www"
		prefix: /usr/local
		licenselogic: single
		licenses: [$license]
		files: {
		END
		for lib in "$tmp"/all/lib/$only "$tmp"/all/usr/lib/$only; do
			[ -f "$lib" ] && [ ! -L "$lib" ] || continue
			cp "$lib" "$tmp/new$TO/" || exit 1
			echo "	$TO/${lib##*/}: {uname: root, gname: wheel, perm: 0444}"
		done
		echo "}"
	} > "$tmp/manifest" || fail "there's no space"
	[ -n "$(ls "$tmp/new$TO")" ] || fail "there are none in $name"
	mkdir "$tmp/out"
	"$pkg" create -q -f tar -r "$tmp/new" -M "$tmp/manifest" -o "$tmp/out" ||
	    fail "they can't be packed"
	"$pkg" add -q -f "$tmp"/out/*.pkg || fail "they can't be put in $TO"
	[ "$(id -u)" != 0 ] || ldconfig -m $TO
}

get /usr/bin/openssl FreeBSD-openssl-lib bryair-openssl APACHE20 \
    https://www.openssl.org/ OpenSSL
get /usr/include/archive.h FreeBSD-libarchive bryair-libarchive BSD2CLAUSE \
    https://www.libarchive.org/ libarchive
# These need OpenSSL's.
get /usr/include/krb5.h FreeBSD-kerberos-lib bryair-kerberos MIT \
    https://web.mit.edu/kerberos/ Kerberos

# Few apps need these: for networks with InfiniBand, which qemu would know, and for looking at
# what goes through a network. The second needs the first.
needed=$("$pkg" query %B 2>/dev/null | sort -u)
! echo "$needed" | grep -q '^lib\(pcap[.]so[.]8\|ibverbs[.]so[.]1\|rdmacm[.]so[.]1\)$' ||
	get /usr/include/infiniband/verbs.h FreeBSD-rdma-lib bryair-rdma BSD2CLAUSE \
	    https://www.openfabrics.org/ OFED
! echo "$needed" | grep -q '^libpcap[.]so[.]8$' ||
	get /usr/include/pcap.h FreeBSD-utilities bryair-pcap BSD3CLAUSE \
	    https://www.tcpdump.org/ libpcap 'libpcap.so.*'
