// SPDX-License-Identifier: GPL-3.0-or-later

#include "desktopentry.h"
#include "programproperties.h"
#include "quicklaunch.h"
#include "settings.h"
#include "taskbar.h"
#include "taskbarproperties.h"

#include <QAction>
#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QMenu>
#include <QSettings>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QUrl>

using namespace Daytona;

class TestQuickLaunch : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_home;

    static void writeFile(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(contents);
    }

    static QByteArray application(const QByteArray &name)
    {
        return "[Desktop Entry]\nType=Application\nName=" + name + "\nExec=true\nIcon=folder\n";
    }

    // A folder with shortcuts named a.desktop, b.desktop...
    static void fill(const QString &folder, int count)
    {
        for (int i = 0; i < count; ++i) {
            const QByteArray name(1, char('a' + i));
            writeFile(folder + QLatin1Char('/') + QString::fromLatin1(name) + ".desktop",
                application(name.toUpper()));
        }
    }

private Q_SLOTS:
    void initTestCase()
    {
        // Every XDG directory inside the test's own, so nothing real is
        // read or written.
        qputenv("XDG_CONFIG_HOME", m_home.filePath(QStringLiteral("config")).toUtf8());
        qputenv("XDG_CONFIG_DIRS", m_home.filePath(QStringLiteral("etc")).toUtf8());
        qputenv("XDG_DATA_HOME", m_home.filePath(QStringLiteral("data")).toUtf8());
        qputenv("XDG_DATA_DIRS", m_home.filePath(QStringLiteral("share")).toUtf8());
    }

    void emptyFolder()
    {
        QTemporaryDir dir;
        QuickLaunch quick;
        quick.setFolder(dir.filePath(QStringLiteral("missing")));
        QVERIFY(quick.fileNames().isEmpty());
        QCOMPARE(quick.visibleButtons(), QList<QToolButton *> { quick.showDesktopButton() });
        QCOMPARE(quick.showDesktopButton()->toolTip(), QStringLiteral("Show Desktop"));
        QCOMPARE(quick.sizeHint(),
            QSize(QuickLaunch::ButtonSize + QuickLaunch::GripSize, QuickLaunch::ButtonSize));
        QSignalSpy requested(&quick, &QuickLaunch::showDesktopRequested);
        quick.showDesktopButton()->click();
        QCOMPARE(requested.count(), 1);
    }

    void defaultFolder()
    {
        QCOMPARE(QuickLaunch::defaultFolder(),
            m_home.filePath(QStringLiteral("data/daytona/Quick Launch")));
    }

    void seedsDefaults()
    {
        const QString apps = m_home.filePath(QStringLiteral("share/applications"));
        writeFile(apps + QStringLiteral("/files.desktop"), application("Files"));
        writeFile(apps + QStringLiteral("/browser.desktop"), application("Browser"));
        // The user's choice (XDG_CONFIG_HOME) wins over the system's;
        // missing programs are skipped.
        writeFile(m_home.filePath(QStringLiteral("config/mimeapps.list")),
            "[Added Associations]\ninode/directory=other.desktop;\n"
            "[Default Applications]\ninode/directory=missing.desktop;files.desktop;\n");
        writeFile(apps + QStringLiteral("/mimeapps.list"),
            "[Default Applications]\ninode/directory=browser.desktop\n"
            "x-scheme-handler/https=browser.desktop\n");
        QCOMPARE(QuickLaunch::defaultApplication(QStringLiteral("inode/directory")),
            apps + QStringLiteral("/files.desktop"));
        QCOMPARE(QuickLaunch::defaultApplication(QStringLiteral("x-scheme-handler/https")),
            apps + QStringLiteral("/browser.desktop"));
        QVERIFY(QuickLaunch::defaultApplication(QStringLiteral("text/plain")).isEmpty());

        // A desktop's own list comes before the plain one in its directory,
        // as Daytona's daytona-mimeapps.list sets the file manager (#93).
        writeFile(apps + QStringLiteral("/daytona-mimeapps.list"),
            "[Default Applications]\ntext/plain=files.desktop\n"
            "x-scheme-handler/https=files.desktop\n");
        writeFile(apps + QStringLiteral("/other-mimeapps.list"),
            "[Default Applications]\ntext/plain=browser.desktop\n");
        qputenv("XDG_CURRENT_DESKTOP", "Daytona");
        QCOMPARE(QuickLaunch::defaultApplication(QStringLiteral("text/plain")),
            apps + QStringLiteral("/files.desktop"));
        QCOMPARE(QuickLaunch::defaultApplication(QStringLiteral("x-scheme-handler/https")),
            apps + QStringLiteral("/files.desktop"));
        qputenv("XDG_CURRENT_DESKTOP", "Other:Daytona");
        QCOMPARE(QuickLaunch::defaultApplication(QStringLiteral("text/plain")),
            apps + QStringLiteral("/browser.desktop"));
        qunsetenv("XDG_CURRENT_DESKTOP");
        QFile::remove(apps + QStringLiteral("/daytona-mimeapps.list"));
        QFile::remove(apps + QStringLiteral("/other-mimeapps.list"));

        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("Quick Launch"));
        QVERIFY(QuickLaunch::seedFolder(folder));
        QCOMPARE(QDir(folder).entryList(QDir::Files),
            QStringList({ QStringLiteral("browser.desktop"), QStringLiteral("files.desktop") }));
        // Only once: what the user deleted stays deleted.
        QFile::remove(folder + QStringLiteral("/browser.desktop"));
        QVERIFY(QuickLaunch::seedFolder(folder));
        QCOMPARE(
            QDir(folder).entryList(QDir::Files), QStringList { QStringLiteral("files.desktop") });
    }

    void storedOrder()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("Quick Launch"));
        fill(folder, 3);
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        settings.setQuickLaunchOrder({ QStringLiteral("c.desktop"), QStringLiteral("gone.desktop"),
            QStringLiteral("a.desktop") });
        QuickLaunch quick;
        quick.setSettings(&settings);
        quick.setFolder(folder);
        // The stored order, then the rest by name; gone files are dropped.
        QCOMPARE(quick.fileNames(),
            QStringList({ QStringLiteral("c.desktop"), QStringLiteral("a.desktop"),
                QStringLiteral("b.desktop") }));
        QCOMPARE(quick.displayName(QStringLiteral("c.desktop")), QStringLiteral("C"));
    }

    void addAndRemove()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("Quick Launch"));
        fill(folder, 2);
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        QuickLaunch quick;
        quick.setSettings(&settings);
        quick.setFolder(folder);

        // A program is copied; a file and a folder get a link.
        const QString program = dir.filePath(QStringLiteral("editor.desktop"));
        writeFile(program, application("Editor"));
        const QString document = dir.filePath(QStringLiteral("notes.txt"));
        writeFile(document, "hello");
        const QStringList added
            = quick.addFiles({ QUrl::fromLocalFile(program), QUrl::fromLocalFile(document),
                                 QUrl::fromLocalFile(dir.path()) },
                1);
        QCOMPARE(added.size(), 3);
        QCOMPARE(added.first(), QStringLiteral("editor.desktop"));
        QVERIFY(QFile::exists(program)); // copied, not moved
        QCOMPARE(quick.fileNames(),
            QStringList({ QStringLiteral("a.desktop"), QStringLiteral("editor.desktop"),
                QStringLiteral("notes.txt.desktop"), added.at(2), QStringLiteral("b.desktop") }));
        QCOMPARE(settings.quickLaunchOrder(), quick.fileNames());
        QCOMPARE(
            quick.displayName(QStringLiteral("notes.txt.desktop")), QStringLiteral("notes.txt"));
        QSettings link(folder + QStringLiteral("/notes.txt.desktop"), QSettings::IniFormat);
        QCOMPARE(
            link.value(QStringLiteral("Desktop Entry/Type")).toString(), QStringLiteral("Link"));
        QCOMPARE(link.value(QStringLiteral("Desktop Entry/URL")).toString(),
            QUrl::fromLocalFile(document).toString());

        // The same program again gets a new name.
        QCOMPARE(quick.addFiles({ QUrl::fromLocalFile(program) }, 99),
            QStringList { QStringLiteral("editor (2).desktop") });
        QCOMPARE(quick.fileNames().last(), QStringLiteral("editor (2).desktop"));

        // Dragged to the front, then deleted.
        quick.moveItem(QStringLiteral("b.desktop"), 0);
        QCOMPARE(quick.fileNames().first(), QStringLiteral("b.desktop"));
        quick.moveItem(QStringLiteral("b.desktop"), 2); // before notes, counted with b
        QCOMPARE(quick.fileNames().at(1), QStringLiteral("b.desktop"));
        QVERIFY(quick.removeItem(QStringLiteral("b.desktop")));
        QVERIFY(!QFile::exists(folder + QStringLiteral("/b.desktop")));
        QVERIFY(!quick.fileNames().contains(QStringLiteral("b.desktop")));
        QVERIFY(!settings.quickLaunchOrder().contains(QStringLiteral("b.desktop")));
    }

    void overflow()
    {
        QTemporaryDir dir;
        fill(dir.path(), 5);
        QuickLaunch quick;
        quick.setFolder(dir.path());
        constexpr int B = QuickLaunch::ButtonSize;
        QCOMPARE(quick.sizeHint().width(), 6 * B + QuickLaunch::GripSize);
        quick.resize(quick.sizeHint());
        quick.show();
        QCOMPARE(quick.visibleButtons().size(), 6);
        QVERIFY(quick.overflowButton()->isHidden());

        // Room for Show Desktop and two shortcuts, and the ».
        quick.resize(3 * B + QuickLaunch::ChevronSize + QuickLaunch::GripSize, B);
        QCOMPARE(quick.visibleButtons().size(), 3);
        QVERIFY(!quick.overflowButton()->isHidden());
        QCOMPARE(quick.overflowMenu()->actions().size(), 3);
        QCOMPARE(quick.overflowMenu()->actions().first()->text(), QStringLiteral("C"));
        // Each knows its shortcut, for its right-click menu.
        QCOMPARE(quick.overflowMenu()->actions().first()->data().toString(),
            QStringLiteral("c.desktop"));

        // Drops land between buttons; past the last one, at the end.
        QCOMPARE(quick.dropIndex(QPoint(2, 10)), 0);
        QCOMPARE(quick.dropIndex(QPoint(B + 2, 10)), 0);
        QCOMPARE(quick.dropIndex(QPoint(2 * B - 2, 10)), 1);
        QCOMPARE(quick.dropIndex(QPoint(3 * B + 5, 10)), 5);

        // Stacked when the taskbar is vertical.
        quick.setVertical(true);
        quick.resize(60, 10 * B);
        QCOMPARE(quick.visibleButtons().size(), 6);
        QCOMPARE(quick.visibleButtons().at(1)->geometry(), QRect((60 - B) / 2, B, B, B));
    }

    void taskbarToggle()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        Taskbar taskbar;
        taskbar.setSettings(&settings);
        // Off by default, as NT 4.0 had none.
        QVERIFY(!taskbar.isQuickLaunchShown());
        QVERIFY(taskbar.quickLaunch()->isHidden());
        auto *action = taskbar.contextMenu()->findChild<QAction *>(QStringLiteral("quickLaunch"));
        QVERIFY(action);
        QCOMPARE(action->text(), QStringLiteral("&Quick Launch"));
        QVERIFY(action->isCheckable() && !action->isChecked());
        // Quick Launch's own items lead the menu, hidden until it is
        // opened on the toolbar.
        const QList<QAction *> actions = taskbar.contextMenu()->actions();
        QCOMPARE(actions.at(0)->objectName(), QStringLiteral("quickLaunchAddProgram"));
        QCOMPARE(actions.at(1)->objectName(), QStringLiteral("quickLaunchOpenFolder"));
        QVERIFY(actions.at(2)->isSeparator());
        for (int i = 0; i < 3; ++i)
            QVERIFY(!actions.at(i)->isVisible());
        QCOMPARE(actions.at(3)->text(), QStringLiteral("&Toolbars"));

        action->trigger();
        QVERIFY(taskbar.isQuickLaunchShown());
        QVERIFY(settings.showQuickLaunch());
        // The folder is made the first time.
        QCOMPARE(taskbar.quickLaunch()->folder(), QuickLaunch::defaultFolder());
        QVERIFY(QFileInfo(QuickLaunch::defaultFolder()).isDir());

        // Taskbar Properties' check box follows, and turns it off.
        TaskbarPropertiesDialog dialog(&settings);
        auto *box = dialog.findChild<QCheckBox *>(QStringLiteral("quickLaunch"));
        QVERIFY(box && box->isChecked());
        box->setChecked(false);
        dialog.apply();
        QVERIFY(!taskbar.isQuickLaunchShown());
        QVERIFY(!action->isChecked());

        // Show Desktop asks the taskbar to minimise every window.
        QSignalSpy requested(taskbar.quickLaunch(), &QuickLaunch::showDesktopRequested);
        taskbar.quickLaunch()->showDesktopButton()->click();
        QCOMPARE(requested.count(), 1);
    }

    void addProgram()
    {
        QTemporaryDir dir;
        const QString folder = dir.filePath(QStringLiteral("Quick Launch"));
        fill(folder, 1);
        QuickLaunch quick;
        quick.setFolder(folder);
        const QString path = dir.filePath(QStringLiteral("apps/editor.desktop"));
        writeFile(path, application("Editor"));
        const std::optional<DesktopEntry> entry
            = DesktopEntry::parse(path, QStringLiteral("editor.desktop"), QStringLiteral("C"));
        QVERIFY(entry);
        QVERIFY(!quick.hasProgram(*entry));
        // Added at the end, as a copy.
        QCOMPARE(quick.addProgram(*entry), QStringLiteral("editor.desktop"));
        QCOMPARE(quick.fileNames(),
            QStringList({ QStringLiteral("a.desktop"), QStringLiteral("editor.desktop") }));
        QVERIFY(QFile::exists(path));
        QVERIFY(quick.hasProgram(*entry));
    }

    void properties()
    {
        QTemporaryDir dir;
        const QString program = dir.filePath(QStringLiteral("editor.desktop"));
        writeFile(program,
            "[Desktop Entry]\nType=Application\nName=Editor\nComment=Edits text\n"
            "Exec=editor %F\n");
        auto info = ProgramPropertiesDialog::fromFile(program, QIcon());
        QCOMPARE(info.name, QStringLiteral("Editor"));
        QCOMPARE(info.type, QStringLiteral("Program"));
        QCOMPARE(info.comment, QStringLiteral("Edits text"));
        QCOMPARE(info.target, QStringLiteral("editor %F"));
        QCOMPARE(info.location, program);
        ProgramPropertiesDialog dialog(info);
        QCOMPARE(dialog.windowTitle(), QStringLiteral("Editor Properties"));
        QCOMPARE(dialog.targetText(), QStringLiteral("editor %F"));
        QCOMPARE(dialog.locationText(), program);

        // A link opens its URL, commas and all.
        const QString link = dir.filePath(QStringLiteral("site.desktop"));
        writeFile(link, "[Desktop Entry]\nType=Link\nName=Site\nURL=https://example.org/a,b\n");
        info = ProgramPropertiesDialog::fromFile(link, QIcon());
        QCOMPARE(info.type, QStringLiteral("Internet Shortcut"));
        QCOMPARE(info.target, QStringLiteral("https://example.org/a,b"));

        // Any other file: itself.
        const QString text = dir.filePath(QStringLiteral("notes.txt"));
        writeFile(text, "hello");
        info = ProgramPropertiesDialog::fromFile(text, QIcon());
        QCOMPARE(info.name, QStringLiteral("notes.txt"));
        QCOMPARE(info.target, text);
    }
};

QTEST_MAIN(TestQuickLaunch)
#include "tst_quicklaunch.moc"
