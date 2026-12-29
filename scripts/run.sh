#!/bin/sh
# Runs a build with its own settings: run.sh [full|small|without|asan] [RetroArch arguments]
# The settings are in build/home, and never your own. MENU picks the menu driver.
. "$(dirname "$0")/common.sh"
kind=full
case ${1:-} in full|small|without|asan) kind=$1; shift ;; esac
bin=$BUILD/$kind/retroarch
[ -x "$bin" ] || die "$bin is not built, run scripts/build.sh $kind"
home=$BUILD/home
mkdir -p "$home"
printf 'menu_driver = "%s"\nassets_directory = "%s"\n' "${MENU:-minui}" "$ASSETS" >"$home/run.cfg"
[ -f "$home/retroarch.cfg" ] || cat >"$home/retroarch.cfg" <<CFG
video_fullscreen = "false"
video_windowed_position_width = "640"
video_windowed_position_height = "480"
video_window_save_positions = "true"
CFG
export XDG_CONFIG_HOME="$home/config"
exec "$bin" --config "$home/retroarch.cfg" --appendconfig "$home/run.cfg" "$@"
