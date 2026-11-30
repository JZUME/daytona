#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# A shell that keeps crashing is not started again for ever: after 5 crashes
# within a minute daytona-run-shell stops and shows a message instead, which
# names the log file. Retry (the default button) starts the shell again.
# Run with nojournal/ on PATH, so the log is a file.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
taskbar=(512 $((height - 14)) '#c0c0c0')
log="$XDG_STATE_HOME/daytona/daytona-shell.log"

wait_for_pixels 15 "${taskbar[@]}"

# Crash it 5 times, each time as soon as the next one starts (after 1, 2, 5
# and 10 seconds).
last=""
other_shell() {
    local pid
    pid="$(session_shell)" && [[ "$pid" != "$last" ]]
}
for crash in 1 2 3 4 5; do
    if ! wait_until 15 other_shell; then
        echo "no daytona-shell to crash for crash $crash" >&2
        cat "$log" >&2 || true
        exit 1
    fi
    last="$(session_shell)"
    kill -KILL "$last"
done

# The message, and no shell.
if ! wait_until 10 window_exists Daytona; then
    echo "no message after 5 crashes" >&2
    cat "$log" >&2 || true
    exit 1
fi
if session_shell >/dev/null; then
    echo "daytona-shell was started again after 5 crashes" >&2
    exit 1
fi
message="$(pgrep -f -- "daytona-shell --shell-failed" | head -n 1)"
if ! tr '\0' '\n' <"/proc/$message/cmdline" | grep -qxF "$log"; then
    echo "the message does not name $log:" >&2
    tr '\0' ' ' <"/proc/$message/cmdline" >&2
    exit 1
fi
grep -qF "crashed 5 times within 60 seconds; not restarting" "$log"

# Retry: the shell and its taskbar come back.
wait_until 5 window_focused Daytona
daytona-smoke-keys Return
if ! wait_until 10 other_shell; then
    echo "Retry did not start daytona-shell again" >&2
    cat "$log" >&2
    exit 1
fi
wait_for_pixels 10 "${taskbar[@]}"
