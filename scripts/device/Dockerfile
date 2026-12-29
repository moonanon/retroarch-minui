# The compiler for PaperPlane: Debian trixie, as PaperPlane's own, so that the glibc is the device's.
FROM debian:trixie
RUN dpkg --add-architecture arm64 && apt-get update && apt-get install -y --no-install-recommends \
	crossbuild-essential-arm64 make pkgconf file \
	libasound2-dev:arm64 libdrm-dev:arm64 libgbm-dev:arm64 libegl-dev:arm64 libgles-dev:arm64 \
	&& rm -rf /var/lib/apt/lists/*
