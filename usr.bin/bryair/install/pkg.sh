#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Where install(1) gets apps from: FreeBSD's packages, with pkg(8).
#
# This runs in a box as the user, whose own apps are in /usr/local, or as root for
# everyone's. install(1) says what a source has to answer to.

PATH=/sbin:/bin:/usr/sbin:/usr/bin:/usr/local/sbin:/usr/local/bin
export PATH ASSUME_ALWAYS_YES=yes HANDLE_RC_SCRIPTS=no
FROM=FreeBSD-ports
LOG=/var/log/install.log
FONTS=/usr/share/fonts/bryair/fonts.conf

if [ "$(id -u)" != 0 ]; then
	export INSTALL_AS_USER=yes
	mkdir -p /var/db /var/log /var/cache /var/run /var/tmp /usr/local/lib
fi

fail()
{
	echo "install: $*" >&2
	exit 1
}

# Libraries are found with a list of folders. In a box it's this one, as
# ldconfig's usual one leaves out what isn't root's.
libraries()
{
	[ "$(id -u)" != 0 ] || return 0
	ldconfig -i -f /var/db/box.hints /lib /usr/lib /usr/local/lib \
	    /usr/local/lib/compat/pkg \
	    $(cat /usr/local/libdata/ldconfig/* 2>/dev/null | sort -u) \
	    2>/dev/null
}

# The system's own say which fonts there are and when to use them. Programs look
# for that among the apps, and in a box those are the user's.
fonts()
{
	[ "$(id -u)" != 0 ] && [ -r $FONTS ] || return 0
	mkdir -p /usr/local/etc/fonts/conf.d
	cmp -s $FONTS /usr/local/etc/fonts/conf.d/59-bryair.conf ||
	    cp $FONTS /usr/local/etc/fonts/conf.d/59-bryair.conf
}

# Runs pkg and shows how far it is. All it says goes to the log. It's read word by
# word, as the rest of a line only comes when that part is done.
run()
{
	: > $LOG || exit 1
	{ pkg "$@" 2>&1; echo $? > $LOG.end; } | tee $LOG |
	    awk -v tty="$TTY" -v RS=' ' '
	BEGIN {
		say["Fetching"] = "Getting"
		say["Deinstalling"] = "Removing"
		say["Installing"] = say["Reinstalling"] = "Unpacking"
		say["Upgrading"] = say["Extracting"] = "Unpacking"
	}
	tty {
		n = split($0, words, "\n")
		for (i = 1; i <= n; i++) {
			word = words[i]
			if (word ~ /[0-9]+\/[0-9]+\]$/) {
				at = word
				gsub(/[^0-9\/]/, "", at)
				sub("/", " of ", at)
				verb = ""
			} else if (at != "" && word in say)
				verb = say[word]
			else if (verb != "" && word != "") {
				sub(/:$/, "", word)
				sub(/[.]+$/, "", word)
				sub(/\.pkg$/, "", word)
				sub(/~.*$/, "", word)
				new = verb " " word " (" at ")"
				if (new != old) {
					printf "\r\033[K  %s", new
					fflush()
				}
				old = new
				at = verb = ""
			}
		}
	}
	END { if (tty) printf "\r\033[K" }'
	[ "$(cat $LOG.end)" != 0 ] || return 0
	echo "install: this went wrong. The end of $LOG:" >&2
	tail -n 12 $LOG | sed 's/^/    /' >&2
	return 1
}

# The first time, pkg itself has to be fetched.
ready()
{
	fonts
	if ! pkg -N >/dev/null 2>&1; then
		echo "Setting up for the first time..."
		pkg bootstrap -y > $LOG 2>&1 || {
			tail -n 5 $LOG >&2
			fail "couldn't get pkg. Is there a network?"
		}
		libraries
	fi
	/usr/libexec/bryair/openssl get /usr/local/sbin/pkg-static > $LOG 2>&1 || tail -n 5 $LOG >&2
	[ -z "$TTY" ] || printf '  Looking at the list of apps'
	pkg update -q -r $FROM > $LOG 2>&1
	good=$?
	[ -z "$TTY" ] || printf '\r\033[K'
	[ $good = 0 ] || {
		tail -n 5 $LOG >&2
		fail "couldn't get the list of apps. Is there a network?"
	}
}

# Every one has to be there, by its name.
check()
{
	for name; do
		[ -n "$(pkg rquery -U -r $FROM -e "%n = $name" %n)" ] && continue
		echo "install: there's no app called \"$name\"." >&2
		like=$(pkg rquery -U -r $FROM -g "$name*" %n 2>/dev/null |
		    sort -u | head -n 8)
		[ -z "$like" ] || echo "These are close:" $like >&2
		exit 1
	done
}

if [ -t 1 ]; then TTY=1; else TTY=; fi
verb=$1
[ $# = 0 ] || shift

case $verb in
ready)	# only for other parts of the system
	ready
	;;
plan)
	ready
	check "$@"
	pkg install -n -U -r $FROM "$@" > $LOG 2>&1
	new=$(awk '/to be INSTALLED:/ { on = 1; next } /^$/ { on = 0 } on' $LOG |
	    wc -l)
	if [ "$new" -eq 0 ] && ! grep -q "to be UPGRADED\|to be REINSTALLED" \
	    $LOG; then
		grep -q "already installed" $LOG || {
			tail -n 12 $LOG >&2
			exit 1
		}
		pkg set -y -A 0 "$@" >/dev/null 2>&1
		echo "That's all there already."
		exit 3
	fi
	for name; do
		pkg rquery -U -r $FROM -e "%n = $name" "%n %v: %c"
	done
	needs=$((new - $#))
	[ $needs -le 0 ] || echo "They need $needs more, which come with them." |
	    if [ $# = 1 ]; then sed 's/^They need/It needs/;s/with them/with it/'
	    else cat; fi
	sed -n -e 's/^The process will require \(.*\) more space\.$/Space: \1/p' \
	    -e 's/^\(.*\) to be downloaded\.$/To get: \1/p' $LOG
	;;
add)
	run install -U -r $FROM "$@" || exit 1
	pkg set -y -A 0 "$@" >/dev/null 2>&1
	libraries
	;;
has)	# What only came along with an app isn't one to remove by itself.
	for name; do
		[ -n "$(pkg query -e "%a = 0 && %n = $name" %n 2>/dev/null)" ] ||
		    fail "$name isn't installed"
	done
	;;
remove)	# It never takes other apps along: what they need stays.
	pkg set -y -A 1 "$@" > $LOG 2>&1 || {
		tail -n 5 $LOG >&2
		exit 1
	}
	run autoremove || {
		pkg set -y -A 0 "$@" >/dev/null 2>&1
		exit 1
	}
	libraries
	for name; do
		! pkg info -e "$name" || echo "$name stays, as other apps" \
		    "need it. It goes when they do."
	done
	;;
update)
	ready
	run upgrade -U -r $FROM
	status=$?
	/usr/libexec/bryair/openssl new /usr/local/sbin/pkg-static > $LOG 2>&1 || tail -n 5 $LOG >&2
	libraries
	exit $status
	;;
list)
	pkg -N >/dev/null 2>&1 || { echo "There are no apps yet."; exit 0; }
	pkg query -e "%a = 0 && %n != pkg && %n != bryair-openssl" "%n	%v	%c" | sort |
	    awk -F '\t' '{ printf "%-24s %-14s %s\n", $1, $2, $3 }'
	;;
find)	# those with it in their name come first
	ready
	pkg rquery -U -r $FROM -a "%n	%c" | sort -u | WORD=$1 awk -F '\t' '
	BEGIN { word = tolower(ENVIRON["WORD"]) }
	index(tolower($1), word) { printf "%-32s %s\n", $1, $2; n++; next }
	index(tolower($2), word) { more[++m] = sprintf("%-32s %s", $1, $2) }
	END {
		for (i = 1; i <= m; i++)
			print more[i]
		exit n + m == 0
	}' || fail "nothing has \"$1\" in its name or in what it's for"
	;;
files)
	pkg -N >/dev/null 2>&1 || exit 0
	# What can be started: programs, and entries for menus. An app that has
	# none only stands for others, and has theirs.
	of()
	{
		pkg query %Fp "$1" | grep -E '^/usr/local/(s?bin|share/applications)/[^/]+$' |
		    grep -v '/share/applications/[^/]*[.]\(cache\|list\)$'
	}
	pkg query -e "%a = 0 && %n != pkg && %n != bryair-openssl" %n | while read -r name; do
		files=$(of "$name")
		[ -n "$files" ] || files=$(pkg query %dn "$name" |
		    while read -r other; do of "$other"; done)
		[ -z "$files" ] || echo "$files" | sed "s|^|$name |"
	done
	;;
*)
	fail "$verb: this source doesn't know that"
	;;
esac
