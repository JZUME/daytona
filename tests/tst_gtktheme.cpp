// SPDX-License-Identifier: GPL-3.0-or-later

#include "colourscheme.h"
#include "gtktheme.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QTest>

using namespace Daytona;

namespace {

QByteArray readAll(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void writeAll(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(data);
}

} // namespace

class TestGtkTheme : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void cssImportsChicagoAndRedefinesColours()
    {
        const ColourScheme scheme = *builtInScheme(QStringLiteral("High Contrast Black"));
        const QByteArray css
            = gtkCss(scheme.colours, QStringLiteral("/usr/share/themes/Chicago 95/gtk.css"));
        QVERIFY(css.contains("@import url(\"file:///usr/share/themes/Chicago%2095/gtk.css\");"));
        QVERIFY(css.contains("@define-color bg_color #000000;"));
        QVERIFY(css.contains("@define-color fg_color #ffffff;"));
        QVERIFY(css.contains("@define-color selected_bg_color #800080;"));
        QVERIFY(css.contains("@define-color text_color_light #00ff00;"));
        QVERIFY(css.contains("@define-color window_title_bg_color #800080;"));
        QVERIFY(css.contains("@define-color inactive_title_bg_color #008000;"));
        // The import comes before the definitions, which must override it.
        QVERIFY(css.indexOf("@import") < css.indexOf("@define-color"));
    }

    void writeAndRemove()
    {
        QTemporaryDir data;
        const QString dir = data.filePath(QStringLiteral("themes/Daytona/gtk-3.0"));
        QString error;
        QVERIFY(!writeGtkTheme(dir, standardColours(), QString(), &error)); // no Chicago95
        QVERIFY2(writeGtkTheme(dir, standardColours(), QStringLiteral("/c.css"), &error),
            qPrintable(error));
        QVERIFY(readAll(dir + QStringLiteral("/gtk.css")).contains("file:///c.css"));
        QVERIFY(removeGtkTheme(dir, &error));
        QVERIFY(!QDir(data.filePath(QStringLiteral("themes/Daytona"))).exists());

        // A theme the user made is never touched.
        writeAll(dir + QStringLiteral("/gtk.css"), "/* mine */");
        QVERIFY(!writeGtkTheme(dir, standardColours(), QStringLiteral("/c.css"), &error));
        QVERIFY(removeGtkTheme(dir, &error));
        QCOMPARE(readAll(dir + QStringLiteral("/gtk.css")), QByteArray("/* mine */"));
    }

    void settingsCreated()
    {
        QTemporaryDir config;
        const QString path = config.filePath(QStringLiteral("gtk-3.0/settings.ini"));
        QVERIFY(setGtkSettings(path, QStringLiteral("Icons"), QStringLiteral("Cursors")));
        QCOMPARE(readAll(path),
            QByteArray("[Settings]\ngtk-icon-theme-name=Icons\ngtk-cursor-theme-name=Cursors\n"));
    }

    void settingsPreserved()
    {
        QTemporaryDir config;
        const QString path = config.filePath(QStringLiteral("settings.ini"));
        const QByteArray original = "# my settings\n[Settings]\ngtk-font-name=Sans 9\n"
                                    "gtk-icon-theme-name = Papirus\n\n[Other]\nx=1\n";
        writeAll(path, original);
        QVERIFY(setGtkSettings(path, QStringLiteral("Chicago95"), QStringLiteral("C95")));
        QCOMPARE(readAll(path),
            QByteArray("# my settings\n[Settings]\ngtk-font-name=Sans 9\n"
                       "gtk-icon-theme-name=Chicago95\ngtk-cursor-theme-name=C95\n\n"
                       "[Other]\nx=1\n"));
        // Daytona's own file needs no backup.
        QVERIFY(!QFile::exists(path + QStringLiteral(".daytona-backup")));
    }

    void paths()
    {
        QTemporaryDir config;
        const QByteArray saved = qgetenv("XDG_CONFIG_HOME");
        qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
        QCOMPARE(sessionConfigDir(), config.filePath(QStringLiteral("daytona/xdg")));
        QCOMPARE(
            gtkSettingsPath(), config.filePath(QStringLiteral("daytona/xdg/gtk-3.0/settings.ini")));
        QCOMPARE(userGtkSettingsPath(), config.filePath(QStringLiteral("gtk-3.0/settings.ini")));
        qputenv("XDG_CONFIG_HOME", saved);
    }

    void moveFromCreatedFile()
    {
        // Daytona 0.3 made the user's file: it all moves, and the file goes.
        QTemporaryDir config;
        const QString user = config.filePath(QStringLiteral("user/settings.ini"));
        const QString own = config.filePath(QStringLiteral("own/settings.ini"));
        writeAll(user,
            "[Settings]\ngtk-icon-theme-name=Chicago95\ngtk-cursor-theme-name=Daytona Cursors\n"
            "gtk-cursor-theme-size=64\ngtk-sound-theme-name=freedesktop\n"
            "gtk-enable-event-sounds=0\n");
        QString error;
        QVERIFY2(moveDaytonaGtkSettings(user, own, &error), qPrintable(error));
        QVERIFY(!QFile::exists(user));
        QCOMPARE(readAll(own),
            QByteArray("[Settings]\ngtk-icon-theme-name=Chicago95\n"
                       "gtk-cursor-theme-name=Daytona Cursors\ngtk-cursor-theme-size=64\n"
                       "gtk-sound-theme-name=freedesktop\ngtk-enable-event-sounds=0\n"));
        // Once only: nothing is left to move.
        QVERIFY(moveDaytonaGtkSettings(user, own, &error));
        QVERIFY(!QFile::exists(user));
    }

