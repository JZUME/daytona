#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# the Effects tab's "Use large icons": the running desktop follows the setting in
# daytona.ini (as Display Properties writes it), drawing 48-pixel icons on a
# 91-pixel grid (NT's 43-pixel gap kept), and goes back to 32 pixels on 75.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

scale="${DAYTONA_SCALE:-1}"
height=${DAYTONA_SCREENSHOT_SIZE#*x}
ini="$XDG_CONFIG_HOME/daytona/daytona.ini"

# wait_for_red COUNT SECONDS: screenshot until exactly COUNT red pixels show.
wait_for_red() {
    local end=$((SECONDS + $2))
    while true; do
        grim "$XDG_RUNTIME_DIR/screenshot.png"
        if daytona-pixelcheck --count "$XDG_RUNTIME_DIR/screenshot.png" '#ff0000' "$1" \
            2>"$XDG_RUNTIME_DIR/pixelcheck.err"; then
            return 0
        fi
        if ((SECONDS >= end)); then
            cat "$XDG_RUNTIME_DIR/pixelcheck.err" >&2
            return 1
        fi
        sleep 0.2
    done
}

# Wait for the taskbar, so the shell is running.
wait_for_pixels 15 512 $((height - 14)) '#c0c0c0'

cat >"$XDG_RUNTIME_DIR/red.svg" <<SVG
<svg xmlns="http://www.w3.org/2000/svg" width="32" height="32"><rect width="32" height="32" fill="#ff0000"/></svg>
SVG
cat >"$XDG_RUNTIME_DIR/Desktop/red.desktop" <<ENTRY
[Desktop Entry]
Type=Application
Name=Red
Icon=$XDG_RUNTIME_DIR/red.svg
Exec=true
ENTRY

# Small: the fourth place down the first column, 32 pixels in a 75 cell.
wait_for_red $((32 * 32 * scale * scale)) 15
wait_for_pixels 5 37 $((3 * 75 + 18)) '#ff0000'

# Large: 48 pixels, centred in a 91-pixel cell, still the fourth place.
printf '[Desktop]\nLargeIcons=true\n' >>"$ini"
wait_for_red $((48 * 48 * scale * scale)) 15
wait_for_pixels 5 45 $((3 * 91 + 26)) '#ff0000'

# And back, to the same place as before.
sed -i 's/^LargeIcons=true/LargeIcons=false/' "$ini"
wait_for_red $((32 * 32 * scale * scale)) 15
wait_for_pixels 5 37 $((3 * 75 + 18)) '#ff0000'
