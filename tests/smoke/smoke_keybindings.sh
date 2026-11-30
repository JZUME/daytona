#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Daytona's key bindings (labwc/rc.xml) reach the shell when the keys are
# pressed on a keyboard: Ctrl+Esc and the Windows key open and close the
# Start menu (Esc closes it too), Win+Pause opens System Properties, Print
# Screen copies the screen and Win+L locks the session. Other tests call
# daytona-shell's options directly; this one checks the bindings that run
# them.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))
# The Start menu's banner (see smoke_startmenu.sh).
banner=(10 $((top - 20)))

wait_for_pixels 15 512 $((top + 14)) '#c0c0c0'

daytona-smoke-keys ctrl+Escape
wait_for_pixels 5 "${banner[@]}" '#808080'
daytona-smoke-keys Escape
wait_for_pixels 5 "${banner[@]}" '#008080'

# The Windows key alone, pressed and released: open, then closed. (Past the
# moment after closing in which the menu must not reopen.)
sleep 0.5
daytona-smoke-keys Super_L
wait_for_pixels 5 "${banner[@]}" '#808080'
daytona-smoke-keys Super_L
wait_for_pixels 5 "${banner[@]}" '#008080'

# Win+Pause: System Properties; Alt+F4 closes it. The Windows key's own
# binding fires on release only without a chord, so no Start menu either.
daytona-smoke-keys super+Pause
wait_until 10 window_exists "System Properties"
sleep 0.5
wait_for_pixels 0 "${banner[@]}" '#008080'
wait_until 5 window_focused "System Properties"
daytona-smoke-keys alt+F4
closed() { ! window_exists "$1"; }
wait_until 5 closed "System Properties"

# Print Screen: a PNG of the screen on the clipboard.
if command -v wl-paste >/dev/null; then
    daytona-smoke-keys Print
    clipboard="$XDG_RUNTIME_DIR/clipboard.png"
    has_png() {
        wl-paste --type image/png >"$clipboard" 2>/dev/null &&
            [[ "$(od -An -c -j1 -N3 "$clipboard" | tr -d ' ')" == PNG ]]
    }
    if ! wait_until 10 has_png; then
        echo "Print Screen did not put a PNG on the clipboard" >&2
        exit 1
    fi
    daytona-pixelcheck "$clipboard" $((512 * DAYTONA_SCALE)) $(((top + 14) * DAYTONA_SCALE)) '#c0c0c0'
fi

# Win+L: the session locks (daytona-lock covers the taskbar), and no Start
# menu opens behind it.
daytona-smoke-keys super+l
locked() { test -n "$(shell_children daytona-lock)"; }
if ! wait_until 10 locked; then
    echo "Win+L did not start daytona-lock" >&2
    exit 1
fi
wait_for_pixels 10 512 $((top + 14)) '#008080' 512 384 '#c0c0c0'
