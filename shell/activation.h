// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QProcessEnvironment>
#include <QString>

namespace Daytona {

// An xdg-activation token (xdg-activation-v1) for a program the user just
// asked to start, from the compositor, for the shell's last input event.
// The new program passes it back when it shows its window, so labwc knows
// the window was asked for and brings it to the front; a single-instance
// program that is already running raises its window with it. appId is the
// desktop file ID without ".desktop", or empty. Returns an empty string
// outside a Wayland session, or when the compositor gives none.
QString requestActivationToken(const QString &appId = {});

// The environment for a program the shell starts: base with the token as
// XDG_ACTIVATION_TOKEN (Wayland) and DESKTOP_STARTUP_ID (X11 programs under
// Xwayland). Without a token, both are removed, so a program never gets a
// stale one the shell itself was started with.
QProcessEnvironment launchEnvironment(QProcessEnvironment base, const QString &token);

} // namespace Daytona
