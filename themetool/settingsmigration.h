// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QString>

class QSettings;

namespace Daytona {

// daytona.ini's [General] SettingsVersion. A file without it is version 0:
// every file written before versions were kept (0.3.0 and earlier).
//
// When a release changes where a setting lives or what it is called, it adds
// a step to settingsmigration.cpp and raises this by one, instead of
// checking for the old form wherever the setting is read.
inline constexpr int CurrentSettingsVersion = 1;

// The INI key, in QSettings' form (a key with no group is in [General]).
inline constexpr char SettingsVersionKey[] = "SettingsVersion";

enum class SettingsMigration
{
    // No file yet: nothing to do.
    Missing,
    // Already at CurrentSettingsVersion.
    UpToDate,
    // Brought up to CurrentSettingsVersion, with a backup beside it.
    Migrated,
    // Written by a newer Daytona than this one: left alone.
    Newer,
    // The backup or the migrated file could not be written; error says why.
    Failed,
};

// The file's SettingsVersion: 0 when it has none (or an unreadable one).
int settingsVersion(const QSettings &settings);

// Runs every migration step from the file's version up to
// CurrentSettingsVersion, in order, and records the new version. Before
// changing anything it copies the file to "<file>.bak-v<old version>".
// Lives here rather than in the shell so daytona-themetool, which writes the
// same file, runs it too. Run it before anything reads the file.
SettingsMigration migrateSettingsFile(const QString &path, QString *error = nullptr);

// For a writer that may be creating the file: records the current version
// in a file that has none, so a new file is never taken for version 0.
// Only call it on a file migrateSettingsFile() has already seen.
void stampSettingsVersion(QSettings &settings);

} // namespace Daytona
