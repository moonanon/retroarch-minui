# RetroArch menu, MinUI style

A menu for [RetroArch](https://github.com/libretro/RetroArch) with the look of [MinUI](https://github.com/shauninman/MinUI): a black screen,
bold white names, one white pill, and nothing else.

It's meant for retro handhelds that use MinUI or a MinUI-style theme, so that opening RetroArch's menu looks like part of the same system
instead of a different program.

| | |
| --- | --- |
| ![Main menu](docs/screenshots/main.png) | ![Settings](docs/screenshots/settings.png) |
| ![Quick Menu in Synthwave '84](docs/screenshots/quick-menu.png) | ![A playlist in Gruvbox Dark](docs/screenshots/playlist.png) |
| ![A help text in Nord](docs/screenshots/message.png) | ![The keyboard in Catppuccin Latte](docs/screenshots/keyboard.png) |

It is RetroArch's own menu, all of it, drawn as plain lists. RetroArch still runs your games, settings and saves.

- Large bold text, with values on the right and button hints at the bottom
- Clock and battery at the top
- 16 backgrounds and 17 accent colours, under Settings > User Interface > Appearance
- Works with a gamepad, keyboard, mouse or touchscreen, at any screen size
- No icons, box art or wallpapers

## Status

This is an early version, and there is no download yet. The whole menu works on desktop Linux. It also runs on the Anbernic RG40XX V with
[PaperPlane](https://github.com/PaperPlaneOS/paperplane), but it hasn't been tested there with games yet.

## Building

RetroArch's menus are compiled into it, so this can't be installed as a theme. The build script downloads RetroArch 1.22.2, adds the menu
and builds it in `build/`. You need Linux, git, curl, a C and C++ compiler, and the libraries RetroArch itself needs.

```sh
scripts/build.sh
scripts/run.sh
```

It keeps its own settings in `build/home`, so the RetroArch you already have isn't touched.

For an H700 handheld with PaperPlane, you also need Docker and a copy of PaperPlane's repository:

```sh
PAPERPLANE_OS=/path/to/paperplane scripts/device-build.sh
scripts/device-try.sh on root@<address>
```

The handheld goes back to PaperPlane's own RetroArch when it restarts, or with `off` in place of `on`.

## Related

[paperplane-menu-minui](https://github.com/moonanon/paperplane-menu-minui) does the same for PaperPlane's own menu.

## Licence

GPL-3.0-or-later, as RetroArch is. The menu is based on RetroArch's XMB driver. MinUI's font, BPreplay Bold, is under the
[SIL Open Font License 1.1](assets/minui/OFL-BPreplay.txt).

Not affiliated with libretro, MinUI or PaperPlane.
