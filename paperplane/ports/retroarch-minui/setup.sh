#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Run from PaperPlane's Ports list by "Install RetroArch MinUI.sh" and "Remove RetroArch MinUI.sh", as root.
# PaperPlane runs what is in PaperPlane/dev on the system card when pp_dev=1 is on the kernel's command line. "install" puts
# this RetroArch and its settings there and turns that on; "remove" takes them away. Both count from the next start.
# Output: PaperPlane/logs/ports. Exit 127 is what makes PaperPlane show an error.
here=$(cd "$(dirname "$0")" && pwd)
root=${MINUI_TEST_ROOT:-}
conf=$root/boot/extlinux/extlinux.conf
theirs=$root/frontend/paperplane
pp=$root/mnt/games/PaperPlane
files="retroarch retroarch.cfg retroarch-protected.cfg retroarch-defaults.cfg"

fail() { echo "FAILED: $*"; exit 127; }

switch() { # on|off
	[ "$(grep -c '^  APPEND ' "$conf")" = 1 ] || fail "$conf is not as expected; nothing changed"
	if grep -q '^  APPEND .* pp_dev=1\( \|$\)' "$conf"; then now=on; else now=off; fi
	[ "$now" = "$1" ] && return
	mount -o remount,rw "$root/" || fail "the system partition can't be written"
	trap 'sync; mount -o remount,ro "$root/"' EXIT
	[ -e "$conf.orig" ] || cp -p "$conf" "$conf.orig" || fail "no backup of the startup file; nothing changed"
	sed 's/ pp_dev=1//' "$conf" >"$conf.new" || fail "startup file not written"
	[ "$1" = off ] || sed -i '/^  APPEND /s/$/ pp_dev=1/' "$conf.new" || fail "startup file not written"
	[ "$(wc -l <"$conf.new")" = "$(wc -l <"$conf")" ] || { rm -f "$conf.new"; fail "the new startup file came out short; nothing changed"; }
	sync
	mv "$conf.new" "$conf" || fail "startup file not replaced"
}

# minui is the default in the settings and in what they are compared with when saved. The protected settings, which win over
# saved ones, say nothing about the menu, so that another one chosen in Settings > Drivers > Menu stays.
# rgui_show_start_screen: PaperPlane leaves it out, and RetroArch then saves its settings, with a message, at every start.
settings() {
	assets=/mnt/games/PaperPlane/retroarch-minui/assets
	for f in retroarch.cfg retroarch-defaults.cfg; do
		{ grep -vE '^(menu_driver|assets_directory|rgui_show_start_screen) = ' "$theirs/$f" &&
			printf 'menu_driver = "minui"\nassets_directory = "%s"\nrgui_show_start_screen = "false"\n' "$assets"; } >"$pp/dev/$f.new" || return 1
	done
	grep -vE '^(menu_driver|assets_directory) = ' "$theirs/retroarch-protected.cfg" >"$pp/dev/retroarch-protected.cfg.new"
}

case ${1:-} in
install)
	grep -q 'allwinner,sun50i-h700' "$root/proc/device-tree/compatible" || fail "this is for H700 devices only"
	grep -qx 'VERSION=0.2.0' "$root/etc/paperplane-release" || fail "this is for PaperPlane v0.2.0 only"
	(cd "$here" && sha256sum -c files.sha256) || fail "a file is missing or damaged: copy the files to the card again"
	mkdir -p "$pp/dev" "$pp/retroarch-minui/assets" || fail "no folder on the system card"
	cp -r "$theirs/assets/." "$here/assets/." "$pp/retroarch-minui/assets/" || fail "fonts not copied: is the system card full?"
	cp "$here/retroarch" "$pp/dev/retroarch.new" && settings && sync && cmp "$here/retroarch" "$pp/dev/retroarch.new" || {
		for f in $files; do rm -f "$pp/dev/$f.new"; done
		fail "RetroArch not copied: is the system card full?"
	}
	for f in $files; do mv "$pp/dev/$f.new" "$pp/dev/$f" || fail "$f not replaced"; done
	switch on
	echo "Installed. Restart to use it."
	;;
remove)
	for f in $files; do rm -f "$pp/dev/$f"; done
	rm -rf "$pp/retroarch-minui"
	# MinUI Style's menu needs the switch too.
	[ -e "$pp/dev/pp-menu" ] || switch off
	echo "Removed. Restart for PaperPlane's own RetroArch."
	;;
*) fail "usage: setup.sh install|remove" ;;
esac
