// SPDX-License-Identifier: GPL-3.0-or-later

#include "gtktheme.h"

#include "xcursor.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <optional>

namespace Daytona {

namespace {

    const QString MarkerName = QStringLiteral(".daytona-generated");

    bool writeFile(const QString &path, const QByteArray &data, QString *error)
    {
        QSaveFile file(path);
        if (file.open(QIODevice::WriteOnly) && file.write(data) == data.size() && file.commit())
            return true;
        if (error)
            *error = QStringLiteral("%1: %2").arg(path, file.errorString());
        return false;
    }

    QString xdgHome(const char *variable, const QString &fallback)
    {
        const QString value = qEnvironmentVariable(variable);
        return value.isEmpty() ? QDir::homePath() + fallback : value;
    }

    // The key of a "key = value" line, or empty.
    QByteArray keyOf(const QByteArray &line)
    {
        const qsizetype eq = line.indexOf('=');
        return eq > 0 ? line.left(eq).trimmed() : QByteArray();
    }

    // A GTK settings.ini, line by line, so edits keep comments and other keys.
    struct SettingsFile
    {
        bool exists = false;
        QByteArray original;
        QList<QByteArray> lines;
        // The [Settings] header's line (-1 when there is none) and the line
        // after the group.
        int settingsStart = -1;
        int settingsEnd = 0;

        bool read(const QString &path, QString *error)
        {
            QFile in(path);
            exists = in.exists();
            if (exists) {
                // settings.ini is a few lines; refuse anything unreasonable.
                if (!in.open(QIODevice::ReadOnly) || in.size() > 1024 * 1024) {
                    if (error)
                        *error = QStringLiteral("Cannot read %1").arg(path);
                    return false;
                }
                original = in.readAll();
            }
            lines = original.split('\n');
            if (!lines.isEmpty() && lines.last().isEmpty())
                lines.removeLast();
            settingsEnd = lines.size();
            for (int i = 0; i < lines.size(); ++i) {
                const QByteArray line = lines[i].trimmed();
                if (line.startsWith('[')) {
                    if (settingsStart >= 0) {
                        settingsEnd = i;
                        break;
                    }
                    if (line == "[Settings]")
                        settingsStart = i;
                }
            }
            return true;
        }

