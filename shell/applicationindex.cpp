// SPDX-License-Identifier: GPL-3.0-or-later

#include "applicationindex.h"

#include "activation.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QProcess>
#include <QSet>
#include <QStandardPaths>
#include <QUrl>
#include <QtConcurrent/QtConcurrentRun>
#include <functional>

Q_LOGGING_CATEGORY(lcApps, "daytona.applications", QtInfoMsg)

namespace Daytona {

namespace {
    constexpr int RescanDelayMs = 500; // package installs touch many files at once
} // namespace

QString messagesLocale()
{
    for (const char *var : { "LC_ALL", "LC_MESSAGES", "LANG" }) {
        const QString value = QString::fromLocal8Bit(qgetenv(var));
        if (!value.isEmpty())
            return value;
    }
    return QStringLiteral("C");
}

ApplicationIndex::ApplicationIndex(QObject *parent)
    : QObject(parent)
{
    m_debounce.setSingleShot(true);
    m_debounce.setInterval(RescanDelayMs);
    connect(&m_debounce, &QTimer::timeout, this, &ApplicationIndex::rescan);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_debounce,
        qOverload<>(&QTimer::start));
    // Menu editors and .directory files are often rewritten in place.
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, &m_debounce, qOverload<>(&QTimer::start));
    connect(&m_scan, &QFutureWatcher<Result>::finished, this, [this] {
        Result result = m_scan.result();
        m_entries = result.entries;
        m_windowEntries = result.windowEntries;
        m_menu = result.menu;
        qCDebug(lcApps) << "indexed" << m_entries.size() << "applications";
        watch();
        Q_EMIT changed();
        if (m_rescanPending) {
            m_rescanPending = false;
            rescan();
        }
    });
}

QStringList ApplicationIndex::defaultDirectories()
{
    QStringList dirs;
    for (const QString &base :
        QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation))
        dirs << QDir(base).filePath(QStringLiteral("applications"));
    return dirs;
}

QList<DesktopEntry> ApplicationIndex::scan(const QStringList &dirs, const QString &desktopName,
    const QString &localeName, QList<DesktopEntry> *windowEntries)
{
    QSet<QString> seen;
    QList<DesktopEntry> entries;
    for (const QString &dirPath : dirs) {
        const QDir dir(dirPath);
        if (!dir.exists())
            continue;
        QDirIterator it(
            dirPath, { QStringLiteral("*.desktop") }, QDir::Files, QDirIterator::Subdirectories);
        QStringList files;
        while (it.hasNext())
            files << it.next();
        files.sort(); // deterministic order within a directory
        for (const QString &file : files) {
            // The desktop-file ID: the path below applications/, with '/'
            // replaced by '-'.
            QString id = dir.relativeFilePath(file);
            id.replace(QLatin1Char('/'), QLatin1Char('-'));
            if (seen.contains(id))
                continue;
            seen.insert(id);
            std::optional<DesktopEntry> entry = DesktopEntry::parse(file, id, localeName);
            if (!entry)
                continue;
            if (entry->shouldShow(desktopName))
                entries.append(*entry);
            if (windowEntries && entry->type == QLatin1String("Application") && !entry->hidden)
                windowEntries->append(*entry);
        }
    }
    std::sort(entries.begin(), entries.end(), [](const DesktopEntry &a, const DesktopEntry &b) {
        return QString::localeAwareCompare(a.name, b.name) < 0;
    });
    return entries;
}

QString ApplicationIndex::iconForAppId(const QList<DesktopEntry> &entries, const QString &appId)
{
    if (appId.isEmpty())
        return {};
    const QString suffix = QStringLiteral(".desktop");
    const auto baseName = [&suffix](const DesktopEntry &e) {
        return e.id.endsWith(suffix) ? e.id.chopped(suffix.size()) : e.id;
    };
    const std::function<bool(const DesktopEntry &)> tests[] = {
        [&](const DesktopEntry &e) { return baseName(e) == appId; },
        [&](const DesktopEntry &e) { return e.startupWMClass == appId; },
        [&](const DesktopEntry &e) { return baseName(e).compare(appId, Qt::CaseInsensitive) == 0; },
        [&](const DesktopEntry &e) {
            return e.startupWMClass.compare(appId, Qt::CaseInsensitive) == 0;
        },
        [&](const DesktopEntry &e) {
            return baseName(e).section(QLatin1Char('.'), -1).compare(appId, Qt::CaseInsensitive)
                == 0;
        },
    };
    for (const auto &matches : tests) {
        for (const DesktopEntry &e : entries) {
            if (!e.icon.isEmpty() && matches(e))
                return e.icon;
        }
    }
    return {};
}

void ApplicationIndex::start(const QStringList &dirs, const XdgMenuPaths &menuPaths)
{
    m_dirs = dirs;
    m_menuPaths = menuPaths;
    rescan();
}

void ApplicationIndex::rescan()
{
    if (m_scan.isRunning()) {
        m_rescanPending = true;
        return;
    }
    const QStringList dirs = m_dirs;
    const XdgMenuPaths menuPaths = m_menuPaths;
    const QString prefix = qEnvironmentVariable("XDG_MENU_PREFIX");
    const QString locale = messagesLocale();
    m_scan.setFuture(QtConcurrent::run([dirs, menuPaths, prefix, locale] {
        const QString desktop = QString::fromLatin1(DesktopName);
        const QString menuFile = findApplicationsMenu(menuPaths, prefix);
        qCDebug(lcApps) << "reading menu" << menuFile;
        Result result;
        result.entries = scan(dirs, desktop, locale, &result.windowEntries);
        result.menu = loadXdgMenu(menuFile, menuPaths, desktop, locale);
        return result;
    }));
}

