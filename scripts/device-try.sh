#!/bin/sh
# Tries the build of device-build.sh on a PaperPlane handheld: device-try.sh on|off|remove|status root@<address>
#   on       copies it to GAMES/PaperPlane/minui and puts it in place of PaperPlane's RetroArch until the device restarts
#   off      puts PaperPlane's own back at once
#   remove   does that and deletes the folder
# Nothing of PaperPlane or its settings is changed: the files are mounted over the read-only ones. SSH is the ssh command to use.
. "$(dirname "$0")/common.sh"
[ $# = 2 ] || die "usage: device-try.sh on|off|remove|status root@<address>"
SSH=${SSH:-ssh}
to() { $SSH "$host" "$@"; }
host=$2
out=$BUILD/device/out/retroarch

# In a mount, "over" is the folder or file that ours lies on.
remote='
set -eu
new=/mnt/games/PaperPlane/minui
root=/frontend/paperplane
over="retroarch retroarch.cfg retroarch-protected.cfg assets"
grep -q "^ID=paperplane" /etc/os-release || { echo "this is not PaperPlane" >&2; exit 1; }
grep -q " /mnt/games " /proc/mounts || { echo "GAMES is not mounted" >&2; exit 1; }
is_on() { grep -q " $root/$1 " /proc/mounts; }
off() { for f in $over; do while is_on $f; do umount -l "$root/$f"; done; done; }
'
case $1 in
on)
	[ -x "$out" ] || die "$out is not built, run scripts/device-build.sh"
	to "$remote"'off; mkdir -p "$new/assets"; cp -r "$root/assets/." "$new/assets/"; mkdir -p "$new/assets/minui" "$new/assets/xmb/monochrome"'
	copy() { # local file, name in the folder; left alone when it is the same already
		sum=$(md5sum <"$1" | cut -d' ' -f1)
		[ "$(to "md5sum 2>/dev/null </mnt/games/PaperPlane/minui/$2 | cut -d' ' -f1")" = "$sum" ] && return
		to "cat >/mnt/games/PaperPlane/minui/$2.new && mv /mnt/games/PaperPlane/minui/$2.new /mnt/games/PaperPlane/minui/$2" <"$1"
		[ "$(to "md5sum </mnt/games/PaperPlane/minui/$2 | cut -d' ' -f1")" = "$sum" ] || die "$2 was not copied whole"
	}
	copy "$out" retroarch
	copy "$ROOT/assets/minui/BPreplayBold.ttf" assets/minui/BPreplayBold.ttf
	copy "$ROOT/assets/minui/OFL-BPreplay.txt" assets/minui/OFL-BPreplay.txt
	copy "$ASSETS/xmb/monochrome/font.ttf" assets/xmb/monochrome/font.ttf
	to "$remote"'
for f in retroarch.cfg retroarch-protected.cfg; do
	sed "s/^menu_driver = .*/menu_driver = \"minui\"/" "$root/$f" >"$new/$f"
	grep -q "^menu_driver = \"minui\"" "$new/$f"
done
sync
"$new/retroarch" --version >/dev/null 2>&1 || { echo "it does not start on the device" >&2; exit 1; }
trap "off" EXIT
for f in $over; do mount --bind "$new/$f" "$root/$f"; done
trap - EXIT
echo "on, until the device restarts"'
	;;
off) to "$remote"'off; echo off' ;;
remove) to "$remote"'off; rm -rf "$new"; echo "off, and removed"' ;;
status) to "$remote"'for f in $over; do is_on $f && echo "$f: minui" || echo "$f: PaperPlane"; done' ;;
*) die "unknown: $1" ;;
esac
