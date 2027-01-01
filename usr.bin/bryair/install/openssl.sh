#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Gets OpenSSL's libraries for apps that need them, out of FreeBSD's packages. The
# system doesn't use them, so they're with the apps.
#
# "openssl get" does so if they aren't there, and "openssl new" if there's a newer one.
# This is for root, or for a user in a box, where /usr/local is their own.

PATH=/sbin:/bin:/usr/sbin:/usr/bin
export PATH BRYAIR_OPENSSL=busy ASSUME_ALWAYS_YES=yes
FROM=FreeBSD-base
NAME=FreeBSD-openssl-lib
TO=/usr/local/lib/compat/pkg

[ "$1" = new ] || [ ! -e $TO/openssl.version ] || exit 0
pkg -N >/dev/null 2>&1 || exit 1

# A system that was made with OpenSSL has its own.
[ ! -e /usr/bin/openssl ] || exit 0

fail()
{
	echo "Couldn't get OpenSSL's libraries, which some apps need: $*" >&2
	exit 1
}

pkg update -q -r $FROM || fail "there's no list of them"
version=$(pkg rquery -U -r $FROM %v $NAME | tail -n 1)
[ -n "$version" ] || fail "$FROM hasn't got them"
[ "$version" != "$(cat $TO/openssl.version 2>/dev/null)" ] || exit 0

tmp=$(mktemp -d /var/tmp/openssl.XXXXXX) || exit 1
trap 'rm -rf "$tmp"' EXIT
trap 'exit 1' HUP INT TERM
# pkg looks at its signature.
pkg fetch -q -y -U -r $FROM -o "$tmp" $NAME || fail "they don't come"
file=$(find "$tmp" -type f -name '*.pkg' | head -n 1)
mkdir "$tmp/all" && tar -xf "$file" -C "$tmp/all" || fail "they can't be unpacked"
mkdir -p $TO || exit 1
found=
for lib in "$tmp"/all/lib/lib*.so.* "$tmp"/all/usr/lib/lib*.so.*; do
	[ -f "$lib" ] || continue
	# A program that runs keeps the old one.
	cp "$lib" $TO/.new && chmod 444 $TO/.new &&
	    mv -f $TO/.new "$TO/${lib##*/}" ||
	    fail "they can't be put in $TO"
	found=yes
done
[ -n "$found" ] || fail "there are none in $NAME"
echo "$version" > $TO/openssl.version
[ "$(id -u)" != 0 ] || ldconfig -m $TO
