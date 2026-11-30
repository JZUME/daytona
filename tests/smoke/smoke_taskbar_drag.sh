#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Dragging onto a taskbar button, as in NT: a drag held over a window's button
# for half a second brings that window forward (restoring it if minimised),
# and the drag goes on, so it can be dropped into that window. Moving off the
# button sooner does nothing, and releasing over the button drops nothing. A
# drag reaching an auto-hidden taskbar shows it. Window states come from the
# compositor (wlrctl toplevel); the drop is seen by the window it lands in.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

width=${DAYTONA_SCREENSHOT_SIZE%x*}
height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))
middle=$((top + 14))
# Buttons start about 62px in and are 160px wide (see smoke_taskbar_click).
first=150
second=300
dropped="$XDG_RUNTIME_DIR/dropped"
ini="$XDG_CONFIG_HOME/daytona/daytona.ini"
trap 'echo "failed at line $LINENO" >&2; wlrctl toplevel list >&2 || true; grep -E "data_device|data_offer|activate|wl_pointer.(enter|leave|button)" "$XDG_RUNTIME_DIR/shell.log" | tail -n 60 >&2 || true' ERR

wait_for_pixels 15 512 "$middle" '#c0c0c0'
# TEMPORARY: the shell again, with its Wayland traffic logged.
kill "$(session_shell)"
sleep 1
WAYLAND_DEBUG=client daytona-shell >"$XDG_RUNTIME_DIR/shell.log" 2>&1 &
sleep 2
wait_for_pixels 15 512 "$middle" '#c0c0c0'
daytona-smoke-window --title Target --drop "$dropped" &
target=$!
source_window=""
pointer=""
trap 'kill $target $source_window $pointer 2>/dev/null || true' EXIT
wait_until 5 window_focused Target
# Target's own button minimises it, so it starts out of sight.
click "$first" "$middle"
wait_until 5 window_minimized Target
daytona-smoke-window --title Source --drag &
source_window=$!
wait_until 5 window_focused Source
wait_for_pixels 5 "$second" $((top + 4)) '#000000'

# One pointer for the whole test, so a drag can be held while the windows
# are checked.
exec {mouse}> >(exec daytona-smoke-pointer "$width" "$height")
pointer=$!
send() { printf '%s\n' "$@" >&"$mouse"; }
sleep_ms() { send "sleep $1"; }
# A drag of text from Source, started in its client area.
start_drag() {
    send "move 512 300" "sleep 100" "press left" "sleep 100" "move 520 310"
    sleep_ms 200
}

# Over Target's button for less than the delay, then off it: nothing.
start_drag
send "move $first $middle"
sleep_ms 200
send "move 512 300"
sleep 1
if ! window_minimized Target; then
    echo "a drag that left the button at once restored Target" >&2
    exit 1
fi

# Held over the button: Target is restored and comes forward while the
# drag goes on, and the drop lands in Target.
send "move $((first - 10)) $middle" "sleep 50" "move $first $middle"
wait_until 5 window_focused Target
if window_minimized Target; then
    echo "Target is focused but still minimised" >&2
    exit 1
fi
send "move 512 300" "sleep 200" "move 500 300" "sleep 200" "release left"
wait_until 5 test -s "$dropped"
[[ "$(cat "$dropped")" == smoke ]]
rm -f "$dropped"

# Released over a button before the delay: nothing is dropped and the
# window stays where it was. (Source comes forward first, from its button.)
send "move $second $middle" "sleep 100" "click left"
wait_until 5 window_focused Source
start_drag
send "move $first $middle"
sleep_ms 200
send "release left"
sleep 1
if window_focused Target; then
    echo "releasing a drag over Target's button activated Target" >&2
    exit 1
fi
if [[ -e "$dropped" ]]; then
    echo "a drag released over a taskbar button was dropped" >&2
    exit 1
fi

# Auto hide (as Taskbar Properties writes it): the taskbar shrinks to a
# strip. A drag reaching the strip shows it, and its buttons work as above.
if grep -qx '\[Taskbar\]' "$ini" 2>/dev/null; then
    sed -i '/^\[Taskbar\]$/a AutoHide=true' "$ini"
else
    printf '[Taskbar]\nAutoHide=true\n' >>"$ini"
fi
send "move 512 300"
wait_for_pixels 5 512 "$middle" '#ff00ff'
start_drag
send "move 512 $((height - 1))"
wait_for_pixels 5 512 "$middle" '#c0c0c0'
send "move $first $middle"
wait_until 5 window_focused Target
send "move 512 300" "sleep 200" "move 500 300" "sleep 200" "release left"
wait_until 5 test -s "$dropped"
# Once the drag has left, the taskbar hides again.
wait_for_pixels 5 512 "$middle" '#ff00ff'

exec {mouse}>&-
