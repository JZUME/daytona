#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Checks the staged Chicago95 tree (scripts/stage-chicago95.py): no Windows
logo, no icons that replace an application's own, every icon Daytona's
shell asks for still there, the GTK 2 theme and nothing else, all under
Daytona's own names, and no broken links.

Usage: tests/check_chicago95.py STAGE_DIR
"""

import sys
from pathlib import Path

stage = Path(sys.argv[1])
icons = stage / "icons" / "Daytona"
theme = stage / "themes" / "Daytona"
names = {p.stem for p in icons.rglob("*") if p.suffix in (".png", ".svg")}
failures = []

# Installed under Daytona's own name, never upstream's, so upstream
# Chicago95 can be installed beside it.
for kind in ("icons", "themes"):
    if (stage / kind / "Chicago95").exists():
        failures.append(f"something is staged under {kind}/Chicago95")
index = (icons / "index.theme").read_text(encoding="utf-8")
for line in ("Name=Daytona", "Inherits=hicolor"):
    if line not in index.splitlines():
        failures.append(f"the icon theme's index.theme lacks {line}")

for name in ("start-here", "distributor-logo", "xfdesktop-menu", "xfce4-whiskermenu",
             "gnome-main-menu", "software-update-urgent",
             "application-x-ms-dos-executable", "wine"):
    if name in names:
        failures.append(f"Windows logo icon {name} is installed")
logos = sorted(str(p.relative_to(theme)) for p in theme.rglob("windows*.png"))
if logos:
    failures.append(f"Windows logo theme images are installed: {logos}")

for name in ("firefox", "libreoffice-writer", "gimp", "thunderbird", "google-chrome",
             "gnome-terminal", "xfce4-terminal", "org.xfce.thunar", "pidgin",
             "spotify-client", "virtualbox", "com.visualstudio.code"):
    if name in names:
        failures.append(f"application icon {name} is installed")
branded = sorted(n for n in names if n.startswith(("org.", "com.")))
if branded:
    failures.append(f"application ID icons are installed: {branded[:10]}")

# Icons the shell, Control Panel and dialogs ask for by name.
for name in ("application-x-executable", "applications-other", "folder-documents",
             "folder-open", "input-mouse", "preferences-desktop-display",
             "preferences-system", "preferences-system-windows", "system-run",
             "system-search", "system-shutdown", "text-x-generic",
             "utilities-terminal", "accessories-text-editor", "internet-web-browser",
             "computer", "user-trash", "folder"):
    if name not in names:
        failures.append(f"system icon {name} is missing")

# The GTK 2 theme, which the Daytona session uses (session/gtk-2.0/gtkrc).
if not (theme / "gtk-2.0" / "gtkrc").is_file():
    failures.append("the GTK 2 theme (gtk-2.0/gtkrc) is missing")

# GTK 2 only: GTK 3 and 4 applications keep their own theme, and the other
# desktops' window manager and panel themes are not Daytona's.
others = sorted(p.name for p in theme.iterdir() if p.name != "gtk-2.0")
if others:
    failures.append(f"themes other than GTK 2 are installed: {others}")

broken = sorted(str(p.relative_to(stage)) for p in stage.rglob("*")
                if p.is_symlink() and not p.exists())
if broken:
    failures.append(f"broken links: {broken[:10]}")

for failure in failures:
    print("FAIL:", failure)
if failures:
    sys.exit(1)
print(f"Daytona icon and GTK 2 stage OK: {len(names)} icon names")
