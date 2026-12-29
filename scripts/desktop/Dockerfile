# The compilers for the downloads: Debian bookworm, so that the Linux one also runs on systems from 2023 on, and MinGW for Windows.
FROM debian:bookworm
RUN apt-get update && apt-get install -y --no-install-recommends \
	build-essential pkgconf file git ca-certificates \
	libasound2-dev libpulse-dev libfreetype-dev libfontconfig-dev libudev-dev libdrm-dev libgbm-dev libegl-dev libgl-dev \
	libx11-dev libx11-xcb-dev libxext-dev libxrandr-dev libxinerama-dev libxi-dev libxxf86vm-dev libxkbcommon-dev \
	libwayland-dev wayland-protocols libdecor-0-dev libvulkan-dev \
	gcc-mingw-w64-x86-64-posix g++-mingw-w64-x86-64-posix \
	&& rm -rf /var/lib/apt/lists/*
