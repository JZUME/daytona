#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Start > Run... runs what is typed: a command line runs through the shell
# and the dialog closes; a program that does not exist gives NT's "Cannot
# find the file" warning and leaves the dialog open; the next time, the last
# command is offered again, so Enter alone runs it; and what it runs gets an
# activation token.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
top=$((height - 28))
marker="$XDG_RUNTIME_DIR/ran-from-run"
missing="daytona-smoke-no-such-program --flag"

closed() { ! window_exists "$1"; }

# open_run: Start, then Run... (the menu's item 63 pixels above the taskbar,
# see smoke_startmenu_hover.sh).
open_run() {
    daytona-shell --start-menu
    wait_for_pixels 5 10 $((top - 20)) '#808080'
    click 90 $((top - 63))
    wait_until 10 window_focused Run
    # The compositor has focused it; give Qt a moment to see the focus too.
    sleep 0.3
}

wait_for_pixels 15 512 $((top + 14)) '#c0c0c0'

open_run
daytona-smoke-keys "text:touch $marker" Return
wait_until 10 test -e "$marker"
wait_until 5 closed Run

# A missing program: the warning (titled with what was typed) over a Run
# dialog that stays open, and nothing run.
open_run
daytona-smoke-keys "text:$missing" Return
if ! wait_until 10 window_focused "$missing"; then
    echo "no warning for a program that does not exist" >&2
    wlrctl toplevel list >&2 || true
    exit 1
fi
window_exists Run
# OK closes the warning; Escape closes Run without running anything.
daytona-smoke-keys Return
wait_until 5 closed "$missing"
wait_until 5 window_focused Run
daytona-smoke-keys Escape
wait_until 5 closed Run

# The last command that ran is offered again, selected: Enter runs it.
rm "$marker"
open_run
daytona-smoke-keys Return
wait_until 10 test -e "$marker"
wait_until 5 closed Run

# A program gets an xdg-activation token for the key press that started it,
# so labwc brings its window to the front (and a single-instance program
# raises its running window).
env_file="$XDG_RUNTIME_DIR/run-environment"
open_run
daytona-smoke-keys "text:env >$env_file" Return
wait_until 10 test -s "$env_file"
wait_until 5 closed Run
for var in XDG_ACTIVATION_TOKEN DESKTOP_STARTUP_ID; do
    if ! grep -q "^$var=." "$env_file"; then
        echo "a program started from Run has no $var:" >&2
        cat "$env_file" >&2
        exit 1
    fi
done
