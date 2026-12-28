#!/usr/bin/env bash
# SPDX-License-Identifier: 0BSD
#
# Regenerates generated/ from toybox.config and contrib/toybox. Run it by hand
# after changing either; the ordinary build only uses the results. It needs bash
# and a C compiler for the machine it runs on, and works on FreeBSD and Linux.

set -e
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
cp -R "$here/../../contrib/toybox/." "$work"
cd "$work"
export HOSTCC="${HOSTCC:-cc}" KCONFIG_CONFIG=.config
KCONFIG_ALLCONFIG="$here/toybox.config" bash scripts/genconfig.sh -n
NOBUILD=1 bash scripts/make.sh
for f in config.h flags.h globals.h help.h newtoys.h tags.h; do
	cp "generated/$f" "$here/generated/$f"
done
# The command names, for the Makefile.
"$HOSTCC" -I . scripts/install.c -o instlist
{
	echo "# Written by update.sh."
	echo "TOYS= \\"
	./instlist | tr ' ' '\n' | sed -e '/^$/d' -e 's/.*/	& \\/' | LC_ALL=C sort
	echo
	echo "TOYSRCS= \\"
	for t in $(sed -n 's/^CONFIG_\(.*\)=y$/\1/p' .config); do
		grep -lE "USE_$t\\((NEW|OLD)TOY" toys/*/*.c || :
	done | LC_ALL=C sort -u | sed 's/.*/	& \\/'
	echo
} > "$here/generated/toys.mk"
echo "Updated $here/generated. The leftovers are in $work."
