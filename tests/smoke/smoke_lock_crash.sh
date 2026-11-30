#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# A locked session stays locked when things go wrong: asking to lock again
# starts no second locker; if daytona-lock is killed, the desktop never
# shows and the shell starts a new locker, which takes the lock over; if
# the shell itself exits, the locker and the lock stay. Needs no password,
# so it never unlocks (smoke_lock_password.sh does).
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
taskbar=$((height - 14))

# taskbar_hidden SECONDS: for SECONDS, every screenshot has the taskbar
# covered. (The desktop colour alone proves nothing: the lock screen has it
# too.)
taskbar_hidden() {
    local end=$((SECONDS + $1)) shot="$XDG_RUNTIME_DIR/hidden.png"
    while ((SECONDS < end)); do
        grim "$shot"
        if daytona-pixelcheck "$shot" $((512 * DAYTONA_SCALE)) $((taskbar * DAYTONA_SCALE)) \
            '#c0c0c0' 2>/dev/null; then
            echo "the taskbar showed while the session should be locked" >&2
            return 1
        fi
    done
}

wait_for_pixels 15 512 $taskbar '#c0c0c0'
daytona-shell --lock
wait_for_pixels 10 512 $taskbar '#008080' 512 384 '#c0c0c0'
mapfile -t lockers < <(shell_children daytona-lock)
if ((${#lockers[@]} != 1)); then
    echo "expected one daytona-lock, found: ${lockers[*]}" >&2
    exit 1
fi
first=${lockers[0]}

# Locking again while locked: done at once, with the same locker.
timeout 5 daytona-shell --lock
mapfile -t lockers < <(shell_children daytona-lock)
if [[ "${lockers[*]}" != "$first" ]]; then
    echo "a second lock request changed the lockers: $first -> ${lockers[*]}" >&2
    exit 1
fi

# The locker crashes: the compositor keeps the session locked, and the
# shell starts another locker, which shows Workstation Locked again.
kill -KILL "$first"
taskbar_hidden 2
new_locker() {
    local pid
    pid="$(shell_children daytona-lock)"
    [[ -n "$pid" && "$pid" != "$first" ]]
}
if ! wait_until 10 new_locker; then
    echo "the shell did not start a new locker after the first was killed" >&2
    exit 1
fi
second="$(shell_children daytona-lock)"
wait_for_pixels 10 512 $taskbar '#008080' 512 384 '#c0c0c0'

# The shell exits: the locker is a separate process and the lock holds,
# also once daytona-run-shell has started the shell again.
kill -TERM "$(session_shell)"
taskbar_hidden 2
if ! alive "$second"; then
    echo "daytona-lock exited with the shell" >&2
    exit 1
fi
wait_for_pixels 2 512 $taskbar '#008080' 512 384 '#c0c0c0'
