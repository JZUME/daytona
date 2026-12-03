// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "colours.h"
#include "inputoptions.h"

#include <QByteArray>
#include <QString>

namespace Daytona {

// How the Effects tab's settings reach the programs that apply them. Large
// icons need nothing here: the desktop follows Settings itself.

// "Show window contents while dragging": labwc's rc.xml with
// <resize><drawContents> set. Checked (full) is labwc's default and leaves
// rc unchanged; unchecked adds the block, so labwc resizes windows as an
// outline, as NT did. labwc 0.8.3 always moves windows with their contents.
// Any block added before is taken out first, so the result never depends on
// what rc held.
QByteArray labwcRcXml(const QByteArray &rc, bool dragFullWindows);

// The Appearance tab's title bar and menu fonts (CaptionFont and MenuFont)
// as a marked <theme> block at the end of rc.xml, after the shipped fonts so
// that it wins. Fonts the scheme does not set keep the shipped ones; with
// none, any block added before is taken out.
QByteArray labwcRcWithFonts(const QByteArray &rc, const SchemeFonts &fonts);

// Rewrites rc.xml in labwc's configuration directory (daytona-session's,
// labwcConfigDir()) for dragFullWindows, the mouse and keyboard options
// (labwcRcWithInput) and the colour scheme's fonts (from colors.ini,
// labwcRcWithFonts). The session links the installed rc.xml there; the
// link is replaced by a file. labwc reads it when it starts or is
// reconfigured.
bool writeLabwcRc(
    const QString &dir, bool dragFullWindows, const InputOptions &input, QString *error = nullptr);

// "Smooth edges of screen fonts": $XDG_CONFIG_HOME/daytona/fonts.conf, a
// fontconfig file that loads the system's configuration and then turns
// antialiasing off. daytona-session points FONTCONFIG_FILE at it when it
// exists, so the change applies to the next session only, and only to it.
QString fontconfigFilePath();
QByteArray fontconfigFile();
// Writes the file (smooth false) or removes it (smooth true).
bool writeFontSmoothing(bool smooth, QString *error = nullptr);

} // namespace Daytona
