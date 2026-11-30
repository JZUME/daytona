#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Unlocking with a real password, checked by PAM (/etc/pam.d/daytona, or
# "login" when that is not installed): keys typed at Workstation Locked go
# nowhere, a wrong password keeps the session locked and shows NT's warning,
# and the right one unlocks it, after which the session can be locked again.
#
# Needs the session user's password in DAYTONA_SMOKE_PASSWORD; skipped
# without it. CI gives root a password in its throwaway container. Never set
# it for an account that matters: it is in the test's environment.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

if [[ -z "${DAYTONA_SMOKE_PASSWORD:-}" ]]; then
    echo "DAYTONA_SMOKE_PASSWORD is not set: skipped" >&2
    exit 77
fi

height=${DAYTONA_SCREENSHOT_SIZE#*x}
taskbar=$((height - 14))

locked() { test -n "$(shell_children daytona-lock)"; }
unlocked() { ! locked; }

# still_locked SECONDS: the session stays locked for that long.
still_locked() {
    sleep "$1"
    if ! locked; then
        echo "the session unlocked: $2" >&2
        exit 1
    fi
    wait_for_pixels 0 512 $taskbar '#008080'
}

wait_for_pixels 15 512 $taskbar '#c0c0c0'
daytona-shell --lock
wait_for_pixels 10 512 $taskbar '#008080' 512 384 '#c0c0c0'

# Workstation Locked takes nothing but Ctrl+Alt+Delete, not even the right
# password.
daytona-smoke-keys "text:$DAYTONA_SMOKE_PASSWORD" Return
still_locked 2 "the password was taken without Ctrl+Alt+Delete"

# A wrong password: still locked (PAM takes a while to refuse).
daytona-smoke-keys ctrl+alt+Delete sleep:300 "text:not-${DAYTONA_SMOKE_PASSWORD}" Return
still_locked 4 "a wrong password unlocked it"

# Enter dismisses the warning; the right password unlocks.
daytona-smoke-keys Return sleep:300 "text:$DAYTONA_SMOKE_PASSWORD" Return
if ! wait_until 15 unlocked; then
    echo "the right password did not unlock the session" >&2
    exit 1
fi
wait_for_pixels 10 512 $taskbar '#c0c0c0'

# The shell knows the lock ended: locking again works.
daytona-shell --lock
wait_for_pixels 10 512 $taskbar '#008080' 512 384 '#c0c0c0'
locked
