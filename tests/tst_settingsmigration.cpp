// SPDX-License-Identifier: GPL-3.0-or-later

#include "gtktheme.h"
#include "settingsmigration.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTest>

using Daytona::CurrentSettingsVersion;
using Daytona::migrateSettingsFile;
using Daytona::SettingsMigration;
using Daytona::settingsVersion;

class TestSettingsMigration : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    QString path(const QString &name) const { return m_dir.filePath(name); }

    static void writeFile(const QString &file, const QByteArray &contents)
    {
        QFile f(file);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(contents);
    }

    static QByteArray readFile(const QString &file)
    {
        QFile f(file);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }

    static QString value(const QString &file, const QString &key)
    {
        return QSettings(file, QSettings::IniFormat).value(key).toString();
    }

    // A daytona.ini as 0.3.0 wrote it: no SettingsVersion.
    static QByteArray version0()
    {
        return "[Appearance]\nColourScheme=Windows Standard\nWallpaper=/tmp/wall.bmp\n"
               "[Taskbar]\nEdge=top\n";
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Step 2 moves GTK settings under XDG_CONFIG_HOME: never the real one.
        QVERIFY(m_dir.isValid());
        qputenv("XDG_CONFIG_HOME", m_dir.filePath(QStringLiteral("config")).toUtf8());
        // Step 3 moves the Run history under XDG_STATE_HOME.
        qputenv("XDG_STATE_HOME", m_dir.filePath(QStringLiteral("state")).toUtf8());
        // Step 4 removes the old GTK 3 theme under XDG_DATA_HOME.
        qputenv("XDG_DATA_HOME", m_dir.filePath(QStringLiteral("data")).toUtf8());
    }

    void missingFile()
    {
        const QString file = path(QStringLiteral("missing.ini"));
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Missing);
        // Nothing is created.
        QVERIFY(!QFileInfo::exists(file));
    }

    void fromVersion0()
    {
        const QString file = path(QStringLiteral("v0.ini"));
        writeFile(file, version0());
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QCOMPARE(settingsVersion(QSettings(file, QSettings::IniFormat)), CurrentSettingsVersion);
        // Settings no step touches are kept.
        QCOMPARE(
            value(file, QStringLiteral("Appearance/Wallpaper")), QStringLiteral("/tmp/wall.bmp"));
        QCOMPARE(value(file, QStringLiteral("Taskbar/Edge")), QStringLiteral("top"));
        // [General] SettingsVersion, as the issue and docs name it.
        QVERIFY(readFile(file).contains("[General]\nSettingsVersion="));
        // The backup is the file as it was.
        QCOMPARE(readFile(file + QStringLiteral(".bak-v0")), version0());

        // Once only: a second start-up changes nothing and backs up nothing.
        QFile::remove(file + QStringLiteral(".bak-v0"));
        const QByteArray migrated = readFile(file);
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::UpToDate);
        QCOMPARE(readFile(file), migrated);
        QVERIFY(!QFileInfo::exists(file + QStringLiteral(".bak-v0")));
    }

    void step1RenamesWindowsStandard_data()
    {
        QTest::addColumn<QByteArray>("contents");
        QTest::addColumn<QString>("expected");
        QTest::newRow("old name") << QByteArray("[Appearance]\nColourScheme=Windows Standard\n")
                                  << QStringLiteral("Daytona Classic");
        QTest::newRow("any case") << QByteArray("[Appearance]\nColourScheme=windows standard\n")
                                  << QStringLiteral("Daytona Classic");
        QTest::newRow("other scheme")
            << QByteArray("[Appearance]\nColourScheme=Dangerous Creatures\n")
            << QStringLiteral("Dangerous Creatures");
        QTest::newRow("no scheme") << QByteArray("[Taskbar]\nEdge=left\n") << QString();
    }

    void step1RenamesWindowsStandard()
    {
        QFETCH(QByteArray, contents);
        QFETCH(QString, expected);
        const QString file = path(QStringLiteral("step1-%1.ini").arg(QTest::currentDataTag()));
        writeFile(file, contents);
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QCOMPARE(value(file, QStringLiteral("Appearance/ColourScheme")), expected);
    }

    void step2MovesGtkSettings()
    {
        // Version 1, as 0.4 development builds wrote it, with the GTK
        // settings Daytona 0.3 left in the user's own settings.ini.
        const QString file = path(QStringLiteral("step2.ini"));
        writeFile(file, "[General]\nSettingsVersion=1\n");
        const QString user = Daytona::userGtkSettingsPath();
        QVERIFY(QDir().mkpath(QFileInfo(user).absolutePath()));
        writeFile(user, "[Settings]\ngtk-font-name=Sans 9\ngtk-icon-theme-name=Chicago95\n");
        writeFile(user + QStringLiteral(".daytona-backup"), "[Settings]\ngtk-font-name=Sans 9\n");
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QCOMPARE(readFile(user), QByteArray("[Settings]\ngtk-font-name=Sans 9\n"));
        // Step 5 then gives the icon theme its new name.
        QCOMPARE(readFile(Daytona::gtkSettingsPath()),
            QByteArray("[Settings]\ngtk-icon-theme-name=Daytona\n"));
        QVERIFY(QFile::remove(user));
        QVERIFY(QFile::remove(Daytona::gtkSettingsPath()));
    }

    void step3MovesRunHistory()
    {
        const QString file = path(QStringLiteral("step3.ini"));
        writeFile(file, "[General]\nSettingsVersion=2\n[Run]\nHistory=notepad, \"a, b\"\n");
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QVERIFY(!QSettings(file, QSettings::IniFormat).contains(QStringLiteral("Run/History")));
        const QString history = Daytona::runHistoryPath();
        QCOMPARE(readFile(history), QByteArray("notepad\na, b\n"));

        // A history file already there wins; the old key still goes.
        // A new file: QSettings caches a file it read in this second.
        const QString again = path(QStringLiteral("step3b.ini"));
        writeFile(again, "[General]\nSettingsVersion=2\n[Run]\nHistory=old\n");
        QCOMPARE(migrateSettingsFile(again), SettingsMigration::Migrated);
        QVERIFY(!QSettings(again, QSettings::IniFormat).contains(QStringLiteral("Run/History")));
        QCOMPARE(readFile(history), QByteArray("notepad\na, b\n"));
        QVERIFY(QFile::remove(history));
    }

    void step4RemovesGtk3Theme()
    {
        // The GTK 3 theme an older daytona-themetool generated, beside the
        // labwc theme it still writes.
        const QString dir = Daytona::gtkUserThemeDir();
        QVERIFY(QDir().mkpath(dir));
        writeFile(dir + QStringLiteral("/.daytona-generated"), "Generated by daytona-themetool.\n");
        writeFile(dir + QStringLiteral("/gtk.css"), "@import url(\"file:///c.css\");\n");
        const QString themes = QFileInfo(dir).absolutePath();
        QVERIFY(QDir().mkpath(themes + QStringLiteral("/openbox-3")));

        const QString file = path(QStringLiteral("step4.ini"));
        writeFile(file, "[General]\nSettingsVersion=3\n");
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QVERIFY(!QFileInfo::exists(dir));
        QVERIFY(QFileInfo::exists(themes + QStringLiteral("/openbox-3")));

        // A theme the user made there is left alone.
        QVERIFY(QDir().mkpath(dir));
        writeFile(dir + QStringLiteral("/gtk.css"), "/* mine */");
        // A new file: QSettings caches a file it read in this second.
        const QString again = path(QStringLiteral("step4b.ini"));
        writeFile(again, "[General]\nSettingsVersion=3\n");
        QCOMPARE(migrateSettingsFile(again), SettingsMigration::Migrated);
        QCOMPARE(readFile(dir + QStringLiteral("/gtk.css")), QByteArray("/* mine */"));
        QVERIFY(QDir(themes).removeRecursively());
    }

    void step5RenamesIconTheme()
    {
        const QString own = Daytona::gtkSettingsPath();
        QVERIFY(QDir().mkpath(QFileInfo(own).absolutePath()));
        writeFile(own,
            "[Settings]\ngtk-icon-theme-name=Chicago95\ngtk-cursor-theme-name=Daytona Cursors\n");
        const QString file = path(QStringLiteral("step5.ini"));
        writeFile(file, "[General]\nSettingsVersion=4\n");
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        const QByteArray renamed
            = "[Settings]\ngtk-icon-theme-name=Daytona\ngtk-cursor-theme-name=Daytona Cursors\n";
        QCOMPARE(readFile(own), renamed);

        // Another icon theme there is kept, and the user's own file is never
        // touched.
        writeFile(own, "[Settings]\ngtk-icon-theme-name=Papirus\n");
        const QString user = Daytona::userGtkSettingsPath();
        QVERIFY(QDir().mkpath(QFileInfo(user).absolutePath()));
        writeFile(user, "[Settings]\ngtk-icon-theme-name=Chicago95\n");
        // A new file: QSettings caches a file it read in this second.
        const QString again = path(QStringLiteral("step5b.ini"));
        writeFile(again, "[General]\nSettingsVersion=4\n");
        QCOMPARE(migrateSettingsFile(again), SettingsMigration::Migrated);
        QCOMPARE(readFile(own), QByteArray("[Settings]\ngtk-icon-theme-name=Papirus\n"));
        QCOMPARE(readFile(user), QByteArray("[Settings]\ngtk-icon-theme-name=Chicago95\n"));
        QVERIFY(QFile::remove(own));
        QVERIFY(QFile::remove(user));
    }

    void unreadableVersionIsVersion0()
    {
        const QString file = path(QStringLiteral("garbage.ini"));
        writeFile(
            file, "[General]\nSettingsVersion=abc\n[Appearance]\nColourScheme=Windows Standard\n");
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QCOMPARE(value(file, QStringLiteral("Appearance/ColourScheme")),
            QStringLiteral("Daytona Classic"));
        QVERIFY(QFileInfo::exists(file + QStringLiteral(".bak-v0")));
    }

    void newerFileIsLeftAlone()
    {
        // Going back to an older package must not rewrite a newer file.
        const QString file = path(QStringLiteral("newer.ini"));
        const QByteArray contents
            = "[General]\nSettingsVersion=" + QByteArray::number(CurrentSettingsVersion + 1)
            + "\n[Appearance]\nColourScheme=Windows Standard\n";
        writeFile(file, contents);
        QString error;
        QCOMPARE(migrateSettingsFile(file, &error), SettingsMigration::Newer);
        QVERIFY(error.contains(QStringLiteral("newer")));
        QCOMPARE(readFile(file), contents);
        QVERIFY(!QFileInfo::exists(
            file + QStringLiteral(".bak-v") + QString::number(CurrentSettingsVersion + 1)));
    }

    void oldBackupIsReplaced()
    {
        const QString file = path(QStringLiteral("rebackup.ini"));
        writeFile(file + QStringLiteral(".bak-v0"), "stale\n");
        writeFile(file, version0());
        QCOMPARE(migrateSettingsFile(file), SettingsMigration::Migrated);
        QCOMPARE(readFile(file + QStringLiteral(".bak-v0")), version0());
    }

    void stampOnlyWhenMissing()
    {
        const QString file = path(QStringLiteral("stamp.ini"));
        {
            QSettings settings(file, QSettings::IniFormat);
            Daytona::stampSettingsVersion(settings);
        }
        QCOMPARE(settingsVersion(QSettings(file, QSettings::IniFormat)), CurrentSettingsVersion);
        writeFile(file, "[General]\nSettingsVersion=99\n");
        {
            QSettings settings(file, QSettings::IniFormat);
            Daytona::stampSettingsVersion(settings);
        }
        QCOMPARE(settingsVersion(QSettings(file, QSettings::IniFormat)), 99);
    }
};

QTEST_GUILESS_MAIN(TestSettingsMigration)
#include "tst_settingsmigration.moc"
