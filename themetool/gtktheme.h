// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QList>
#include <QPair>
#include <QString>

namespace Daytona {

// GTK 3 and 4 applications keep their own theme; Daytona only sets their
// icon and cursor themes (settings.ini below). Daytona 0.3 and earlier
// themed them with a "Daytona" GTK 3 theme, which daytona-themetool wrote
// to gtkUserThemeDir() for colour schemes other than Daytona Classic.

// $XDG_DATA_HOME/themes/Daytona/gtk-3.0
QString gtkUserThemeDir();

// Removes the GTK 3 theme an older daytona-themetool wrote in dir: only a
// directory it marked as generated, and only the files it wrote there.
bool removeGtkTheme(const QString &dir, QString *error);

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
