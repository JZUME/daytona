#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The taskbar menu's Toolbars submenu opens beside its item, to the right, or
# to the left where there is no room, although the compositor slides the menu
# up from the pointer to keep it on screen (#92).
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))

# The taskbar and the desktop (a new surface would close the menu).
wait_for_pixels 15 512 $((top + 1)) '#ffffff' 395 $((height - 162)) '#008080'

# toolbars X: right-click empty taskbar space at X and hover Toolbars. The
# menu ends at the bottom of the screen, with Toolbars its first item, 165
# pixels up, and its left edge at X.
toolbars() {
    wlrctl pointer move -5000 -5000
    wlrctl pointer move "$1" $((top + 14))
    wlrctl pointer click right
    sleep 0.5
    wlrctl pointer move 40 $((height - 165 - top - 14))
    sleep 0.1
    wlrctl pointer move 0 1
}

close_menus() {
    wlrctl pointer move -5000 -5000
    wlrctl pointer move 500 300
    wlrctl pointer click left
    sleep 0.3
    wlrctl pointer click left
    wait_for_pixels 5 395 $((height - 162)) '#008080'
}

# Room on the right: the submenu (menu face) is to the right of Toolbars.
toolbars 200
wait_for_pixels 5 395 $((height - 162)) '#c0c0c0'
close_menus

# No room on the right: it flips to the left of Toolbars, still on its row.
toolbars 800
wait_for_pixels 5 690 $((height - 162)) '#c0c0c0'
