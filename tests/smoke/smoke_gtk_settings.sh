#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Daytona's GTK settings apply in the Daytona session only (issue #47). The
# session starts with a daytona.ini from before settings version 2 and the
# user's ~/.config/gtk-3.0/settings.ini as Daytona 0.3 left it (see
# gtk-settings/): Daytona's values move to its own settings.ini (the icon
# theme renamed to Daytona, settings version 5), the user's
# are kept, and applying a colour scheme then changes neither the user's file
# nor GSettings.
set -euo pipefail
source "$(dirname "$0")/lib.sh"

user="$XDG_CONFIG_HOME/gtk-3.0/settings.ini"
own="$XDG_CONFIG_HOME/daytona/xdg/gtk-3.0/settings.ini"

# The shell migrates daytona.ini, and with it the GTK settings, as it starts.
if ! wait_until 20 grep -q '^SettingsVersion=' "$XDG_CONFIG_HOME/daytona/daytona.ini"; then
    echo "the shell did not migrate daytona.ini" >&2
    exit 1
fi

expected=$'# my settings\n[Settings]\ngtk-font-name=Sans 9'
if [[ "$(cat "$user")" != "$expected" ]]; then
    echo "the user's settings.ini still has Daytona's settings:" >&2
    cat "$user" >&2
    exit 1
fi
if [[ -e "$user.daytona-backup" ]]; then
    echo "the backup of the user's own settings was kept although nothing differs" >&2
    exit 1
fi
for line in gtk-icon-theme-name=Daytona 'gtk-cursor-theme-name=Daytona Cursors' \
    gtk-cursor-theme-size=32 gtk-sound-theme-name=retro gtk-enable-event-sounds=1; do
    if ! grep -qxF "$line" "$own"; then
        echo "Daytona's settings.ini lacks $line:" >&2
        cat "$own" >&2 2>/dev/null || true
        exit 1
    fi
done
case ":$XDG_CONFIG_DIRS:" in
":$XDG_CONFIG_HOME/daytona/xdg:"*) ;;
*)
    echo "XDG_CONFIG_DIRS does not start with Daytona's directory: $XDG_CONFIG_DIRS" >&2
    exit 1
    ;;
esac

# A colour scheme writes Daytona's file only. gsettings is a stand-in that
# records what it is asked to do.
bin="$XDG_RUNTIME_DIR/gsettings-bin"
mkdir -p "$bin"
cat >"$bin/gsettings" <<SCRIPT
#!/bin/sh
echo "\$*" >>"$XDG_RUNTIME_DIR/gsettings.log"
SCRIPT
chmod +x "$bin/gsettings"
before="$(sha256sum "$user")"
rm -f "$own"
PATH="$bin:$PATH" daytona-themetool apply --scheme "High Contrast Black" >/dev/null
if [[ "$(sha256sum "$user")" != "$before" ]]; then
    echo "applying a colour scheme changed the user's settings.ini:" >&2
    cat "$user" >&2
    exit 1
fi
if [[ -e "$user.daytona-backup" ]]; then
    echo "applying a colour scheme backed up the user's settings.ini" >&2
    exit 1
fi
if ! grep -qxF gtk-icon-theme-name=Daytona "$own"; then
    echo "applying a colour scheme did not write Daytona's settings.ini" >&2
    exit 1
fi
if grep -q '^set' "$XDG_RUNTIME_DIR/gsettings.log" 2>/dev/null; then
    echo "GSettings was changed:" >&2
    cat "$XDG_RUNTIME_DIR/gsettings.log" >&2
    exit 1
fi
