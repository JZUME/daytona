// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "desktopentry.h"
#include "xdgmenu.h"

#include <QDBusMessage>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QObject>
#include <QTimer>

namespace Daytona {

// The installed applications, and the Start menu's Programs tree built from
// them by the freedesktop menu file, kept up to date as .desktop, menu and
// .directory files change. Scanning happens off the UI thread.
class ApplicationIndex : public QObject
{
    Q_OBJECT

public:
    static constexpr const char *DesktopName = "Daytona";

    explicit ApplicationIndex(QObject *parent = nullptr);

    // $XDG_DATA_HOME/applications, then each $XDG_DATA_DIRS/applications.
    static QStringList defaultDirectories();

    // Reads every .desktop file under dirs. A desktop-file ID found in an
    // earlier directory hides the same ID in later ones (even when the
    // earlier one is Hidden). Returns the entries to show, sorted by name.
    // windowEntries, if given, receives every application entry that is not
    // Hidden, shown or not, for iconForAppId().
    static QList<DesktopEntry> scan(const QStringList &dirs, const QString &desktopName,
        const QString &localeName, QList<DesktopEntry> *windowEntries = nullptr);

    // The Icon of the application a window with this app id belongs to,
    // matched as labwc matches it for title bars: the desktop-file ID, then
    // StartupWMClass, exactly and then ignoring case, then the ID's last
    // dotted part ("org.xfce.mousepad.desktop" for "mousepad"). Empty when
    // nothing matches. App ids are untrusted; they are only compared.
    static QString iconForAppId(const QList<DesktopEntry> &entries, const QString &appId);
    QString iconForAppId(const QString &appId) const
    {
        return iconForAppId(m_windowEntries, appId);
    }

    // Scans dirs in the background and keeps watching them for changes.
    // The Programs tree comes from the menu file findApplicationsMenu()
    // picks for menuPaths and $XDG_MENU_PREFIX.
    void start(const QStringList &dirs = defaultDirectories(),
        const XdgMenuPaths &menuPaths = XdgMenuPaths::fromEnvironment());

    // Reads the directories again soon, for a change made in a directory
    // that is not watched yet (one that did not exist).
    void refresh() { m_debounce.start(); }

    // Every application to show, sorted by name.
    QList<DesktopEntry> entries() const { return m_entries; }
    // Start > Programs.
    const MenuNode &programs() const { return m_menu.root; }

Q_SIGNALS:
    void changed();

private:
    void rescan();
    void watch();

    struct Result
    {
        QList<DesktopEntry> entries;
        QList<DesktopEntry> windowEntries;
        XdgMenu menu;
    };

    QStringList m_dirs;
    XdgMenuPaths m_menuPaths;
    QList<DesktopEntry> m_entries;
    QList<DesktopEntry> m_windowEntries;
    XdgMenu m_menu;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
    QFutureWatcher<Result> m_scan;
    bool m_rescanPending = false;
};

// The current POSIX locale for messages (LC_ALL, LC_MESSAGES, LANG).
QString messagesLocale();

struct LaunchResult
{
    bool ok = false;
    QString error;
};

// Starts a program detached, as QProcess::startDetached does, but with its
// output thrown away: the shell's own output is its log (see
// session/daytona-log), and programs it starts are not part of that. The
// program gets an xdg-activation token for the user's last click or key
// press (see activation.h), so its window comes to the front.
bool startProgram(const QString &program, const QStringList &arguments = {},
    const QString &workingDirectory = {}, qint64 *pid = nullptr);

// The org.freedesktop.Application call that starts a DBusActivatable=true
// entry: Activate, or Open with files (paths or URIs) as URIs, with the
// activation token in its platform data. An invalid message (type
// InvalidMessage) when the entry is not D-Bus-activatable.
QDBusMessage applicationActivation(
    const DesktopEntry &entry, const QStringList &files, const QString &token);

// Starts an application detached, with structured arguments and no shell,
// and an activation token. Terminal applications run inside
// terminalCommand. A DBusActivatable=true entry whose name is on the
// session bus (or can be started there) is asked over D-Bus instead, and
// started from Exec only if that call fails; the result is then known
// later, and a failure is only logged.
LaunchResult launch(const DesktopEntry &entry, const QStringList &files = {},
    const QStringList &terminalCommand
    = { QStringLiteral("x-terminal-emulator"), QStringLiteral("-e") });

} // namespace Daytona
