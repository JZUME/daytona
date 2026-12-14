#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Mouse and Keyboard Properties' options reach labwc through rc.xml:
# daytona-shell --labwc-rc (as daytona-session runs it at log on, and as the
# dialogs' Apply does) writes them into a session configuration directory,
# and labwc starts and reconfigures with that file without errors. Run in
# a second, headless labwc, as the smoke session's own reads the installed
# directory.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

installed="$(dirname "$(command -v daytona-shell)")/../share/daytona/labwc"
config="$XDG_RUNTIME_DIR/input-labwc"
mkdir -p "$config"
for file in "$installed"/*; do
    ln -sfn "$file" "$config/"
done

# A configuration of the test's own: the session's shell writes its
# daytona.ini as it starts, and could overwrite what is added here (#113).
export XDG_CONFIG_HOME="$XDG_RUNTIME_DIR/input-config"
mkdir -p "$XDG_CONFIG_HOME/daytona"
cat >>"$XDG_CONFIG_HOME/daytona/daytona.ini" <<INI
[Mouse]
LeftHanded=true
PointerSpeed=-0.4
EnhancePointerPrecision=false
DoubleClickTime=300
TouchpadTap=false
TouchpadNaturalScroll=true
[Keyboard]
RepeatDelay=250
RepeatRate=30
INI
daytona-shell --labwc-rc "$config"
for expected in '<leftHanded>yes</leftHanded>' '<pointerSpeed>-0.40</pointerSpeed>' \
    '<accelProfile>flat</accelProfile>' '<tap>no</tap>' '<naturalScroll>yes</naturalScroll>' \
    '<repeatRate>30</repeatRate>' '<repeatDelay>250</repeatDelay>' \
    '<doubleClickTime>300</doubleClickTime>'; do
    if ! grep -qF "$expected" "$config/rc.xml"; then
        echo "rc.xml lacks $expected:" >&2
        cat "$config/rc.xml" >&2
        exit 1
    fi
done
if [[ -L "$config/rc.xml" ]]; then
    echo "rc.xml is still the installed file's link" >&2
    exit 1
fi

labwc="$(dirname "$(command -v daytona-shell)")/../libexec/daytona/labwc"
[[ -x "$labwc" ]] || labwc=labwc
log="$XDG_RUNTIME_DIR/input-labwc.log"
env -u WAYLAND_DISPLAY -u LABWC_PID WLR_BACKENDS=headless WLR_HEADLESS_OUTPUTS=1 \
    "$labwc" --config-dir "$config" >"$log" 2>&1 &
pid=$!
trap 'kill $pid 2>/dev/null || true' EXIT
sleep 1
if ! kill -0 "$pid" 2>/dev/null; then
    echo "labwc did not start with the generated rc.xml:" >&2
    cat "$log" >&2
    exit 1
fi

# Applying again (the dialogs' Apply) and reconfiguring.
sed -i 's/^RepeatRate=30/RepeatRate=10/' "$XDG_CONFIG_HOME/daytona/daytona.ini"
daytona-shell --labwc-rc "$config"
grep -qF '<repeatRate>10</repeatRate>' "$config/rc.xml"
kill -HUP "$pid"
sleep 1
if ! kill -0 "$pid" 2>/dev/null; then
    echo "labwc exited when reconfigured:" >&2
    cat "$log" >&2
    exit 1
fi
if grep -iE 'error|invalid' "$log" | grep -iv 'xwayland\|EGL\|DRM\|libinput\|portal'; then
    echo "labwc reported errors with the generated rc.xml:" >&2
    cat "$log" >&2
    exit 1
fi