        QByteArray text() const { return lines.join('\n') + '\n'; }
    };

} // namespace

QString gtkUserThemeDir()
{
    return QDir(xdgHome("XDG_DATA_HOME", QStringLiteral("/.local/share")))
        .filePath(QStringLiteral("themes/Daytona/gtk-3.0"));
}

bool removeGtkTheme(const QString &dir, QString *error)
{
    const QDir target(dir);
    if (!QFileInfo::exists(target.filePath(MarkerName)))
        return true;
    for (const QString &name : { QStringLiteral("gtk.css"), MarkerName }) {
        const QString path = target.filePath(name);
        if (QFileInfo::exists(path) && !QFile::remove(path)) {
            if (error)
                *error = QStringLiteral("Cannot remove %1").arg(path);
            return false;
        }
    }
    QDir().rmdir(dir);
    QDir().rmdir(QFileInfo(dir).absolutePath());
    return true;
}

QString sessionConfigDir()
{
    return QDir(xdgHome("XDG_CONFIG_HOME", QStringLiteral("/.config")))
        .filePath(QStringLiteral("daytona/xdg"));
}

QString gtkSettingsPath()
{
    return QDir(sessionConfigDir()).filePath(QStringLiteral("gtk-3.0/settings.ini"));
}

QString userGtkSettingsPath()
{
    return QDir(xdgHome("XDG_CONFIG_HOME", QStringLiteral("/.config")))
        .filePath(QStringLiteral("gtk-3.0/settings.ini"));
}

bool setGtkSettings(
    const QString &path, const QString &iconTheme, const QString &cursorTheme, QString *error)
{
    return setGtkSettingValues(path,
        { { "gtk-icon-theme-name", iconTheme.toUtf8() },
            { "gtk-cursor-theme-name", cursorTheme.toUtf8() } },
        error);
}

bool setGtkCursorSettings(const QString &path, const QString &cursorTheme, int size, QString *error)
{
    return setGtkSettingValues(path,
        { { "gtk-cursor-theme-name", cursorTheme.toUtf8() },
            { "gtk-cursor-theme-size", QByteArray::number(size) } },
        error);
}

bool setGtkSettingValues(
    const QString &path, const QList<QPair<QByteArray, QByteArray>> &wanted, QString *error)
{
    SettingsFile file;
    if (!file.read(path, error))
        return false;
    if (!file.exists && !QDir().mkpath(QFileInfo(path).absolutePath())) {
        if (error)
            *error = QStringLiteral("Cannot create %1").arg(QFileInfo(path).absolutePath());
        return false;
    }
    if (file.settingsStart < 0) {
        if (!file.lines.isEmpty())
            file.lines << QByteArray();
        file.lines << QByteArray("[Settings]");
        file.settingsStart = file.lines.size() - 1;
        file.settingsEnd = file.lines.size();
    }
    for (const auto &[key, value] : wanted) {
        bool found = false;
        for (int i = file.settingsStart + 1; i < file.settingsEnd; ++i) {
            if (keyOf(file.lines[i]) == key) {
                file.lines[i] = key + '=' + value;
                found = true;
            }
        }
        if (!found) {
            // Insert after the last non-blank line of the group.
            int at = file.settingsEnd;
            while (at > file.settingsStart + 1 && file.lines[at - 1].trimmed().isEmpty())
                --at;
            file.lines.insert(at, key + '=' + value);
            ++file.settingsEnd;
        }
    }
    const QByteArray updated = file.text();
    if (updated == file.original)
        return true; // nothing to change; leave the file alone
    return writeFile(path, updated, error);
}

QList<QPair<QByteArray, QByteArray>> readGtkSettingValues(const QString &path)
{
    QList<QPair<QByteArray, QByteArray>> values;
    SettingsFile file;
    if (!file.read(path, nullptr) || file.settingsStart < 0)
        return values;
    for (int i = file.settingsStart + 1; i < file.settingsEnd; ++i) {
        const QByteArray line = file.lines[i].trimmed();
        const QByteArray key = keyOf(line);
        if (!key.isEmpty())
            values.append({ key, line.mid(line.indexOf('=') + 1).trimmed() });
    }
    return values;
}

bool moveDaytonaGtkSettings(const QString &userPath, const QString &sessionPath, QString *error)
{
    const QList<QPair<QByteArray, QByteArray>> current = readGtkSettingValues(userPath);
    if (current.isEmpty())
        return true;
    // The user's file before Daytona first changed it, if Daytona did.
    const QString backupPath = userPath + QStringLiteral(".daytona-backup");
    const bool hasBackup = QFileInfo::exists(backupPath);
    const QList<QPair<QByteArray, QByteArray>> original = readGtkSettingValues(backupPath);
    auto valueIn = [](const QList<QPair<QByteArray, QByteArray>> &values,
                       const QByteArray &key) -> std::optional<QByteArray> {
        for (const auto &[k, v] : values) {
            if (k == key)
                return v;
        }
        return std::nullopt;
    };
    const QByteArray cursorTheme(CursorThemeName);
    const bool daytonaIcon = valueIn(current, "gtk-icon-theme-name") == "Chicago95";
    const bool daytonaCursor = valueIn(current, "gtk-cursor-theme-name") == cursorTheme;
    // Without a backup, only Daytona's own icon or cursor theme shows that
    // Daytona wrote this file (it made a new one, so kept no backup).
    if (!hasBackup && !daytonaIcon && !daytonaCursor)
        return true;
    // Not what the user had there before Daytona changed the file.
    auto fromDaytona = [&](const QByteArray &key, const QByteArray &value) {
        return valueIn(original, key) != value;
    };
    const bool cursorMoves = daytonaCursor && fromDaytona("gtk-cursor-theme-name", cursorTheme);

    QList<QPair<QByteArray, QByteArray>> moved;
    for (const auto &[key, value] : current) {
        bool ours = false;
        if (key == "gtk-icon-theme-name")
            ours = value == "Chicago95" && fromDaytona(key, value);
        else if (key == "gtk-cursor-theme-name" || key == "gtk-cursor-theme-size")
            ours = cursorMoves;
        else if (key == "gtk-sound-theme-name" || key == "gtk-enable-event-sounds")
            ours = fromDaytona(key, value);
        if (ours && !valueIn(moved, key))
            moved.append({ key, value });
    }
    if (moved.isEmpty())
        return true;

    // Daytona's own file first: what is already there is newer.
    const QList<QPair<QByteArray, QByteArray>> session = readGtkSettingValues(sessionPath);
    QList<QPair<QByteArray, QByteArray>> missing;
    for (const auto &entry : moved) {
        if (!valueIn(session, entry.first))
            missing.append(entry);
    }
    if (!missing.isEmpty() && !setGtkSettingValues(sessionPath, missing, error))
        return false;

    SettingsFile file;
    if (!file.read(userPath, error))
        return false;
    for (int i = file.settingsEnd - 1; i > file.settingsStart; --i) {
        if (valueIn(moved, keyOf(file.lines[i]))) {
            file.lines.removeAt(i);
            --file.settingsEnd;
        }
    }
    const QByteArray updated = file.text();
    bool empty = true;
    for (const QByteArray &line : std::as_const(file.lines)) {
        const QByteArray trimmed = line.trimmed();
        if (!trimmed.isEmpty() && trimmed != "[Settings]")
            empty = false;
    }
    if (!hasBackup && empty) {
        // Daytona made this file, and nothing else is in it.
        if (!QFile::remove(userPath)) {
            if (error)
                *error = QStringLiteral("Cannot remove %1").arg(userPath);
            return false;
        }
        return true;
    }
    if (!writeFile(userPath, updated, error))
        return false;
    // Back to what the user had: the backup has nothing more to keep.
    QFile backup(backupPath);
    if (hasBackup && backup.open(QIODevice::ReadOnly) && backup.readAll() == updated) {
        backup.close();
        QFile::remove(backupPath);
    }
    return true;
}

} // namespace Daytona
