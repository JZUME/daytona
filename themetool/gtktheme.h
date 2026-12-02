// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "colours.h"

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace Daytona {

// GTK 3 applications in a Daytona session use the "Daytona" GTK theme
// (the session sets GTK_THEME=Daytona). The shipped one imports Chicago95
// unchanged; for other colour schemes daytona-themetool writes a user copy
// that imports Chicago95 and redefines its named colours.

// The Chicago95 GTK 3 stylesheet, found in the data directories, or empty.
QString findChicago95GtkCss();

// gtk.css for the scheme: an import of chicagoCss and @define-color rules.
QByteArray gtkCss(const SchemeColours &colours, const QString &chicagoCss);

// $XDG_DATA_HOME/themes/Daytona/gtk-3.0
QString gtkUserThemeDir();

// Writes or removes the generated theme in dir. As with the labwc theme, only
// a directory marked as generated is ever replaced or removed.
bool writeGtkTheme(
    const QString &dir, const SchemeColours &colours, const QString &chicagoCss, QString *error);
bool removeGtkTheme(const QString &dir, QString *error);

// GTK 2 applications in a Daytona session read three gtkrc files, which
// daytona-session lists in GTK2_RC_FILES: Daytona's defaults (Chicago95's
// own colours, icons and font), then the colours of the current scheme
// written by daytona-themetool, then Chicago95's styles without its colours
// (themes/Chicago95/gtk-2.0/daytona.rc, made when Chicago95 is staged). GTK 2
// looks a colour up when it reads a style, so the colours must come first.

// $XDG_CONFIG_HOME/daytona/gtk-2.0/gtkrc
QString gtk2RcPath();

// The scheme's colours as a gtkrc: the gtk-color-scheme Chicago95's GTK 2
// theme reads.
QByteArray gtk2Rc(const SchemeColours &colours);

// Writes or removes the generated gtkrc at path. A file Daytona did not
// generate is never replaced or removed.
bool writeGtk2Rc(const QString &path, const SchemeColours &colours, QString *error);
bool removeGtk2Rc(const QString &path, QString *error);

// $XDG_CONFIG_HOME/daytona/xdg: a configuration directory only the Daytona
// session reads. daytona-session puts it first in XDG_CONFIG_DIRS, so GTK
// reads the settings.ini Daytona writes there in Daytona sessions only, and
// the user's own $XDG_CONFIG_HOME/gtk-3.0/settings.ini, which every desktop
// reads, still wins over it.
QString sessionConfigDir();

// The settings.ini Daytona writes: sessionConfigDir()/gtk-3.0/settings.ini.
QString gtkSettingsPath();

// The user's own $XDG_CONFIG_HOME/gtk-3.0/settings.ini, which Daytona 0.3 and
// earlier wrote to. Daytona only reads it now, and moves its own old values
// out of it once (moveDaytonaGtkSettings).
QString userGtkSettingsPath();

// Sets the icon and cursor themes in a GTK settings.ini, keeping everything
// else in it.
bool setGtkSettings(const QString &path, const QString &iconTheme, const QString &cursorTheme,
    QString *error = nullptr);
// Sets the cursor theme and size in a GTK settings.ini in the same way.
bool setGtkCursorSettings(
    const QString &path, const QString &cursorTheme, int size, QString *error = nullptr);
// Sets the given keys in a GTK settings.ini's [Settings] group in the same
// way. A file that already has these values is not written.
bool setGtkSettingValues(const QString &path, const QList<QPair<QByteArray, QByteArray>> &values,
    QString *error = nullptr);

// The [Settings] group of a GTK settings.ini, key by key; empty when the file
// is missing or unreadable.
QList<QPair<QByteArray, QByteArray>> readGtkSettingValues(const QString &path);

// Moves what an older Daytona wrote to the user's settings.ini (userPath) to
// Daytona's own (sessionPath), so other desktops stop getting it: the
// Chicago95 icon theme, Daytona's cursor theme and its size, and the sound
// theme and event sounds setting. A key is only taken when it still holds
// what Daytona wrote: the icon and cursor themes only with Daytona's values,
// and nothing the user had before Daytona first changed the file (as
// settings.ini.daytona-backup, which that Daytona kept, shows). Values
// already in sessionPath are kept. A file left with nothing but what Daytona
// created is removed. Returns false, changing nothing, when a file cannot
// be written.
bool moveDaytonaGtkSettings(
    const QString &userPath, const QString &sessionPath, QString *error = nullptr);

} // namespace Daytona
