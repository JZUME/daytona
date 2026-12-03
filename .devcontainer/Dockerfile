# SPDX-License-Identifier: GPL-3.0-or-later
# Debian 13 development image for Daytona: build tools plus a headless labwc
# session viewable in a browser through wayvnc and noVNC.
FROM debian:trixie

RUN apt-get update \
    && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
        build-essential ca-certificates clang-format cmake gdb git ninja-build \
        pkgconf qt6-base-dev qt6-tools-dev qt6-l10n-tools liblayershellqtinterface-dev libwayland-dev dbus \
        libwayland-bin qt6-wayland-dev qt6-wayland-dev-tools \
        labwc xwayland wlr-randr grim wlrctl dex libglib2.0-bin wayvnc novnc python3-websockify \
        qterminal qt6-base-examples qt6-wayland qt6-svg-plugins fonts-dejavu-core \
        meson libwlroots-0.18-dev wayland-protocols libxkbcommon-dev libxcb1-dev libxcb-icccm4-dev libxcb-composite0-dev libxcb-damage0-dev libdrm-dev libxml2-dev libglib2.0-dev libcairo2-dev libpango1.0-dev libinput-dev libpixman-1-dev libpng-dev librsvg2-dev libsfdo-dev \
        libpulse-dev libcanberra-dev libcanberra-pulse sound-theme-freedesktop pipewire pipewire-pulse wireplumber pavucontrol-qt \
        libpam0g-dev qt6-base-private-dev qt6-wayland-private-dev swayidle wl-clipboard \
    && rm -rf /var/lib/apt/lists/*
