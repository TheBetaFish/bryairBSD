#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Makes include/openssl/names.h from bryair.h: every function there gets a name of
# its own in the library. Run it in this directory after a change.
{
	echo '/* SPDX-License-Identifier: 0BSD */'
	echo '/* The names in the library. Made by names.sh from bryair.h. */'
	sed -e 's,/\*.*\*/,,' -e '/^#/d' -e '/^typedef/d' include/openssl/bryair.h |
	    grep -oE '\b[A-Za-z][A-Za-z0-9_]*\(' | tr -d '(' | sort -u |
	    grep -vE '^(void|int)$' | sed 's/.*/#define & bryair_&/'
} > names.tmp && mv names.tmp include/openssl/names.h
