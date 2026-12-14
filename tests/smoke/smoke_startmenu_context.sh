#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# A right click on a program in Start > Programs does not start it (QMenu
# would trigger it on the release of any button): it opens the program's
# own menu in front of the open menus, and that menu's Open starts it and
# closes the Start menu (#104). Programs holds one program here (the
# test's own menu file, programs/).
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))

# Start menu items are 36 pixels each from y = top - 225 (bottom taskbar,
# 32 pixel icons); Programs is the first. Its submenu opens beside it, past
# the menu's right edge (163), with its one item at the top.
programs=$((top - 207))
program=$((top - 213))

pointer_to() {
    wlrctl pointer move -5000 -5000
    wlrctl pointer move "$(($1 - 1))" "$2"
    # Then move a pixel: a jump onto a surface only enters it.
    sleep 0.1
    wlrctl pointer move 1 0
}

wait_for_pixels 15 512 $((top + 14)) '#c0c0c0'
pointer_to 20 $((top + 14))
wlrctl pointer click left
wait_for_pixels 15 10 $((top - 20)) '#808080'
pointer_to 90 "$programs"
sleep 0.6
# Into the submenu: the program is highlighted (right of its name).
pointer_to 200 "$program"
wait_for_pixels 5 292 "$program" '#000080'

# Below the submenu and right of the Start menu is desktop until the
# program's menu opens there, at the pointer, with the Start menu still open.
wait_for_pixels 5 310 $((program + 60)) '#008080'
wlrctl pointer click right
wait_for_pixels 5 310 $((program + 60)) '#c0c0c0' 10 $((top - 20)) '#808080'
sleep 1
if window_exists "Smoke Program"; then
    echo "a right click started the program" >&2
    exit 1
fi

# Open, its first item, starts it.
wlrctl pointer move 20 10
sleep 0.2
wlrctl pointer click left
if ! wait_until 15 window_exists "Smoke Program"; then
    echo "Open did not start the program" >&2
    exit 1
fi
