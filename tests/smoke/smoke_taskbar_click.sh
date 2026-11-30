#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Taskbar buttons work when clicked, as in NT: a click on the active window's
# button minimises it, a second click restores and activates it, and a click
# on another window's button activates that one. Closing a window (Alt+F4,
# labwc's binding) removes its button. The window states are checked with
# the compositor (wlrctl toplevel), not with the shell, so the test sees
# what the shell asked for actually happened.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))
middle=$((top + 14))
# Buttons start about 62px in and are 160px wide; check the top edge of
# each (white when raised, black when pressed), click in their middle.
first=150
second=300

wait_for_pixels 15 512 "$middle" '#c0c0c0'
daytona-smoke-window --title One &
one=$!
two=""
trap 'kill $one $two 2>/dev/null || true' EXIT
wait_for_pixels 15 "$first" $((top + 4)) '#000000'
daytona-smoke-window --title Two &
two=$!
wait_for_pixels 15 "$first" $((top + 4)) '#ffffff' "$second" $((top + 4)) '#000000'
wait_until 5 window_focused Two

# The active window's button minimises it; the other window comes forward
# and both buttons are raised or One's is pressed, never Two's.
click "$second" "$middle"
wait_until 5 window_minimized Two
wait_for_pixels 5 "$second" $((top + 4)) '#ffffff'
if window_focused Two; then
    echo "Two is minimised but still focused" >&2
    exit 1
fi

# Clicked again: restored and active, its button pressed.
click "$second" "$middle"
wait_until 5 window_focused Two
if window_minimized Two; then
    echo "Two is focused but still minimised" >&2
    exit 1
fi
wait_for_pixels 5 "$second" $((top + 4)) '#000000' "$first" $((top + 4)) '#ffffff'

# Another window's button activates that window, without minimising Two.
click "$first" "$middle"
wait_until 5 window_focused One
wait_for_pixels 5 "$first" $((top + 4)) '#000000' "$second" $((top + 4)) '#ffffff'
if window_minimized Two; then
    echo "activating One minimised Two" >&2
    exit 1
fi

# Alt+F4 closes the active window (One); its button goes and Two's takes
# its place, pressed, as Two becomes active.
daytona-smoke-keys alt+F4
gone() { ! alive "$1"; }
wait_until 5 gone "$one"
wait_until 5 window_focused Two
wait_for_pixels 5 "$first" $((top + 4)) '#000000' "$second" $((top + 4)) '#c0c0c0'
