#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Runs every line of compare.cases with the commands of two folders, and shows
# where their output, or what they return, isn't the same. It's for finding out
# if a command can take the place of another one, and which scripts it would
# surprise.
#
#	compare.sh /old/usr/bin:/old/bin /usr/libexec/toybox [command ...]
#
# Without commands it's all that the first folders have. What is printed to the
# standard error isn't compared, only whether there is something.

[ $# -ge 2 ] || { echo "usage: compare.sh folders folders [command ...]" >&2
	exit 2; }
here=$(cd "$(dirname "$0")" && pwd)
one=$1 two=$2
shift 2
work=$(mktemp -d) || exit 1
trap 'cd /; rm -r "${work:?}"' EXIT
mkdir "$work/1" "$work/2" "$work/fresh"

# The commands get folders of their own, so that $D/name works for all.
gather()
{
	echo "$1" | tr : '\n' | while read -r dir; do
		for file in "$dir"/*; do
			[ -e "$2/${file##*/}" ] || ln -s "$file" "$2/"
		done
	done
}
gather "$one" "$work/1"
gather "$two" "$work/2"

# The files that the cases use
(
	cd "$work/fresh" || exit
	mkdir -p d/x e1 q1/q2/q3
	ln -s d link
	ln -s f1 link2
	printf 'one two\nthree:four five\n\nlast line here\n' > f1
	printf 'A\nBB\n' > f2
	awk 'BEGIN { for (i = 1; i <= 40; i++) print i }' > f3
	printf 'a b\n\n  c d\nab\t x\n\n\nz\n' > f4
	cp f1 f5
	: > empty
	printf 'no\nnewline' > nonl
	dd if=/bin/ls of=bin1 bs=5000 count=1 2> /dev/null
	awk 'BEGIN { for (i = 1; i <= 100000; i++) print i }' > big
	printf 'a b\nb c\nc d\nx d\n' > pairs
	printf 'a b\nb a\nc a\n' > cyc
	printf 'a b c\n' > odd
	printf 'a\nb\nc\ne\n' > s1
	printf 'b\nc\nd\n' > s2
	printf 'B\nC\nD\n' > S2
	printf 'a\tb\tc\n\tx\nlong word here\ty\n' > tabs
	printf '        a       b  c\n' > sp
	printf 'a\na\nb\nA x\nB x\nc\nc\nC\n' > u
)

run()
{
	cd "$work" || exit
	[ ! -d now ] || rm -r now
	cp -RpP fresh now
	cd now || exit
	D=$work/$1 timeout 10 sh -c "umask 022; $command" < /dev/null \
	    > ../out.$1 2> ../error.$1
	echo "returns $?" >> ../out.$1
}

same=0 other=0
while IFS= read -r case; do
	# The first word is a command, unless one is called with $D.
	case $case in
	*\$D/*) command=$case name=${case#*\$D/} ;;
	*) command="\$D/$case" name=$case ;;
	esac
	name=${name%%[!a-z]*}
	[ -e "$work/1/$name" ] || continue
	if [ $# -gt 0 ]; then
		case " $* " in
		*" $name "*) ;;
		*) continue ;;
		esac
	fi
	run 1
	run 2
	cd "$work" || exit
	[ -s error.1 ] && a=yes || a=no
	[ -s error.2 ] && b=yes || b=no
	if cmp -s out.1 out.2 && [ $a = $b ]; then
		same=$((same + 1))
		continue
	fi
	other=$((other + 1))
	echo "$case"
	diff out.1 out.2 | head -8 | sed 's/^/	/'
	[ $a = $b ] || head -1 error.1 error.2 | sed 's/^/	/'
done < "$here/compare.cases"
echo "$same are the same, $other are not"
