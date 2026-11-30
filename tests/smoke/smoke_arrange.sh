#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The taskbar's right-click menu: Tile Windows Vertically puts two windows
# side by side and Undo Tile puts them back (Daytona's labwc, patch 0004);
# Minimize All Windows minimises both and Undo Minimize All restores them.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))

# Wait for the taskbar, so windows open in the area it leaves free.
wait_for_pixels 15 \
    512 $((top + 1)) '#ffffff' \
    2 $((top + 4)) '#ffffff'

daytona-smoke-window --normal &
first=$!
trap 'kill $first $second 2>/dev/null || true' EXIT
second=""
wait_for_pixels 15 150 $((top + 4)) '#000000'
daytona-smoke-window --normal &
second=$!
wait_for_pixels 15 300 $((top + 4)) '#000000'

# Both 400x300 windows are centred: the screen's sides show the desktop.
wait_for_pixels 15 \
    512 370 '#ff00ff' \
    150 370 '#008080' \
    870 370 '#008080'

# menu ROW: right-click empty taskbar space and click the item ROW pixels up
# from the bottom of the screen. The menu does not fit below the pointer, so
# it ends at the bottom of the screen: Properties is 13 pixels up, Lock the
# Taskbar 41, then (20 pixels each, after a separator) Minimize All Windows
# 69 and Tile Windows Vertically 97, or, while Undo Cascade or Undo Tile is
# shown, Undo 69 and Minimize All Windows 89.
menu() {
    wlrctl pointer move -5000 -5000
    wlrctl pointer move 800 $((top + 14))
    wlrctl pointer click right
    sleep 0.5
    wlrctl pointer move 50 $((height - $1 - top - 14))
    sleep 0.2
    wlrctl pointer click left
}

# labwc exports the variable to the programs it starts, such as the shell.
patched=false
for process in /proc/[0-9]*; do
    if [[ "$(cat "$process/comm" 2>/dev/null)" == daytona-shell ]] \
        && tr '\0' '\n' <"$process/environ" 2>/dev/null | grep -q '^LABWC_ARRANGE_SIGNAL='; then
        patched=true
    fi
done
if $patched; then
    # Side by side: each half of the screen holds a window.
    menu 97
    wait_for_pixels 15 \
        150 370 '#ff00ff' \
        870 370 '#ff00ff'
    # Undo Tile: back in the middle.
    menu 69
    wait_for_pixels 15 \
        512 370 '#ff00ff' \
        150 370 '#008080' \
        870 370 '#008080'
else
    echo "labwc without patch 0004: Cascade and Tile not tested" >&2
fi

# Minimize All Windows, then Undo Minimize All.
menu 69
wait_for_pixels 15 512 370 '#008080'
menu 69
wait_for_pixels 15 512 370 '#ff00ff'
