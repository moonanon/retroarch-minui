# Building

You need Linux, git, curl, a C and C++ compiler, and the libraries RetroArch itself needs. The script downloads RetroArch 1.22.2, adds
the menu and builds it in `build/`:

```sh
scripts/build.sh
scripts/run.sh
```

It keeps its own settings in `build/home`, so the RetroArch you already have isn't touched. The menu is one of the choices in
**Settings > Drivers > Menu**.

## The Linux download

With Docker, this makes `build/retroarch-minui-linux-x86_64.tar.gz`, the file on the releases page:

```sh
scripts/desktop-build.sh linux
scripts/desktop-package.sh linux
```

`windows` in place of `linux` makes a build for Windows. It isn't released, as it has only been tried in Wine: it works there with
`video_driver = "gl"`, and crashes with `d3d11`, also with RetroArch's own menus.

## For PaperPlane

You also need Docker and a copy of [PaperPlane's repository](https://github.com/PaperPlaneOS/paperplane) at the version on your device:

```sh
PAPERPLANE_OS=/path/to/paperplane scripts/device-build.sh
scripts/device-package.sh
```

This makes `build/device/retroarch-minui.zip`, the file on the releases page.

To try a build without installing it, run `scripts/device-try.sh on root@<address>`. The device goes back to what it had when it
restarts.
