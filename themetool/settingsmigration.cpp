// SPDX-License-Identifier: GPL-3.0-or-later

#include "settingsmigration.h"

#include "gtktheme.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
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

    // Version 2 to 3 (0.4): the Run dialog's history moves from [Run] History
    // to its own file under XDG_STATE_HOME, so using Run no longer rewrites
    // the settings file. A history file already there is kept.
    void moveRunHistory(QSettings &settings)
    {
        const QString key = QStringLiteral("Run/History");
        if (!settings.contains(key))
            return;
        const QStringList history = settings.value(key).toStringList();
        const QString path = runHistoryPath();
        if (!history.isEmpty() && !QFileInfo::exists(path) && !writeRunHistory(path, history)) {
            qWarning("Cannot move the Run history to %s", qPrintable(path));
            return;
        }
        settings.remove(key);
    }

    // Version 3 to 4 (0.4): GTK 3 and later keep their own theme. Remove the
    // "Daytona" GTK 3 theme older versions generated in the user's data
    // directory for colour schemes other than Daytona Classic; nothing
    // selects it any more. Only a directory it marked as generated goes.
    void removeGtk3Theme(QSettings &)
    {
        QString error;
        if (!removeGtkTheme(gtkUserThemeDir(), &error))
            qWarning("Cannot remove the old Daytona GTK 3 theme: %s", qPrintable(error));
    }

    // Version 4 to 5 (0.4): the filtered copy of Chicago95's icons is
    // installed as the "Daytona" icon theme, not under upstream's name.
    // Rename it in the settings.ini Daytona writes (after step 2 moved
    // Daytona's values there); the user's own file is left alone.
    void renameIconTheme(QSettings &)
    {
        const QString path = gtkSettingsPath();
        for (const auto &[key, value] : readGtkSettingValues(path)) {
            if (key != "gtk-icon-theme-name" || value != "Chicago95")
                continue;
            QString error;
            if (!setGtkSettingValues(path, { { key, "Daytona" } }, &error))
                qWarning("Cannot rename the icon theme: %s", qPrintable(error));
            return;
        }
    }

    // steps[n] takes a file from version n to n + 1. Add new steps at the end
    // and raise CurrentSettingsVersion with them; never change an old one.
    using Step = void (*)(QSettings &);
    constexpr std::array<Step, CurrentSettingsVersion> Steps = {
        renameWindowsStandard,
        moveGtkSettings,
        moveRunHistory,
        removeGtk3Theme,
        renameIconTheme,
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

QString runHistoryPath()
{
    QString state = qEnvironmentVariable("XDG_STATE_HOME");
    if (state.isEmpty())
        state = QDir::homePath() + QStringLiteral("/.local/state");
    return QDir(state).filePath(QStringLiteral("daytona/run-history"));
}

QStringList readRunHistory(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
}

bool writeRunHistory(const QString &path, const QStringList &commands)
{
    if (!QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
        return false;
    for (const QString &command : commands) {
        // A line break would split one command in two.
        if (!command.contains(QLatin1Char('\n')) && !command.trimmed().isEmpty())
            file.write(command.toUtf8() + '\n');
    }
    return file.commit();
}

} // namespace Daytona
