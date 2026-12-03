#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# The shell comes back after it crashes (daytona-run-shell), with the
# taskbar and its D-Bus names, and its output is kept (daytona-log). Run
# with nojournal/ on PATH, so the output goes to the log file in
# XDG_STATE_HOME rather than to the journal.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

height=${DAYTONA_SCREENSHOT_SIZE#*x}
taskbar=(512 $((height - 14)) '#c0c0c0')
log="$XDG_STATE_HOME/daytona/daytona-shell.log"
names=(io.soupbowl.Daytona.Shell org.freedesktop.Notifications org.kde.StatusNotifierWatcher
    org.freedesktop.ScreenSaver)

# name_pid NAME: the PID of the program that owns the D-Bus name.
name_pid() {
    gdbus call --session --dest org.freedesktop.DBus --object-path /org/freedesktop/DBus \
        --method org.freedesktop.DBus.GetConnectionUnixProcessID "$1" 2>/dev/null \
        | grep -o '[0-9]\+' | tail -n 1
}

# names_owned_by PID: every name in names is owned by PID.
names_owned_by() {
    local name
    for name in "${names[@]}"; do
        [[ "$(name_pid "$name")" == "$1" ]] || return 1
    done
}

wait_for_pixels 15 "${taskbar[@]}"
first="$(session_shell)"
if ! wait_until 10 names_owned_by "$first"; then
    echo "the shell did not take its D-Bus names" >&2
    exit 1
fi

# The shell's own messages go to the log: it logs who inhibits the screen
# saver.
gdbus call --session --dest org.freedesktop.ScreenSaver \
    --object-path /org/freedesktop/ScreenSaver \
    --method org.freedesktop.ScreenSaver.Inhibit smoke-test "checking the log" >/dev/null
logged() { grep -qF "$1" "$log" 2>/dev/null; }
if ! wait_until 5 logged "Screen saver inhibited by smoke-test"; then
    echo "the shell's messages are not in $log:" >&2
    cat "$log" >&2 || true
    exit 1
fi

# A crash: a new shell starts, shows the taskbar and owns the names again.
kill -SEGV "$first"
new_shell() {
    local pid
    pid="$(session_shell)" && [[ "$pid" != "$first" ]]
}
if ! wait_until 10 new_shell; then
    echo "no new daytona-shell started after the first crashed" >&2
    cat "$log" >&2 || true
    exit 1
fi
second="$(session_shell)"
wait_for_pixels 10 "${taskbar[@]}"
if ! wait_until 10 names_owned_by "$second"; then
    for name in "${names[@]}"; do
        echo "$name: owned by $(name_pid "$name" || echo nobody), expected $second" >&2
    done
    exit 1
fi
if ! logged "daytona-shell was ended by signal SIGSEGV"; then
    echo "the crash is not in $log:" >&2
    cat "$log" >&2
    exit 1
fi

# One shell, not two.
sleep 2
mapfile -t shells < <(for pid in $(pgrep -x daytona-shell || true); do
    alive "$pid" && [[ "$(tr '\0' '\n' <"/proc/$pid/cmdline" | wc -l)" == 1 ]] \
        && tr '\0' '\n' <"/proc/$pid/environ" | grep -qxF "XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR" \
        && echo "$pid"
done)
if [[ "${shells[*]}" != "$second" ]]; then
    echo "expected one daytona-shell ($second), found: ${shells[*]}" >&2
    exit 1
fi
