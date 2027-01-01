#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Gets OpenSSL's libraries for apps that need them, pkg(8) being the first. The system
# has none. They're out of FreeBSD's packages, but go with the apps, in a package of
# their own: pkg only lets an app in if it knows who has its libraries.
#
# "openssl get" does so if they aren't there, and "openssl new" if there's a newer one.
# The next argument is the pkg to do it with. This is for root, or for a user in a box,
# where /usr/local is their own.

PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH BRYAIR_OPENSSL=busy ASSUME_ALWAYS_YES=yes
FROM=FreeBSD-base
NAME=FreeBSD-openssl-lib
MINE=bryair-openssl
TO=/usr/local/lib/compat/pkg
pkg=${2:-/usr/local/sbin/pkg-static}

[ "$(id -u)" = 0 ] || export INSTALL_AS_USER=yes

# A system that was made with OpenSSL has its own.
[ ! -e /usr/bin/openssl ] || exit 0
[ -x "$pkg" ] || exit 0
has=$("$pkg" query %v $MINE 2>/dev/null)
[ "$1" = new ] || [ -z "$has" ] || exit 0

fail()
{
	echo "Couldn't get OpenSSL's libraries, which some apps need: $*" >&2
	exit 1
}

"$pkg" update -q -r $FROM || fail "there's no list of them"
version=$("$pkg" rquery -U -r $FROM %v $NAME | tail -n 1)
[ -n "$version" ] || fail "$FROM hasn't got them"
[ "$version" != "$has" ] || exit 0

tmp=$(mktemp -d /var/tmp/openssl.XXXXXX) || exit 1
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
# pkg looks at its signature.
"$pkg" fetch -q -y -U -r $FROM -o "$tmp" $NAME || fail "they don't come"
file=$(find "$tmp" -type f -name '*.pkg' | head -n 1)
mkdir -p "$tmp/all" "$tmp/new$TO"
tar -xf "$file" -C "$tmp/all" 2>/dev/null || fail "they can't be unpacked"

{
	cat <<-END
	name: $MINE
	origin: bryair/openssl
	version: "$version"
	comment: "OpenSSL's libraries, for apps"
	desc: "FreeBSD's $NAME, in a folder for apps. The system doesn't use it."
	maintainer: "FreeBSD"
	www: "https://www.openssl.org/"
	prefix: /usr/local
	licenselogic: single
	licenses: [APACHE20]
	files: {
	END
	for lib in "$tmp"/all/lib/lib*.so.* "$tmp"/all/usr/lib/lib*.so.*; do
		[ -f "$lib" ] && [ ! -L "$lib" ] || continue
		cp "$lib" "$tmp/new$TO/" || exit 1
		echo "	$TO/${lib##*/}: {uname: root, gname: wheel, perm: 0444}"
	done
	echo "}"
} > "$tmp/manifest" || fail "there's no space"
[ -n "$(ls "$tmp/new$TO")" ] || fail "there are none in $NAME"
mkdir "$tmp/out"
"$pkg" create -q -f tar -r "$tmp/new" -M "$tmp/manifest" -o "$tmp/out" ||
    fail "they can't be packed"
"$pkg" add -q -f "$tmp"/out/*.pkg || fail "they can't be put in $TO"
[ "$(id -u)" != 0 ] || ldconfig -m $TO
