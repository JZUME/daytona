# SPDX-License-Identifier: GPL-3.0-or-later
# Helpers for smoke tests. Source from a test script run by run-session.sh.

# wait_for_pixels SECONDS X Y #RRGGBB [...]: take screenshots until every pixel
# matches or SECONDS pass. X and Y are logical pixels; at a higher output scale
# (DAYTONA_SCALE) they are checked at the first device pixel they cover.
# Leaves the last screenshot in $SCREENSHOT.
wait_for_pixels() {
    local seconds="$1"
    shift
    local scale="${DAYTONA_SCALE:-1}"
    local args=()
    while (($# >= 3)); do
        args+=("$(($1 * scale))" "$(($2 * scale))" "$3")
        shift 3
    done
    set -- "${args[@]}"
    SCREENSHOT="$XDG_RUNTIME_DIR/screenshot.png"
    local end=$((SECONDS + seconds))
    while true; do
        grim "$SCREENSHOT"
        if daytona-pixelcheck "$SCREENSHOT" "$@" 2>"$XDG_RUNTIME_DIR/pixelcheck.err"; then
            return 0
        fi
        if ((SECONDS >= end)); then
            cat "$XDG_RUNTIME_DIR/pixelcheck.err" >&2
            return 1
        fi
        sleep 0.2
    done
}

# alive PID: the process is running (not gone, and not a zombie: a
# container's init may never reap exited processes, and pgrep lists those).
alive() {
    local stat
    stat="$(cat "/proc/$1/stat" 2>/dev/null)" || return 1
    stat="${stat##*) }"
    [[ -n "$stat" && "${stat%% *}" != Z ]]
}

# session_shell: the PID of this session's running daytona-shell. Other
# sessions' shells (another test, the user's own desktop) are left out, and
# so are daytona-shell commands with options (--lock, --shell-failed...).
session_shell() {
    local pid
    for pid in $(pgrep -x daytona-shell || true); do
        alive "$pid" || continue
        [[ "$(tr '\0' '\n' <"/proc/$pid/cmdline" 2>/dev/null | wc -l)" == 1 ]] || continue
        if tr '\0' '\n' <"/proc/$pid/environ" 2>/dev/null \
            | grep -qxF "XDG_RUNTIME_DIR=$XDG_RUNTIME_DIR"; then
            echo "$pid"
            return 0
        fi
    done
    return 1
}

# shell_children NAME: the PIDs of the running NAME processes this session's
# shell started, one per line.
shell_children() {
    local shell pid
    shell="$(session_shell)" || return 0
    for pid in $(pgrep -P "$shell" -x "$1" || true); do
        if alive "$pid"; then
            echo "$pid"
        fi
    done
}

# wait_until SECONDS COMMAND [ARGS...]: run COMMAND until it succeeds or
# SECONDS pass.
wait_until() {
    local end=$((SECONDS + $1))
    shift
    until "$@"; do
        ((SECONDS < end)) || return 1
        sleep 0.2
    done
}

# click X Y [left|right]: a click at logical pixel X,Y, with a pointer that
# moves there in one step (wlrctl's moves are relative).
click() {
    printf 'move %d %d\nsleep 100\nclick %s\nsleep 200\n' "$1" "$2" "${3:-left}" \
        | daytona-smoke-pointer "${DAYTONA_SCREENSHOT_SIZE%x*}" "${DAYTONA_SCREENSHOT_SIZE#*x}"
}

# window_exists TITLE / window_focused TITLE / window_minimized TITLE: what
# the compositor (not the shell) reports about a window.
window_exists() { wlrctl toplevel find "title:$1"; }
window_focused() { wlrctl toplevel find "title:$1" state:focused; }
window_minimized() { wlrctl toplevel find "title:$1" state:minimized; }
