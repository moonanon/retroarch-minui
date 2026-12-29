#!/usr/bin/env python3
"""Makes the pictures in docs/screenshots with the full build: tests/screenshots.py

They come from the virtual screen of live.py, with a made-up battery and playlist and a core that only draws green."""
import concurrent.futures, shutil, subprocess, sys

import live

OUT = live.ROOT / "docs/screenshots"
HOMEBREW = ["2048", "Anguna", "Blade Buster", "Celeste Classic", "Dangan GB", "Goodboy Galaxy", "Micro Mages", "Tobu Tobu Girl",
            "Varooom 3D", "Xeno Crisis"]
LOOK = {"menu_timedate_enable": "true", "menu_battery_level_enable": "true", "menu_timedate_style": 15,
        "menu_swap_ok_cancel_buttons": "false"}


def shoot(name, steps, background=0, accent=0, **options):
    lists = live.LIVE / "shot-playlists"
    with live.RetroArch(f"shot-{name}", "full", "minui", battery=("Discharging", 75), playlist_directory=lists,
                        minui_background=background, minui_accent=accent, **LOOK, **options) as ra:
        steps(ra)
        path = ra.pixels(2)[1]
        ra.quit()
    shutil.copy(path, OUT / f"{name}.png")


def settings(ra):
    ra.select("MENU_RIGHT")
    ra.find("Video")
    ra.select("MENU_A")
    ra.find("Synchronization")
    ra.select("MENU_A")
    ra.select("MENU_DOWN")


def playlist(ra):
    ra.select("MENU_LEFT")
    ra.find("Celeste")


def quick(ra):
    ra.send("MENU_TOGGLE", 1)
    ra.find("Save State")


def message(ra):
    ra.select("MENU_RIGHT")
    ra.find("Input")
    ra.select("MENU_A")
    ra.key(live.KEY_RIGHT_SHIFT)


def keyboard(ra):
    ra.select("MENU_LEFT")
    ra.key(live.KEY_SLASH)
    for button in ("DOWN", "DOWN", "RIGHT", "RIGHT", "RIGHT", "A"):
        ra.send(f"MENU_{button}", 0.2)


SHOTS = {
    "main": (lambda ra: ra.select("MENU_DOWN"), {}),
    "settings": (settings, {}),
    "playlist": (playlist, {"background": 5, "accent": 7, "menu_show_sublabels": "false"}),
    "quick-menu": (quick, {"background": 15, "accent": 15, "args": ["-L", live.CORE]}),
    "message": (message, {"background": 4, "accent": 5}),
    "keyboard": (keyboard, {"background": 2, "accent": 1}),
}


def main():
    live.LIVE.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    subprocess.run(["gcc", "-shared", "-fPIC", "-O1", f"-I{live.BUILD}/retroarch/libretro-common/include",
                    live.ROOT / "tests/core.c", "-o", live.CORE], check=True)
    live.write_playlist(live.LIVE / "shot-playlists", "Homebrew", HOMEBREW)
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        list(pool.map(lambda name: shoot(name, SHOTS[name][0], **SHOTS[name][1]), sys.argv[1:] or SHOTS))


if __name__ == "__main__":
    main()
