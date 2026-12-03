#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Programs started by D-Bus activation (portal dialogs, D-Bus-activated
# applications) get the Daytona theme variables: the labwc autostart file
# adds them to the activation environment beside labwc's own. Run with
# DAYTONA_SMOKE_ACTIVATION=1 (see run-session.sh) and with activation/ in
# XDG_DATA_DIRS for the bus, so io.soupbowl.Daytona.SmokeEnvironment is activatable.
set -euo pipefail

file="$XDG_RUNTIME_DIR/activation.env"
dbus-update-activation-environment SMOKE_ENVIRONMENT_FILE="$file"

# The autostart file runs at labwc's start, alongside the shell; wait until
# the activation environment has the theme.
end=$((SECONDS + 20))
while true; do
    rm -f "$file"
    # The program exits without taking its name, so the activation fails.
    gdbus call --session --dest io.soupbowl.Daytona.SmokeEnvironment --object-path / \
        --method org.freedesktop.DBus.Peer.Ping >/dev/null 2>&1 || true
    if [[ -f "$file" ]] && grep -qx 'QT_STYLE_OVERRIDE=daytona' "$file"; then
        break
    fi
    if ((SECONDS >= end)); then
        echo "the activation environment did not get the theme:" >&2
        cat "$file" >&2 2>/dev/null || true
        exit 1
    fi
    sleep 0.5
done

for expected in QT_STYLE_OVERRIDE=daytona SAL_USE_VCLPLUGIN=qt6 XDG_SESSION_DESKTOP=Daytona \
    "WAYLAND_DISPLAY=$WAYLAND_DISPLAY" "XDG_CONFIG_DIRS=$XDG_CONFIG_DIRS"; do
    if ! grep -qxF "$expected" "$file"; then
        echo "activation environment lacks $expected:" >&2
        cat "$file" >&2
        exit 1
    fi
done

# GTK 3 and 4 applications keep their own theme: Daytona never sets one.
if grep -q '^GTK_THEME=' "$file"; then
    echo "activation environment sets GTK_THEME:" >&2
    cat "$file" >&2
    exit 1
fi
