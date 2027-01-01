#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# release.sh: what it takes to publish an update for the computers that have
# bryairBSD already.
#
#   release.sh key	make the key that updates are signed with. Once, and it
#			stays on this computer: keep a copy somewhere safe.
#   release.sh [work]	make bryairBSD.index and bryairBSD.files, from what
#			make-image.sh built in that folder
#
# Both files go into the newest release on GitHub, and update(8) finds them there.

set -eu

die()
{
	echo "release.sh: $*" >&2
	exit 1
}

src=$(cd "$(dirname "$0")/../.." && pwd -P)
key=${BRYAIR_KEY:-${XDG_CONFIG_HOME:-$HOME/.config}/bryairbsd/update.key}
public=$src/usr.bin/bryair/update/bryair.pub

tool=$(mktemp -d)
trap 'rm -rf "${tool:?}"' EXIT
net=$src/usr.bin/bryair/net
"${CC:-cc}" -O2 -std=c11 -D_GNU_SOURCE -I"$net" -o "$tool/key" \
    "$src/tools/bryair/key.c" "$net/sign.c" "$net/hash.c" "$net/base.c"

if [ "${1:-}" = key ]; then
	[ ! -e "$key" ] || die "$key is there already. Everyone's computers trust that one"
	(umask 077 && mkdir -p "$(dirname "$key")")
	"$tool/key" new "$key"
	"$tool/key" public "$key" >"$public"
	echo "The key is $key. Don't give it to anyone, and don't lose it."
	echo "The part that everyone may know is $public. Commit that one."
	exit 0
fi

work=${1:-$(dirname "$src")/bryairbsd-build}
[ -f "$work/root/METALOG" ] && [ -f "$work/bryairBSD.built" ] ||
    die "there is no system in $work. First run make-image.sh, without -i"
[ ! -e "$work/root/usr/sbin/bryair-install" ] ||
    die "that's the installer in $work. Run make-image.sh once more, without -i"
[ -r "$key" ] || die "the key $key isn't there. To make one: release.sh key"
"$tool/key" public "$key" | cmp -s - "$public" ||
    die "$public belongs to another key than $key"
cmp -s "$public" "$work/root/usr/share/keys/bryair/bryair.pub" ||
    die "the system in $work doesn't have that key yet. Run make-image.sh again"

read -r built name <"$work/bryairBSD.built"
index=$work/bryairBSD.index
python3 "$src/tools/bryair/release.py" -f "$work/bryairBSD.files" -t "$built" \
    -n "$name" "$work/root" "$index"
tail -c +65 "$index" >"$index.text"
"$tool/key" sign "$key" <"$index.text" >"$index.sum"
[ "$(wc -c <"$index.sum")" -eq 64 ] || die "that isn't a signature"
cat "$index.sum" "$index.text" >"$index.new"
mv "$index.new" "$index"
rm "$index.text" "$index.sum"
cat <<X
Done:
  $index
  $work/bryairBSD.files

To publish them, with the number of the newest release in place of NUMBER:
  gh release upload NUMBER $index $work/bryairBSD.files --clobber --repo TheBetaFish/bryairBSD
X
