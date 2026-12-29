#!/bin/sh
# Builds RetroArch with the driver: build.sh [full|small|without|asan]
#   full     RGUI, XMB, Ozone and minui (default)
#   small    RGUI and minui only, and fonts drawn without FreeType, as on PaperPlane
#   without  RGUI, XMB and Ozone, patched but with minui off
#   asan     full, with AddressSanitizer
# Each has its own tree, build/<name>. JOBS sets how many compilers run at once.
. "$(dirname "$0")/common.sh"
kind=${1:-full}
menus="--enable-rgui --disable-materialui"
sanitizer=
case $kind in
full)    menus="$menus --enable-xmb --enable-ozone --enable-minui" ;;
small)   menus="$menus --disable-xmb --disable-ozone --enable-minui --disable-freetype" ;;
without) menus="$menus --enable-xmb --enable-ozone --disable-minui" ;;
asan)    menus="$menus --enable-xmb --enable-ozone --enable-minui"; sanitizer=address ;;
*)       die "unknown build: $kind" ;;
esac
if [ "$kind" = asan ] && ! echo 'int main(void){return 0;}' | gcc -fsanitize=address -x c - -o /dev/null 2>/dev/null; then
	export CC=clang CXX=clang++ # gcc is there without its sanitizer library
fi
flags="$menus --enable-command --disable-qt --disable-ffmpeg --disable-mpv --disable-discord --disable-cg --disable-jack"
tree=$BUILD/$kind

"$ROOT/scripts/fetch.sh"
[ -d "$tree/.git" ] || git -c advice.detachedHead=false clone -q --shared "$BUILD/retroarch" "$tree"

patches=$(cat "$ROOT"/patches/*.patch | sha256sum)
if [ "$patches" != "$(cat "$tree/.minui-patches" 2>/dev/null)" ]; then
	git -C "$tree" reset -q --hard "$RA_COMMIT"
	git -C "$tree" apply "$ROOT"/patches/*.patch
	echo "$patches" >"$tree/.minui-patches"
	rm -f "$tree/config.mk"
fi
"$ROOT/scripts/join.sh" "$tree/menu/drivers/minui.c"

cd "$tree"
if [ ! -f config.mk ] || [ "$flags" != "$(cat .minui-flags 2>/dev/null)" ]; then
	# shellcheck disable=SC2086
	./configure $flags >configure.log 2>&1 || { tail -20 configure.log >&2; die "configure failed"; }
	echo "$flags" >.minui-flags
fi
make -j"${JOBS:-$(nproc)}" SANITIZER=$sanitizer >make.log 2>&1 || {
	grep -E 'error|Error|undefined' make.log | head -30 >&2
	die "make failed, see $tree/make.log"
}
grep 'src/.*warning' make.log || true
echo "$tree/retroarch"