void ApplicationIndex::watch()
{
    // Watch every existing applications directory and its subdirectories.
    // A directory created later is picked up once its parent changes.
    QStringList paths;
    for (const QString &dirPath : std::as_const(m_dirs)) {
        if (!QDir(dirPath).exists())
            continue;
        paths << dirPath;
        QDirIterator it(dirPath, QDir::Dirs | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
        while (it.hasNext())
            paths << it.next();
    }
    paths << m_menu.watchDirs << m_menu.watchFiles;
    const QStringList current = m_watcher.directories() + m_watcher.files();
    QStringList toAdd;
    for (const QString &path : std::as_const(paths)) {
        if (!current.contains(path) && !toAdd.contains(path) && QFileInfo::exists(path))
            toAdd << path;
    }
    if (!toAdd.isEmpty())
        m_watcher.addPaths(toAdd);
}

namespace {

    bool startWithToken(const QString &program, const QStringList &arguments,
        const QString &workingDirectory, const QString &token, qint64 *pid)
    {
        QProcess process;
        process.setProgram(program);
        process.setArguments(arguments);
        process.setWorkingDirectory(workingDirectory);
        process.setProcessEnvironment(
            launchEnvironment(QProcessEnvironment::systemEnvironment(), token));
        process.setStandardOutputFile(QProcess::nullDevice());
        process.setStandardErrorFile(QProcess::nullDevice());
        return process.startDetached(pid);
    }

    LaunchResult execEntry(const DesktopEntry &entry, const QStringList &files,
        const QStringList &terminalCommand, const QString &token)
    {
        std::optional<QStringList> command = entry.commandLine(files);
        if (!command)
            return { false, QStringLiteral("%1 has an invalid Exec line").arg(entry.id) };
        if (entry.terminal) {
            if (terminalCommand.isEmpty())
                return { false, QStringLiteral("no terminal is configured") };
            *command = terminalCommand + *command;
        }
        const QString program = command->takeFirst();
        QString workingDirectory = entry.workingDirectory;
        if (workingDirectory.isEmpty() || !QDir(workingDirectory).exists())
            workingDirectory = QDir::homePath();
        qint64 pid = 0;
        if (!startWithToken(program, *command, workingDirectory, token, &pid))
            return { false, QStringLiteral("could not start %1").arg(program) };
        qCDebug(lcApps) << "launched" << entry.id << "as pid" << pid;
        return { true, {} };
    }

    // Whether the session bus has the name, or can start it.
    bool dbusNameAvailable(const QString &name)
    {
        QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
        if (!bus)
            return false;
        if (bus->isServiceRegistered(name).value())
            return true;
        return bus->activatableServiceNames().value().contains(name);
    }

} // namespace

bool startProgram(const QString &program, const QStringList &arguments,
    const QString &workingDirectory, qint64 *pid)
{
    return startWithToken(program, arguments, workingDirectory, requestActivationToken(), pid);
}

QDBusMessage applicationActivation(
    const DesktopEntry &entry, const QStringList &files, const QString &token)
{
    const QString name = entry.dbusName();
    if (name.isEmpty())
        return {};
    QVariantMap platformData;
    if (!token.isEmpty()) {
        platformData.insert(QStringLiteral("activation-token"), token);
        platformData.insert(QStringLiteral("desktop-startup-id"), token);
    }
    const QString interface = QStringLiteral("org.freedesktop.Application");
    if (files.isEmpty()) {
        QDBusMessage message = QDBusMessage::createMethodCall(
            name, entry.dbusObjectPath(), interface, QStringLiteral("Activate"));
        message << platformData;
        return message;
    }
    QStringList uris;
    for (const QString &file : files) {
        // Already a URI (scheme:...), or a local path.
        const QUrl url(file);
        uris << (url.scheme().size() > 1 ? url.toString(QUrl::FullyEncoded)
                                         : QUrl::fromLocalFile(file).toString(QUrl::FullyEncoded));
    }
    QDBusMessage message = QDBusMessage::createMethodCall(
        name, entry.dbusObjectPath(), interface, QStringLiteral("Open"));
    message << uris << platformData;
    return message;
}

LaunchResult launch(
    const DesktopEntry &entry, const QStringList &files, const QStringList &terminalCommand)
{
    QString appId = entry.id;
    if (appId.endsWith(QLatin1String(".desktop")))
        appId.chop(8);
    const QString token = requestActivationToken(appId);

    // DBusActivatable=true: ask the application over D-Bus, as the Desktop
    // Entry specification says, so a running one opens a window (or the
    // files) itself. Exec is used when the name cannot be reached, and if
    // the call fails.
    const QDBusMessage activation
        = entry.terminal ? QDBusMessage() : applicationActivation(entry, files, token);
    if (activation.type() == QDBusMessage::MethodCallMessage
        && dbusNameAvailable(activation.service())) {
        auto *watcher = new QDBusPendingCallWatcher(
            QDBusConnection::sessionBus().asyncCall(activation), qApp);
        QObject::connect(watcher, &QDBusPendingCallWatcher::finished, watcher,
            [watcher, entry, files, terminalCommand, token] {
                watcher->deleteLater();
                const QDBusPendingReply<> reply = *watcher;
                if (!reply.isError()) {
                    qCDebug(lcApps) << "activated" << entry.id << "over D-Bus";
                    return;
                }
                qCWarning(lcApps) << "D-Bus activation of" << entry.id
                                  << "failed:" << reply.error().message() << "- using Exec";
                const LaunchResult result = execEntry(entry, files, terminalCommand, token);
                if (!result.ok)
                    qCWarning(lcApps) << "Cannot start" << entry.id << ":" << result.error;
            });
        return { true, {} };
    }
    return execEntry(entry, files, terminalCommand, token);
}

} // namespace Daytona
