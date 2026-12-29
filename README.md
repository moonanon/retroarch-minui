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

Still a work in progress.

## Install

RetroArch's menus are built into it, so each download is a whole RetroArch 1.22.2 with this menu added.

### Linux PC

1. Download `retroarch-minui-linux-x86_64.tar.gz` from the [releases page](https://github.com/moonanon/retroarch-minui/releases) and
   unpack it anywhere.
2. Run `retroarch-minui` in the new folder.

The first time, it copies the settings of the RetroArch you already have, Flatpak or not, so your cores, playlists, saves and controls are
there. Your own RetroArch isn't changed; the two share the same saves and playlists. If you have none, get cores from
**Online Updater > Core Downloader**. To remove it, delete the folder.

It needs a 64-bit PC and a distribution from about 2022 or later.

### PaperPlane handhelds

For H700 handhelds on PaperPlane **v0.2.0**. I've only tried it on the Anbernic RG40XX V.

1. Download `retroarch-minui.zip` from the [releases page](https://github.com/moonanon/retroarch-minui/releases) and unzip it onto the
   card your games are on, so its `Roms` folder joins the one already there.
2. On the device, open **Ports** and run **Install RetroArch MinUI**.
3. Restart. RetroArch now opens with this menu, in games and from **Settings > Apps > Open RetroArch**.

RetroArch's old menu is still there, under **Settings > Drivers > Menu**. Your games, saves and settings stay as they are.

**To go back**, run **Remove RetroArch MinUI** from Ports and restart. Do that before updating PaperPlane, too.

If you also use [MinUI Style](https://github.com/moonanon/paperplane-menu-minui) and remove it, run **Install RetroArch MinUI** again.

### Anything else

[Build it yourself](docs/BUILDING.md).

## Related

[paperplane-menu-minui](https://github.com/moonanon/paperplane-menu-minui) does the same for PaperPlane's own menu.

## Licence

GPL-3.0-or-later, as RetroArch is. The menu is based on RetroArch's XMB driver. MinUI's font, BPreplay Bold, is under the
[SIL Open Font License 1.1](assets/minui/OFL-BPreplay.txt).

Not affiliated with libretro, MinUI or PaperPlane.
