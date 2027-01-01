#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Tests update and bryair-apply on Linux, as root (for the owners of files), with a
# small system that's made up. "The power goes" after each of apply's steps in turn.
set -u
top=$(cd "$(dirname "$0")/../../.." && pwd -P)
src=$top/usr.bin/bryair
dir=$(mktemp -d) || exit 1
trap 'rm -rf "${dir:?}"' EXIT
cd "$dir" || exit 1
bad=0

check() {
	if [ "$2" = "$3" ]; then
		echo "ok    $1"
	else
		echo "WRONG $1: \"$3\", not \"$2\""
		bad=1
	fi
}

flags="-std=c11 -D_GNU_SOURCE -g -Wall -Wextra -Werror -I$src/common"
net=$src/net
cc $flags -I"$net" -fsanitize=address,undefined -o update "$src"/update/*.c \
    "$net"/*.c "$src/common/swap.c" || exit 1
cc $flags -I"$net" -o key-tool "$top/tools/bryair/key.c" "$net/sign.c" \
    "$net/hash.c" "$net/base.c" || exit 1
cc $flags -fsanitize=address,undefined -o apply "$src/apply/apply.c" \
    "$src/common/swap.c" || exit 1
cc $flags -o apply-cut "$src/apply/apply.c" "$src/common/swap.c" || exit 1
cat >cut.c <<'X'
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>
static void step(void)
{
	static int n;
	const char *s = getenv("CUT");
	if (s != NULL && ++n > atoi(s))
		_exit(77);
}
#define CUT(type, name, args, pass) type name args { \
	static type (*real) args; \
	if (!real) real = dlsym(RTLD_NEXT, #name); \
	step(); return real pass; }
CUT(int, rename, (const char *a, const char *b), (a, b))
CUT(int, link, (const char *a, const char *b), (a, b))
CUT(int, unlink, (const char *a), (a))
CUT(int, rmdir, (const char *a), (a))
CUT(int, mkdir, (const char *a, mode_t m), (a, m))
CUT(int, chown, (const char *a, uid_t u, gid_t g), (a, u, g))
X
cc -shared -fPIC -o cut.so cut.c -ldl || exit 1

# put FOLDER PATH MODE TEXT
put() {
	mkdir -p "$1/$(dirname "$2")"
	printf '%s\n' "$4" >"$1/$2"
	chmod "$3" "$1/$2"
	echo "./$2 type=file uname=root gname=wheel mode=0$3" >>"$1/METALOG"
}
system() {	# FOLDER: what both versions have
	mkdir -p "$1/etc"
	: >"$1/METALOG"
	put "$1" etc/master.passwd 600 "root::0:0::0:0:Boss:/root:/bin/sh"
	put "$1" etc/group 644 "wheel:*:0:root"
	sed -i '$!d' "$1/METALOG"
}
system one
put one lib/libc 444 "libc 1"
put one bin/ls 555 "ls"
put one bin/old 555 "old"
put one sbin/su 4555 "su 1"
put one etc/mine 644 "mine 1"
put one etc/theirs 644 "theirs 1"
put one etc/taken 644 "taken 1"
put one boot/kernel/kernel 555 "kernel 1"
put one boot/kernel/sound.ko 555 "sound"
echo "./lib/libc.so type=link uname=root gname=wheel mode=0755 link=libc" >>one/METALOG
ln -s libc one/lib/libc.so
ln one/bin/ls one/bin/dir
echo "./bin/dir type=file uname=root gname=wheel mode=0555" >>one/METALOG
system two
put two lib/libc 444 "libc 2"
put two lib/libnew 444 "libnew"
put two bin/ls 555 "ls 2"
put two sbin/su 4555 "su 2"
put two "usr/new folder/file" 640 "new"
put two etc/mine 644 "mine 2"
put two etc/theirs 644 "theirs 2"
put two etc/taken 644 "taken 2"
put two boot/kernel/kernel 555 "kernel 2"
put two boot/kernel/sound.ko 555 "sound"
sed -i 's/new folder/new\\040folder/' two/METALOG
printf '%s\n' './usr/new\040folder type=dir uname=root gname=wheel mode=0750' \
    >>two/METALOG
echo "./lib/libc.so type=link uname=root gname=wheel mode=0755 link=libnew" >>two/METALOG
ln -s libnew two/lib/libc.so
ln two/bin/ls two/bin/dir
ln two/bin/ls two/bin/vdir
for f in dir vdir; do
	echo "./bin/$f type=file uname=root gname=wheel mode=0555" >>two/METALOG
done

./key-tool new key || exit 1
./key-tool new other-key || exit 1
release() {	# FOLDER SECONDS KEY TO
	mkdir -p "$4"
	python3 "$top/tools/bryair/release.py" -f "$4/bryairBSD.files" -t "$2" \
	    -n "$1" "$1" "$4/list" >/dev/null || exit 1
	tail -c +65 "$4/list" >"$4/text"
	./key-tool sign "$3" <"$4/text" >"$4/sum" || exit 1
	cat "$4/sum" "$4/text" >"$4/bryairBSD.index"
}
release one 1000 key from-one
release two 2000 key from-two
release two 2000 other-key from-other

# A computer that has the first one, with some things changed by its user
mkdir -p base/var/db/update base/var/run base/usr/share/keys/bryair base/etc
cp -a one/. base/
rm base/METALOG base/etc/taken
echo "changed" >base/etc/theirs
echo "users" >base/etc/master.passwd
cp from-one/list base/var/db/update/index
./key-tool public key >base/usr/share/keys/bryair/a.pub
echo "from = $dir/from-two/" >base/etc/update.conf
mkdir base/home
echo "precious" >base/home/file

# What a system looks like, apart from what updates keep for themselves
look() {
	(cd "$1" && find . \( -path ./var -o -path ./etc/update.conf -o \
	    -path ./boot/kernel.old \) -prune -o -printf '%p %m %U %l %y ' \
	    \( -type f -exec md5sum {} \; -o -printf '\n' \) | sort)
}
says() { sed -n "s/^$2=//p" "$1/var/run/bryair/update"; }
fresh() { rm -rf "$1"; cp -a base "$1"; }
step() { head -c 8 "$1/var/db/update/step" | tr -d ' '; }

fresh a
sed -i "s/from-two/from-other/" a/etc/update.conf
./update -r a get >/dev/null 2>&1
check "one that someone else signed isn't taken" "failed none" \
    "$(says a state) $([ -e a/var/db/update/new ] || echo none)"
fresh a
printf 'X' | dd of=from-two/bryairBSD.index bs=1 seek=100 conv=notrunc 2>/dev/null
./update -r a get >/dev/null 2>&1
check "nor one that's damaged" failed "$(says a state)"
cat from-two/sum from-two/text >from-two/bryairBSD.index
fresh a
sed -i "s/from-two/from-one/" a/etc/update.conf
./update -r a get >/dev/null
check "the same version is no update" newest "$(says a state)"
cp from-two/list a/var/db/update/index
./update -r a get >/dev/null
check "nor is an older one" newest "$(says a state)"
fresh a
cp from-two/bryairBSD.files files
printf 'XXXX' | dd of=from-two/bryairBSD.files bs=1 seek=30 conv=notrunc 2>/dev/null
look a >before
./update -r a get >/dev/null 2>&1
look a >after
check "files that are damaged aren't taken" "failed none" \
    "$(says a state) $([ -e a/var/db/update/new ] || echo none)"
check "and nothing is different then" "" "$(diff before after)"
cp files from-two/bryairBSD.files
rm -rf a/usr/share/keys
./update -r a check >/dev/null 2>&1
check "without a key nobody is trusted" nokey "$(says a state)"

fresh a
./update -r a check >/dev/null
check "there's a newer one" "found 2000" "$(says a state) $(says a there)"
check "it only looked" "" "$(ls a/var/db/update | grep -v index)"
./update -r a get >/dev/null
look a >after
check "it's ready" "ready ready" "$(says a state) $(step a)"
check "and nothing is different yet" "" "$(diff before after)"
rm -rf prepared
cp -a a prepared
./apply -r a 2>/dev/null
check "it's in its place" trying "$(step a)"
look a >good
check "the new files" "libc 2, libnew, new, mine 2, libnew" \
    "$(cat a/lib/libc), $(cat a/lib/libnew), $(cat "a/usr/new folder/file"), $(
    cat a/etc/mine), $(readlink a/lib/libc.so)"
check "permissions" "4555 640 750" "$(stat -c %a a/sbin/su \
    "a/usr/new folder/file" "a/usr/new folder" | xargs)"
check "three names of one file" 3 "$(stat -c %h a/bin/vdir)"
check "what people changed is as it was" "changed, users, precious, " \
    "$(cat a/etc/theirs), $(cat a/etc/master.passwd), $(cat a/home/file), $(
    cat a/etc/taken 2>/dev/null)"
check "what's left out is gone" "" "$(ls a/bin | grep old)"
check "the kernel before is still there" "kernel 1, sound" \
    "$(cat a/boot/kernel.old/kernel), $(cat a/boot/kernel.old/sound.ko)"
./update -r a get >/dev/null 2>&1
check "no other one before this has worked" "trying failed" \
    "$(step a) $(says a state)"
./update -r a worked
check "it works" good "$(step a)"
./update -r a get >/dev/null
check "now it's the newest" newest "$(says a state)"
rm -rf applied
cp -a a applied
./update -r a undo >/dev/null
./apply -r a 2>/dev/null
look a >after
check "it's undone" "undone" "$(step a)"
check "and all is as before" "" "$(diff before after)"
./update -r a started
./update -r a auto >/dev/null
check "it isn't taken again by itself" "found" "$(says a state)"
check "but the list is the old one again" "" \
    "$(cmp from-one/list a/var/db/update/index)"
./update -r a get >/dev/null
check "only if someone asks for it" "ready" "$(step a)"

# Is every file there that the system can't be without?
whole() {
	for f in lib/libc lib/libc.so bin/ls bin/dir sbin/su boot/kernel/kernel; do
		[ -s "$1/$f" ] || echo "$f is missing after $2"
	done
}
# The power goes after N steps, and again after N more, and then it can finish.
cuts() {	# FROM GOOD STEP
	n=0
	while :; do
		rm -rf cut
		cp -a "$1" cut
		CUT=$n LD_PRELOAD=./cut.so ./apply-cut -r cut 2>/dev/null
		[ $? = 77 ] || break
		whole cut $n
		CUT=$n LD_PRELOAD=./cut.so ./apply-cut -r cut 2>/dev/null
		whole cut "$n twice"
		# It's only asked to go on while it isn't done.
		./apply -r cut 2>/dev/null
		[ "$(step cut)" = "$3" ] || echo "$(step cut) after $n"
		look cut | diff "$2" - || echo "different after $n"
		n=$((n + 1))
	done
	echo "$n" >steps
}
check "the power goes while it's put in place" "" "$(cuts prepared good trying)"
echo "      (after each of $(cat steps) steps)"
./update -r applied undo >/dev/null
check "the power goes while it's undone" "" "$(cuts applied before undone)"
echo "      (after each of $(cat steps) steps)"

# A file can't be replaced, as a folder is in its place
rm -rf a
cp -a prepared a
rm a/sbin/su
mkdir -p a/sbin/su/folder
./apply -r a 2>/dev/null
rm -rf a/sbin/su
cp -a one/sbin/su a/sbin/
look a >after
check "if it can't be put in place, all is as before" "failed " \
    "$(step a) $(diff before after)"
exit $bad
