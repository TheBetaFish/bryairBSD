#!/bin/sh
# SPDX-License-Identifier: 0BSD
# For LESSOPEN="|lesspipe.sh %s": less shows what's in packed files.

case "$1" in
*.gz|*.z|*.Z|*.bz2|*.xz|*.lzma|*.lz|*.lz4|*.zst|*.uu)
	exec bsdcat -- "$1" 2>/dev/null ;;
esac
