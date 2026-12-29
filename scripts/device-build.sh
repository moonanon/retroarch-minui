#!/bin/sh
# Builds RetroArch for PaperPlane's H700 handhelds, as PaperPlane does, with minui added: device-build.sh
# Its patches and options are read from the paperplane repo in PAPERPLANE_OS. Needs docker. The result is build/device/out.
. "$(dirname "$0")/common.sh"
PAPERPLANE_OS=${PAPERPLANE_OS:-$ROOT/../paperplane-os/paperplane}
theirs=$PAPERPLANE_OS/packages/retroarch
[ -f "$theirs/variants.sh" ] || die "no $theirs/variants.sh, set PAPERPLANE_OS"
"$ROOT/scripts/fetch.sh"
image=retroarch-minui-device
docker build -q -t $image "$ROOT/scripts/device" >/dev/null

tree=$BUILD/device/tree
out=$BUILD/device/out
mkdir -p "$out"
[ -d "$tree/.git" ] || git -c advice.detachedHead=false clone -q --shared "$BUILD/retroarch" "$tree"
patches=$(cat "$theirs"/patches/*.patch "$ROOT"/patches/*.patch | sha256sum)
if [ "$patches" != "$(cat "$tree/.minui-patches" 2>/dev/null)" ]; then
	git -C "$tree" reset -q --hard "$RA_COMMIT"
	git -C "$tree" clean -qfdx
	for p in "$theirs"/patches/[0-9]*.patch "$ROOT"/patches/*.patch; do
		patch -d "$tree" -p1 -s -F0 <"$p" || die "$p does not apply"
	done
	echo "$patches" >"$tree/.minui-patches"
fi
"$ROOT/scripts/join.sh" "$tree/menu/drivers/minui.c"

. "$theirs/variants.sh"
flags="$(ra_flags ship) --enable-minui"
cat >"$out/build.sh" <<IN
set -eu
cd /tree
export CROSS_COMPILE=aarch64-linux-gnu- PKG_CONF_PATH=pkg-config PKG_CONFIG_LIBDIR=/usr/lib/aarch64-linux-gnu/pkgconfig:/usr/share/pkgconfig
export CFLAGS="-O2 -mcpu=cortex-a53 -pipe -ffunction-sections -fdata-sections"
export CXXFLAGS="\$CFLAGS" LDFLAGS="-Wl,--gc-sections"
flags="$(echo $flags)"
if [ ! -f config.mk ] || [ "\$flags" != "\$(cat .minui-flags 2>/dev/null)" ]; then
	./configure --host=aarch64-linux-gnu \$flags >configure.log 2>&1 || { tail -20 configure.log; exit 1; }
	echo "\$flags" >.minui-flags
fi
make -j${JOBS:-$(nproc)} $RA_MAKE >make.log 2>&1 || { grep -E 'error|undefined' make.log | head -30; exit 1; }
aarch64-linux-gnu-strip -s -o /out/retroarch retroarch
aarch64-linux-gnu-readelf -d /out/retroarch | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' >/out/needed.txt
IN
docker run --rm --user "$(id -u):$(id -g)" --network none -e HOME=/tmp -v "$tree:/tree" -v "$out:/out" $image sh /out/build.sh ||
	die "the build failed, see $tree/make.log"
file "$out/retroarch"
tr '\n' ' ' <"$out/needed.txt"; echo
