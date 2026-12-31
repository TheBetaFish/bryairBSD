#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# wifi: turn Wi-Fi on or off, or get the firmware that a card needs. The desktop
# runs this as root. /etc/rc.conf.d/network says how each card is used.

on()
{
	sysrc wifi_enable=YES || return 1
	for card in $(sysctl -n net.wlan.devices); do
		/etc/pccard_ether "$card" startchildren
	done
}

off()
{
	for name in $(ifconfig -g wlan); do
		service netif stop "$name"
		ifconfig "$name" destroy 2>/dev/null	# if that is still there
	done
	sysrc wifi_enable=NO
}

firmware()
{
	fwget pci usb && return
	# These are only there once pkg itself is.
	echo "wifi: fwget didn't work"
	return 1
}

[ "$(id -u)" = 0 ] || { echo "wifi: only root can do this" >&2; exit 1; }
echo "== $(date) wifi $1"
case $1 in
on|off|firmware) "$1" ;;
*) echo "usage: wifi on | off | firmware" >&2; exit 2 ;;
esac
