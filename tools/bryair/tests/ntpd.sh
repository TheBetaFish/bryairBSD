#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Tries ntpd with clocks, servers and networks of all kinds that are made up: ntpd.c. Works
# on Linux too. With a word, only those that have it in their name, and with all messages.

set -e
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
${CC:-cc} -std=gnu11 -O1 -g -Wall -Wextra -Wno-unused-parameter -Wno-sign-compare \
    -fsanitize=address,undefined -fno-sanitize-recover=undefined \
    -o "$tmp/ntpd" "$here/ntpd.c" -lm
cd "$tmp"
./ntpd "$here/../../../contrib/tzdata/leap-seconds.list" "$@"
