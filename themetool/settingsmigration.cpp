// SPDX-License-Identifier: GPL-3.0-or-later

#include "settingsmigration.h"

#include "gtktheme.h"

#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <array>

namespace Daytona {

namespace {

    // Version 0 to 1 (0.3.x): Daytona Classic was called "Windows Standard"
    // before 0.3. Until 1 every read of the scheme name aliased it.
    void renameWindowsStandard(QSettings &settings)
    {
        const QString key = QStringLiteral("Appearance/ColourScheme");
        const QString name = settings.value(key).toString().trimmed();
        if (name.compare(QLatin1String("Windows Standard"), Qt::CaseInsensitive) == 0)
            settings.setValue(key, QStringLiteral("Daytona Classic"));
    }

    // Version 1 to 2 (0.4): Daytona wrote its GTK icon, cursor and sound
    // settings to the user's own ~/.config/gtk-3.0/settings.ini, which every
    // desktop reads. They now live in a directory only the Daytona session
    // reads (sessionConfigDir()); move what is still Daytona's there.
    void moveGtkSettings(QSettings &)
    {
        QString error;
        if (!moveDaytonaGtkSettings(userGtkSettingsPath(), gtkSettingsPath(), &error))
            qWarning("Cannot move Daytona's GTK settings: %s", qPrintable(error));
    }

    // steps[n] takes a file from version n to n + 1. Add new steps at the end
    // and raise CurrentSettingsVersion with them; never change an old one.
    using Step = void (*)(QSettings &);
    constexpr std::array<Step, CurrentSettingsVersion> Steps = {
        renameWindowsStandard,
        moveGtkSettings,
    };

    void setError(QString *error, const QString &text)
    {
        if (error)
            *error = text;
    }

} // namespace

int settingsVersion(const QSettings &settings)
{
    bool ok = false;
    const int version
        = settings.value(QLatin1String(SettingsVersionKey)).toString().trimmed().toInt(&ok);
    return ok && version > 0 ? version : 0;
}

SettingsMigration migrateSettingsFile(const QString &path, QString *error)
{
    if (!QFileInfo::exists(path))
        return SettingsMigration::Missing;

    int from = 0;
    {
        const QSettings settings(path, QSettings::IniFormat);
        from = settingsVersion(settings);
    }
    if (from == CurrentSettingsVersion)
        return SettingsMigration::UpToDate;
    if (from > CurrentSettingsVersion) {
        setError(error,
            QStringLiteral("%1 is from a newer Daytona (settings version %2, this one knows %3);"
                           " leaving it as it is")
                .arg(path)
                .arg(from)
                .arg(CurrentSettingsVersion));
        return SettingsMigration::Newer;
    }

    // A backup from an earlier run (going back to an older package and
    // forward again) is replaced: this file is the one to keep.
    const QString backup = path + QStringLiteral(".bak-v") + QString::number(from);
    if (QFileInfo::exists(backup) && !QFile::remove(backup)) {
        setError(error, QStringLiteral("Cannot replace the backup %1").arg(backup));
        return SettingsMigration::Failed;
    }
    if (!QFile::copy(path, backup)) {
        setError(error, QStringLiteral("Cannot back up %1 to %2").arg(path, backup));
        return SettingsMigration::Failed;
    }

    QSettings settings(path, QSettings::IniFormat);
    for (int version = from; version < CurrentSettingsVersion; ++version)
        Steps[size_t(version)](settings);
    settings.setValue(QLatin1String(SettingsVersionKey), CurrentSettingsVersion);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        setError(error, QStringLiteral("Cannot write %1; its backup is %2").arg(path, backup));
        return SettingsMigration::Failed;
    }
    return SettingsMigration::Migrated;
}

void stampSettingsVersion(QSettings &settings)
{
    if (!settings.contains(QLatin1String(SettingsVersionKey)))
        settings.setValue(QLatin1String(SettingsVersionKey), CurrentSettingsVersion);
}

} // namespace Daytona
