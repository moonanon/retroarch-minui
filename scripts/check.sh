#!/bin/sh
# The checks that need no screen: COL-3, COL-4, DRV-1, DRV-5 (files touched), DRV-7 and the build half of DRV-8.
# COL-3 needs paperplane-menu-minui beside this repo, or in PAPERPLANE.
# Build first: scripts/build.sh full, small and without.
. "$(dirname "$0")/common.sh"
bad=0
ok() { echo "ok    $1"; }
no() { echo "FAIL  $1"; bad=1; }
check() { name=$1; shift; if "$@"; then ok "$name"; else no "$name"; fi; }
has_driver() { nm "$BUILD/$1/retroarch" 2>/dev/null | grep -q ' menu_ctx_minui$'; }
lacks_driver() { [ -x "$BUILD/$1/retroarch" ] && ! has_driver "$1"; }
lacks_symbol() { ! nm "$BUILD/$1/retroarch" | grep -q " $2\$"; }

check "DRV-1 full has the driver" has_driver full
check "DRV-1 without has none" lacks_driver without
check "DRV-8 small has the driver" has_driver small
for d in menu_ctx_xmb menu_ctx_ozone menu_ctx_mui; do
	check "DRV-8 small has no $d" lacks_symbol small $d
done

t=$(mktemp -d "$BUILD/check.XXXXXX")
trap 'rm -rf "$t"' EXIT
"$ROOT/scripts/join.sh" "$t/a.c"
cp -r "$ROOT/src" "$ROOT/scripts" "$t/"
"$t/scripts/join.sh" "$t/b.c"
check "DRV-7 the same file from another folder" cmp -s "$t/a.c" "$t/b.c"

line=$(($(wc -l <"$t/src/driver.c") + 1))
echo 'int minui_deliberate_error = ;' >>"$t/src/driver.c"
"$t/scripts/join.sh" "$BUILD/full/menu/drivers/minui_check.c"
(cd "$BUILD/full" && gcc -fsyntax-only -DHAVE_CONFIG_H -DHAVE_MENU -I. -Ilibretro-common/include -Ideps menu/drivers/minui_check.c) 2>"$t/err" || true
rm -f "$BUILD/full/menu/drivers/minui_check.c"
check "DRV-7 an error names src/driver.c:$line" grep -q "^src/driver.c:$line:.*error" "$t/err"

git -C "$BUILD/full" diff --name-only "$RA_COMMIT" | LC_ALL=C sort >"$t/touched"
sed -n 's/^+++ b\///p' "$ROOT"/patches/*.patch | LC_ALL=C sort -u >"$t/listed"
check "DRV-5 only the patched files differ from RetroArch" cmp -s "$t/touched" "$t/listed"

gcc -Wall -o "$t/colours" "$ROOT/tests/colours.c" -lm
check "COL-4 every pair of colours can be read" "$t/colours"
paperplane=${PAPERPLANE:-$ROOT/../paperplane-menu-minui}
if [ -f "$paperplane/src/features/theme.c" ]; then
	gcc -DPAPERPLANE -I"$paperplane/src/features" -I"$paperplane/src/core" -I"$paperplane/src/chip/mainline" -o "$t/same" \
		"$ROOT/tests/colours.c" "$paperplane/src/features/theme.c" -lm
	check "COL-3 the colours are PaperPlane's" "$t/same"
else
	echo "skip  COL-3 no paperplane-menu-minui"
fi
exit $bad