    void moveKeepsTheUsersSettings()
    {
        // Daytona 0.3 changed the user's file, keeping the original as a
        // backup: what the user had stays, as does what they set since.
        QTemporaryDir config;
        const QString user = config.filePath(QStringLiteral("user/settings.ini"));
        const QString own = config.filePath(QStringLiteral("own/settings.ini"));
        writeAll(user + QStringLiteral(".daytona-backup"),
            "[Settings]\ngtk-font-name=Sans 9\ngtk-sound-theme-name=ocean\n");
        writeAll(user,
            "[Settings]\ngtk-font-name=Sans 9\ngtk-sound-theme-name=ocean\n"
            "gtk-icon-theme-name=Papirus\ngtk-cursor-theme-name=Daytona Cursors\n"
            "gtk-cursor-theme-size=32\ngtk-enable-event-sounds=1\n\n[Other]\nx=1\n");
        writeAll(own, "[Settings]\ngtk-cursor-theme-size=96\n");
        QString error;
        QVERIFY2(moveDaytonaGtkSettings(user, own, &error), qPrintable(error));
        QCOMPARE(readAll(user),
            QByteArray("[Settings]\ngtk-font-name=Sans 9\ngtk-sound-theme-name=ocean\n"
                       "gtk-icon-theme-name=Papirus\n\n[Other]\nx=1\n"));
        // Daytona's own file keeps its newer cursor size.
        QCOMPARE(readAll(own),
            QByteArray("[Settings]\ngtk-cursor-theme-size=96\n"
                       "gtk-cursor-theme-name=Daytona Cursors\ngtk-enable-event-sounds=1\n"));
        QVERIFY(QFile::exists(user + QStringLiteral(".daytona-backup")));
    }

    void moveDropsAnUnneededBackup()
    {
        QTemporaryDir config;
        const QString user = config.filePath(QStringLiteral("user/settings.ini"));
        const QString own = config.filePath(QStringLiteral("own/settings.ini"));
        writeAll(user + QStringLiteral(".daytona-backup"), "[Settings]\ngtk-font-name=Sans 9\n");
        writeAll(user, "[Settings]\ngtk-font-name=Sans 9\ngtk-icon-theme-name=Chicago95\n");
        QVERIFY(moveDaytonaGtkSettings(user, own));
        QCOMPARE(readAll(user), QByteArray("[Settings]\ngtk-font-name=Sans 9\n"));
        QVERIFY(!QFile::exists(user + QStringLiteral(".daytona-backup")));
    }

    void moveLeavesOtherFilesAlone()
    {
        // No sign Daytona wrote it: the user's own sound theme stays.
        QTemporaryDir config;
        const QString user = config.filePath(QStringLiteral("user/settings.ini"));
        const QString own = config.filePath(QStringLiteral("own/settings.ini"));
        const QByteArray mine = "[Settings]\ngtk-icon-theme-name=Papirus\n"
                                "gtk-sound-theme-name=ocean\n";
        writeAll(user, mine);
        QVERIFY(moveDaytonaGtkSettings(user, own));
        QCOMPARE(readAll(user), mine);
        QVERIFY(!QFile::exists(own));
        // Nor is a missing file created.
        const QString none = config.filePath(QStringLiteral("none/settings.ini"));
        QVERIFY(moveDaytonaGtkSettings(none, own));
        QVERIFY(!QFile::exists(none));
        QVERIFY(!QFile::exists(own));
    }

    void cursorSettings()
    {
        QTemporaryDir config;
        const QString path = config.filePath(QStringLiteral("settings.ini"));
        writeAll(path, "[Settings]\ngtk-cursor-theme-name=Old\n");
        QVERIFY(setGtkCursorSettings(path, QStringLiteral("Daytona Cursors"), 64));
        QCOMPARE(readAll(path),
            QByteArray("[Settings]\ngtk-cursor-theme-name=Daytona Cursors\n"
                       "gtk-cursor-theme-size=64\n"));
        // Unchanged values leave the file alone (it is checked at each log on).
        const QDateTime written = QFileInfo(path).lastModified();
        QVERIFY(setGtkCursorSettings(path, QStringLiteral("Daytona Cursors"), 64));
        QCOMPARE(QFileInfo(path).lastModified(), written);
    }

    void settingsGroupAdded()
    {
        QTemporaryDir config;
        const QString path = config.filePath(QStringLiteral("settings.ini"));
        writeAll(path, "[Other]\nx=1\n");
        QVERIFY(setGtkSettings(path, QStringLiteral("I"), QStringLiteral("C")));
        QCOMPARE(readAll(path),
            QByteArray("[Other]\nx=1\n\n[Settings]\ngtk-icon-theme-name=I\n"
                       "gtk-cursor-theme-name=C\n"));
    }
};

QTEST_GUILESS_MAIN(TestGtkTheme)
#include "tst_gtktheme.moc"
