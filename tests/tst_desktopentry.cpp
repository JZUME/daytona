// SPDX-License-Identifier: GPL-3.0-or-later

#include "activation.h"
#include "applicationindex.h"
#include "desktopentry.h"

#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Daytona;

class TestDesktopEntry : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_tmp;

    QString write(const QString &relativePath, const QByteArray &contents)
    {
        const QString path = m_tmp.filePath(relativePath);
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly))
            qFatal("cannot write fixture");
        f.write(contents);
        return path;
    }

    DesktopEntry parse(const QByteArray &contents, const QString &locale = QStringLiteral("C"))
    {
        const QString path = write(QStringLiteral("single.desktop"), contents);
        std::optional<DesktopEntry> e
            = DesktopEntry::parse(path, QStringLiteral("single.desktop"), locale);
        if (!e)
            qFatal("fixture did not parse");
        return *e;
    }

    static DesktopEntry withExec(const QString &exec)
    {
        DesktopEntry e;
        e.exec = exec;
        e.name = QStringLiteral("My App");
        e.icon = QStringLiteral("my-icon");
        e.filePath = QStringLiteral("/usr/share/applications/my.desktop");
        return e;
    }

private Q_SLOTS:
    void basicKeys()
    {
        const DesktopEntry e
            = parse("# comment\n[Desktop Entry]\nType=Application\nName=Notepad\n"
                    "Icon=accessories-text-editor\nExec=notepad %F\nTerminal=false\n"
                    "Categories=Utility;TextEditor;\nPath=/tmp\n"
                    "[Desktop Action New]\nName=Ignored\nExec=ignored\n");
        QCOMPARE(e.type, QStringLiteral("Application"));
        QCOMPARE(e.name, QStringLiteral("Notepad"));
        QCOMPARE(e.icon, QStringLiteral("accessories-text-editor"));
        QCOMPARE(e.exec, QStringLiteral("notepad %F"));
        QCOMPARE(e.categories,
            (QStringList { QStringLiteral("Utility"), QStringLiteral("TextEditor") }));
        QCOMPARE(e.workingDirectory, QStringLiteral("/tmp"));
        QVERIFY(!e.terminal);
    }

    void noMainGroupIsRejected()
    {
        const QString path = write(QStringLiteral("bad.desktop"), "[Other]\nName=x\n");
        QVERIFY(!DesktopEntry::parse(path, QStringLiteral("bad.desktop"), QStringLiteral("C")));
        QVERIFY(!DesktopEntry::parse(m_tmp.filePath(QStringLiteral("missing.desktop")),
            QStringLiteral("missing.desktop"), QStringLiteral("C")));
    }

    void escapesAndLists()
    {
        const DesktopEntry e = parse("[Desktop Entry]\nName=Tab\\tand\\sspace\\\\\n"
                                     "Categories=A\\;B;C;;\n");
        QCOMPARE(e.name, QStringLiteral("Tab\tand space\\"));
        QCOMPARE(e.categories, (QStringList { QStringLiteral("A;B"), QStringLiteral("C") }));
    }

    void localisedName()
    {
        const QByteArray file = "[Desktop Entry]\nName=Calculator\nName[de]=Rechner\n"
                                "Name[de_CH]=Taschenrechner\nName[sr@latin]=Kalkulator\n";
        QCOMPARE(parse(file, QStringLiteral("de_DE.UTF-8")).name, QStringLiteral("Rechner"));
        QCOMPARE(parse(file, QStringLiteral("de_CH.UTF-8")).name, QStringLiteral("Taschenrechner"));
        QCOMPARE(parse(file, QStringLiteral("sr_RS@latin")).name, QStringLiteral("Kalkulator"));
        QCOMPARE(parse(file, QStringLiteral("fr_FR.UTF-8")).name, QStringLiteral("Calculator"));
        QCOMPARE(parse(file, QStringLiteral("C")).name, QStringLiteral("Calculator"));
    }

    void localisedComment()
    {
        const QByteArray file = "[Desktop Entry]\nName=Printers\nComment=Set up printers\n"
                                "Comment[de]=Drucker einrichten\n";
        QCOMPARE(parse(file, QStringLiteral("de_DE.UTF-8")).comment,
            QStringLiteral("Drucker einrichten"));
        QCOMPARE(parse(file, QStringLiteral("C")).comment, QStringLiteral("Set up printers"));
    }

    void localeKeyOrder()
    {
        QCOMPARE(localeKeys(QStringLiteral("sr_RS.UTF-8@latin")),
            (QStringList { QStringLiteral("sr_RS@latin"), QStringLiteral("sr_RS"),
                QStringLiteral("sr@latin"), QStringLiteral("sr") }));
        QCOMPARE(localeKeys(QStringLiteral("C.UTF-8")), QStringList());
    }

    void visibility()
    {
        DesktopEntry e = withExec(QStringLiteral("app"));
        e.type = QStringLiteral("Application");
        QVERIFY(e.shouldShow(QStringLiteral("Daytona")));

        DesktopEntry link = e;
        link.type = QStringLiteral("Link");
        QVERIFY(!link.shouldShow(QStringLiteral("Daytona")));

        DesktopEntry noDisplay = e;
        noDisplay.noDisplay = true;
        QVERIFY(!noDisplay.shouldShow(QStringLiteral("Daytona")));

        DesktopEntry hidden = e;
        hidden.hidden = true;
        QVERIFY(!hidden.shouldShow(QStringLiteral("Daytona")));

        DesktopEntry onlyGnome = e;
        onlyGnome.onlyShowIn = { QStringLiteral("GNOME") };
        QVERIFY(!onlyGnome.shouldShow(QStringLiteral("Daytona")));
        onlyGnome.onlyShowIn << QStringLiteral("Daytona");
        QVERIFY(onlyGnome.shouldShow(QStringLiteral("Daytona")));

        DesktopEntry notHere = e;
        notHere.notShowIn = { QStringLiteral("Daytona") };
        QVERIFY(!notHere.shouldShow(QStringLiteral("Daytona")));

        // PCManFM-Qt's Desktop preferences do nothing to Daytona's desktop.
        DesktopEntry desktopPref = e;
        desktopPref.id = QStringLiteral("pcmanfm-qt-desktop-pref.desktop");
        QVERIFY(!desktopPref.shouldShow(QStringLiteral("Daytona")));
        QVERIFY(desktopPref.shouldShow(QStringLiteral("LXQt")));
    }

    void tryExec()
    {
        DesktopEntry e = withExec(QStringLiteral("app"));
        e.type = QStringLiteral("Application");
        e.tryExec = QStringLiteral("/bin/sh");
        QVERIFY(e.shouldShow(QStringLiteral("Daytona")));
        e.tryExec = QStringLiteral("sh");
        QVERIFY(e.shouldShow(QStringLiteral("Daytona")));
        e.tryExec = QStringLiteral("/nonexistent/program");
        QVERIFY(!e.shouldShow(QStringLiteral("Daytona")));
        e.tryExec = QStringLiteral("no-such-program-daytona");
        QVERIFY(!e.shouldShow(QStringLiteral("Daytona")));
    }

    void execFieldCodes_data()
    {
        QTest::addColumn<QString>("exec");
        QTest::addColumn<QStringList>("files");
        QTest::addColumn<QStringList>("expected");
        const QStringList none;
        const QStringList two = { QStringLiteral("/tmp/a b.txt"), QStringLiteral("/tmp/c.txt") };
        QTest::newRow("plain") << "app --flag" << none << QStringList { "app", "--flag" };
        QTest::newRow("%f first file") << "app %f" << two << QStringList { "app", "/tmp/a b.txt" };
        QTest::newRow("%f no files") << "app %f" << none << QStringList { "app" };
        QTest::newRow("%F all files")
            << "app %F" << two << QStringList { "app", "/tmp/a b.txt", "/tmp/c.txt" };
        QTest::newRow("%U no files") << "app %U --x" << none << QStringList { "app", "--x" };
        QTest::newRow("%u first url") << "app %u" << two << QStringList { "app", "/tmp/a b.txt" };
        QTest::newRow("%i with icon")
            << "app %i" << none << QStringList { "app", "--icon", "my-icon" };
        QTest::newRow("%c name") << "app --title=%c" << none
                                 << QStringList { "app", "--title=My App" };
        QTest::newRow("%k file") << "app %k" << none
                                 << QStringList { "app", "/usr/share/applications/my.desktop" };
        QTest::newRow("%% literal") << "app 100%%" << none << QStringList { "app", "100%" };
        QTest::newRow("deprecated removed")
            << "app %d%D%n%N%v%m x" << none << QStringList { "app", "", "x" };
        QTest::newRow("quoted space")
            << "\"my app\" \"a b\"" << none << QStringList { "my app", "a b" };
        QTest::newRow("quoted escapes") << "app \"say \\\"hi\\\" \\$HOME \\\\ \\`x\\`\"" << none
                                        << QStringList { "app", "say \"hi\" $HOME \\ `x`" };
        QTest::newRow("shell syntax is literal")
            << "app ; rm -rf / && x | y" << none
            << QStringList { "app", ";", "rm", "-rf", "/", "&&", "x", "|", "y" };
        QTest::newRow("tabs separate") << "app\t-x" << none << QStringList { "app", "-x" };
    }

    void execFieldCodes()
    {
        QFETCH(QString, exec);
        QFETCH(QStringList, files);
        QFETCH(QStringList, expected);
        const std::optional<QStringList> cmd = withExec(exec).commandLine(files);
        QVERIFY(cmd);
        QCOMPARE(*cmd, expected);
    }

    void invalidExec_data()
    {
        QTest::addColumn<QString>("exec");
        QTest::newRow("empty") << "";
        QTest::newRow("unbalanced quote") << "app \"oops";
        QTest::newRow("unknown code") << "app %z";
        QTest::newRow("trailing percent") << "app %";
        QTest::newRow("%F inside an argument") << "app --files=%F";
        QTest::newRow("only a field code") << "%f";
    }

    void invalidExec()
    {
        QFETCH(QString, exec);
        QVERIFY(!withExec(exec).commandLine().has_value());
    }

    void scanPrecedenceAndOrder()
    {
        const QString home = m_tmp.filePath(QStringLiteral("home/applications"));
        const QString system = m_tmp.filePath(QStringLiteral("system/applications"));
        const QByteArray app = "[Desktop Entry]\nType=Application\nExec=x\nName=";
        write(QStringLiteral("system/applications/zeta.desktop"), app + "Zeta\n");
        write(QStringLiteral("system/applications/alpha.desktop"), app + "Alpha (system)\n");
        write(QStringLiteral("home/applications/alpha.desktop"), app + "Alpha (user)\n");
        // A user's Hidden=true entry hides the system one entirely.
        write(QStringLiteral("system/applications/gone.desktop"), app + "Gone\n");
        write(QStringLiteral("home/applications/gone.desktop"), app + "Gone\nHidden=true\n");
        // Subdirectories make IDs with '-'.
        write(QStringLiteral("system/applications/kde/konsole.desktop"), app + "Konsole\n");
        write(
            QStringLiteral("system/applications/hidden.desktop"), app + "Hidden\nNoDisplay=true\n");

        const QList<DesktopEntry> entries = ApplicationIndex::scan(
            { home, system }, QStringLiteral("Daytona"), QStringLiteral("C"));
        QStringList names;
        QStringList ids;
        for (const DesktopEntry &e : entries) {
            names << e.name;
            ids << e.id;
        }
        QCOMPARE(names,
            (QStringList { QStringLiteral("Alpha (user)"), QStringLiteral("Konsole"),
                QStringLiteral("Zeta") }));
        QVERIFY(ids.contains(QStringLiteral("kde-konsole.desktop")));
    }

    void iconForAppId()
    {
        const auto entry = [](const QString &id, const QString &icon, const QString &wmClass = {}) {
            DesktopEntry e;
            e.id = id;
            e.icon = icon;
            e.startupWMClass = wmClass;
            return e;
        };
        const QList<DesktopEntry> entries {
            entry(QStringLiteral("org.xfce.mousepad.desktop"), QStringLiteral("org.xfce.mousepad")),
            entry(QStringLiteral("google-chrome.desktop"), QStringLiteral("google-chrome"),
                QStringLiteral("Google-chrome")),
            entry(QStringLiteral("firefox.desktop"), QStringLiteral("firefox")),
            entry(QStringLiteral("Firefox.desktop"), QStringLiteral("other-firefox")),
            entry(QStringLiteral("kde-konsole.desktop"), QStringLiteral("utilities-terminal")),
            entry(QStringLiteral("noicon.desktop"), QString()),
            entry(QStringLiteral("app.desktop"), QStringLiteral("/opt/app/icon.png")),
        };
        const auto icon = [&entries](const char *appId) {
            return ApplicationIndex::iconForAppId(entries, QString::fromLatin1(appId));
        };
        // The desktop-file ID's last dotted part.
        QCOMPARE(icon("mousepad"), QStringLiteral("org.xfce.mousepad"));
        // The ID itself, exact before ignoring case.
        QCOMPARE(icon("org.xfce.mousepad"), QStringLiteral("org.xfce.mousepad"));
        QCOMPARE(icon("firefox"), QStringLiteral("firefox"));
        QCOMPARE(icon("Firefox"), QStringLiteral("other-firefox"));
        QCOMPARE(icon("FIREFOX"), QStringLiteral("firefox"));
        // StartupWMClass.
        QCOMPARE(icon("Google-chrome"), QStringLiteral("google-chrome"));
        QCOMPARE(icon("kde-konsole"), QStringLiteral("utilities-terminal"));
        QCOMPARE(icon("app"), QStringLiteral("/opt/app/icon.png"));
        // No icon, no match, no app id.
        QCOMPARE(icon("noicon"), QString());
        QCOMPARE(icon("unknown"), QString());
        QCOMPARE(icon(""), QString());
    }

    void scanKeepsWindowEntries()
    {
        QTemporaryDir dir;
        const QString apps = dir.filePath(QStringLiteral("applications"));
        QDir().mkpath(apps);
        const auto write = [&apps](const char *name, const QByteArray &extra) {
            QFile f(apps + QLatin1Char('/') + QLatin1String(name));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write("[Desktop Entry]\nType=Application\nName=X\nExec=x\nIcon=x\n" + extra);
        };
        write("shown.desktop", {});
        write("nodisplay.desktop", "NoDisplay=true\nStartupWMClass=Helper\n");
        write("hidden.desktop", "Hidden=true\n");
        QList<DesktopEntry> windowEntries;
        const QList<DesktopEntry> entries = ApplicationIndex::scan(
            { apps }, QStringLiteral("Daytona"), QStringLiteral("C"), &windowEntries);
        QCOMPARE(entries.size(), 1);
        QStringList ids;
        for (const DesktopEntry &e : windowEntries)
            ids << e.id;
        ids.sort();
        QCOMPARE(ids,
            (QStringList { QStringLiteral("nodisplay.desktop"), QStringLiteral("shown.desktop") }));
        QCOMPARE(windowEntries.first().startupWMClass, QStringLiteral("Helper"));
    }

    void indexWatchesForChanges()
    {
        QTemporaryDir dir;
        const QString apps = dir.filePath(QStringLiteral("applications"));
        QDir().mkpath(apps);
        ApplicationIndex index;
        QSignalSpy changed(&index, &ApplicationIndex::changed);
        index.start({ apps });
        QVERIFY(changed.wait(5000));
        QCOMPARE(index.entries().size(), 0);

        QFile f(apps + QStringLiteral("/new.desktop"));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("[Desktop Entry]\nType=Application\nName=New\nExec=new\n");
        f.close();
        QVERIFY(changed.wait(5000));
        QCOMPARE(index.entries().size(), 1);
        QCOMPARE(index.entries().first().name, QStringLiteral("New"));
    }

    void launchUsesNoShell()
    {
        // The file name contains shell syntax; it must arrive as one
        // argument and create exactly that file.
        const QString target = m_tmp.filePath(QStringLiteral("made; echo pwned"));
        DesktopEntry e = withExec(QStringLiteral("touch %f"));
        QVERIFY(launch(e, { target }).ok);
        QElapsedTimer t;
        t.start();
        while (!QFile::exists(target) && t.elapsed() < 5000)
            QTest::qWait(50);
        QVERIFY(QFile::exists(target));
    }

    void dbusActivatable()
    {
        QVERIFY(parse("[Desktop Entry]\nType=Application\nName=A\nExec=a\nDBusActivatable=true\n")
                .dbusActivatable);
        DesktopEntry e = withExec(QStringLiteral("gnome-text-editor"));
        e.id = QStringLiteral("org.gnome.Text-Editor.desktop");
        QVERIFY(e.dbusName().isEmpty()); // DBusActivatable not set
        e.dbusActivatable = true;
        QCOMPARE(e.dbusName(), QStringLiteral("org.gnome.Text-Editor"));
        QCOMPARE(e.dbusObjectPath(), QStringLiteral("/org/gnome/Text_Editor"));
        // IDs that are not D-Bus names are started from Exec.
        for (const char *id : { "gedit.desktop", "org.2bad.App.desktop", "org..App.desktop",
                 "org.ex ample.App.desktop", "org.example.App" }) {
            e.id = QString::fromLatin1(id);
            QVERIFY2(e.dbusName().isEmpty(), id);
            QVERIFY(e.dbusObjectPath().isEmpty());
        }
    }

    void dbusActivationMessage()
    {
        DesktopEntry e = withExec(QStringLiteral("app"));
        e.id = QStringLiteral("org.example.App.desktop");
        QCOMPARE(applicationActivation(e, {}, {}).type(), QDBusMessage::InvalidMessage);
        e.dbusActivatable = true;

        const QDBusMessage activate = applicationActivation(e, {}, QStringLiteral("tok"));
        QCOMPARE(activate.service(), QStringLiteral("org.example.App"));
        QCOMPARE(activate.path(), QStringLiteral("/org/example/App"));
        QCOMPARE(activate.interface(), QStringLiteral("org.freedesktop.Application"));
        QCOMPARE(activate.member(), QStringLiteral("Activate"));
        QCOMPARE(activate.arguments().size(), 1);
        const QVariantMap data = activate.arguments().at(0).toMap();
        QCOMPARE(data.value(QStringLiteral("activation-token")).toString(), QStringLiteral("tok"));
        QCOMPARE(
            data.value(QStringLiteral("desktop-startup-id")).toString(), QStringLiteral("tok"));

        const QDBusMessage open = applicationActivation(
            e, { QStringLiteral("/tmp/a b.txt"), QStringLiteral("https://example.org/x") }, {});
        QCOMPARE(open.member(), QStringLiteral("Open"));
        QCOMPARE(open.arguments().at(0).toStringList(),
            (QStringList { QStringLiteral("file:///tmp/a%20b.txt"),
                QStringLiteral("https://example.org/x") }));
        QVERIFY(open.arguments().at(1).toMap().isEmpty()); // no token, no platform data
    }

    void dbusActivatableFallsBackToExec()
    {
        // Nobody owns or can start this name: Exec runs, at once.
        const QString target = m_tmp.filePath(QStringLiteral("from-exec"));
        DesktopEntry e = withExec(QStringLiteral("touch %f"));
        e.id = QStringLiteral("io.soupbowl.Daytona.NoSuchTestApp.desktop");
        e.dbusActivatable = true;
        QVERIFY(launch(e, { target }).ok);
        QElapsedTimer t;
        t.start();
        while (!QFile::exists(target) && t.elapsed() < 5000)
            QTest::qWait(50);
        QVERIFY(QFile::exists(target));
    }

    void environmentToken()
    {
        QProcessEnvironment base;
        base.insert(QStringLiteral("PATH"), QStringLiteral("/bin"));
        base.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), QStringLiteral("stale"));
        base.insert(QStringLiteral("DESKTOP_STARTUP_ID"), QStringLiteral("stale"));
        const QProcessEnvironment none = launchEnvironment(base, {});
        QVERIFY(!none.contains(QStringLiteral("XDG_ACTIVATION_TOKEN")));
        QVERIFY(!none.contains(QStringLiteral("DESKTOP_STARTUP_ID")));
        QCOMPARE(none.value(QStringLiteral("PATH")), QStringLiteral("/bin"));
        const QProcessEnvironment with = launchEnvironment(base, QStringLiteral("t1"));
        QCOMPARE(with.value(QStringLiteral("XDG_ACTIVATION_TOKEN")), QStringLiteral("t1"));
        QCOMPARE(with.value(QStringLiteral("DESKTOP_STARTUP_ID")), QStringLiteral("t1"));
        // Without a Wayland application there is no token.
        QVERIFY(requestActivationToken(QStringLiteral("org.example.App")).isEmpty());
    }

    void launchFailures()
    {
        QVERIFY(!launch(withExec(QStringLiteral("app \"broken"))).ok);
        QVERIFY(!launch(withExec(QStringLiteral("/nonexistent/daytona-program"))).ok);
        DesktopEntry terminal = withExec(QStringLiteral("top"));
        terminal.terminal = true;
        QVERIFY(!launch(terminal, {}, {}).ok); // no terminal configured
    }
};

QTEST_GUILESS_MAIN(TestDesktopEntry)
#include "tst_desktopentry.moc"
