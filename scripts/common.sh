# Shared by the other scripts; not run on its own.
set -eu
ROOT=$(cd "$(dirname "$0")/.." && pwd)
BUILD=$ROOT/build
RA_URL=https://github.com/libretro/RetroArch.git
RA_COMMIT=69a4f0ea1e8aaf442ae4858f2e7f2b31a1776576 # v1.22.2
ASSETS=$BUILD/assets # what a RetroArch assets folder has, as far as the driver uses it
ASSETS_COMMIT=dd61d066d981ee34a7dc9ca56d98b78dcaa30855 # of retroarch-assets
die() { echo "$(basename "$0"): $*" >&2; exit 1; }
