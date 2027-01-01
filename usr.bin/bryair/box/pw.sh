#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# In a box for installing, this is what pw(8) is. Some packages make a user or a
# group for a service. In somebody's own apps, everything runs as that person, so
# it's enough to say what there is already, and otherwise that all is well.

what= name= next=
for word; do
	if [ -n "$next" ]; then
		[ "$next" = name ] && name=$word
		next=
		continue
	fi
	case $word in
	usershow|userlookup) what=passwd ;;
	groupshow|grouplookup) what=group ;;
	user|group) kind=$word ;;
	show)
		what=group
		[ "$kind" = group ] || what=passwd
		;;
	-n|-u|-g) next=name ;;
	-q) ;;
	-[a-zA-Z]) next=other ;;
	-*) ;;
	*) [ -n "$name" ] || name=$word ;;
	esac
done
[ -n "$what" ] || exit 0
getent "$what" "$name" || {
	echo "pw: there's no $name" >&2
	exit 67
}
