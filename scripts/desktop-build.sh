#!/bin/sh
# Builds RetroArch with minui for the downloads: desktop-build.sh linux|windows
# Needs docker. The result is build/<system>/retroarch or retroarch.exe, for 64-bit PCs.
. "$(dirname "$0")/common.sh"
system=${1:-}
common="--enable-rgui --enable-xmb --enable-ozone --enable-minui --disable-materialui --disable-qt --disable-ffmpeg --disable-discord --disable-cg --disable-sdl --disable-sdl2"
case $system in
linux)   flags="$common --disable-mpv --disable-jack --disable-oss --disable-ssa --disable-pipewire --disable-xscrnsaver --disable-libusb --disable-systemd --disable-v4l2 --enable-builtinzlib"
         bin=retroarch host= ;;
windows) flags="$common --host=x86_64-w64-mingw32 --disable-freetype --disable-d3d12 --disable-xaudio" # MinGW cannot link the last two
         bin=retroarch.exe host=x86_64-w64-mingw32- ;;
*)       die "linux or windows?" ;;
esac
"$ROOT/scripts/fetch.sh"
image=retroarch-minui-desktop
docker build -q -t $image "$ROOT/scripts/desktop" >/dev/null

tree=$BUILD/$system
[ -d "$tree/.git" ] || git -c advice.detachedHead=false clone -q --shared "$BUILD/retroarch" "$tree"
patches=$(cat "$ROOT"/patches/*.patch | sha256sum)
if [ "$patches" != "$(cat "$tree/.minui-patches" 2>/dev/null)" ]; then
	git -C "$tree" reset -q --hard "$RA_COMMIT"
	git -C "$tree" clean -qfdx
	git -C "$tree" apply "$ROOT"/patches/*.patch
	echo "$patches" >"$tree/.minui-patches"
fi
"$ROOT/scripts/join.sh" "$tree/menu/drivers/minui.c"
cat >"$tree/.minui-build.sh" <<IN
set -eu
cd /tree
export CROSS_COMPILE=$host
[ -z "$host" ] || export CC=${host}gcc-posix CXX=${host}g++-posix LDFLAGS="-static"
if [ ! -f config.mk ] || [ "$flags" != "\$(cat .minui-flags 2>/dev/null)" ]; then
	./configure $flags >configure.log 2>&1 || { tail -20 configure.log; exit 1; }
	echo "$flags" >.minui-flags
fi
make -j${JOBS:-$(nproc)} >make.log 2>&1 || { grep -E 'error|undefined' make.log | head -30; exit 1; }
IN
docker run --rm --user "$(id -u):$(id -g)" --network none -e HOME=/tmp -v "$tree:/tree" $image sh /tree/.minui-build.sh ||
	die "the build failed, see $tree/make.log"
file "$tree/$bin"
