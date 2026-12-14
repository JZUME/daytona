// SPDX-License-Identifier: GPL-3.0-or-later

#include "quicklaunch.h"

#include "applicationindex.h"
#include "desktopentry.h"
#include "programproperties.h"
#include "settings.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDrag>
#include <QDragEnterEvent>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QLabel>
#include <QListWidget>
#include <QLoggingCategory>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>
#include <algorithm>

Q_LOGGING_CATEGORY(lcQuickLaunch, "daytona.quicklaunch", QtInfoMsg)

namespace Daytona {

namespace {

    // A shortcut being moved within the toolbar: its file name.
    const QString MoveMimeType = QStringLiteral("application/x-daytona-quick-launch");

    QIcon iconNamed(const QString &name, const QString &fallback)
    {
        if (QDir::isAbsolutePath(name) && QFileInfo::exists(name))
            return QIcon(name);
        if (!name.isEmpty() && QIcon::hasThemeIcon(name))
            return QIcon::fromTheme(name);
        return QIcon::fromTheme(fallback);
    }

    // A Type=Link entry's URL. QSettings splits values at commas; join them
    // back.
    QString linkUrl(const QString &path)
    {
        QSettings file(path, QSettings::IniFormat);
        return file.value(QStringLiteral("Desktop Entry/URL"))
            .toStringList()
            .join(QLatin1Char(','));
    }

    // A free file name in folder, from base (without .desktop).
    QString freeFileName(const QDir &folder, QString base)
    {
        base.replace(QLatin1Char('/'), QLatin1Char('_'));
        if (base.isEmpty() || base.startsWith(QLatin1Char('.')))
            base.prepend(QLatin1Char('_'));
        QString name = base + QStringLiteral(".desktop");
        for (int n = 2; folder.exists(name); ++n)
            name = QStringLiteral("%1 (%2).desktop").arg(base).arg(n);
        return name;
    }

    // Writes a Type=Link entry pointing at url.
    bool writeLink(const QString &path, const QString &name, const QString &icon, const QUrl &url)
    {
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
            return false;
        QTextStream out(&file);
        out << "[Desktop Entry]\n"
            << "Type=Link\n"
            << "Name=" << QString(name).replace(QLatin1Char('\n'), QLatin1Char(' ')) << '\n'
            << "Icon=" << icon << '\n'
            << "URL=" << url.toString(QUrl::FullyEncoded) << '\n';
        return file.error() == QFile::NoError;
    }

    // The freedesktop MIME applications spec's lists, most important first:
    // in each directory, $desktop-mimeapps.list for each desktop in
    // XDG_CURRENT_DESKTOP (Daytona sets its own defaults in
    // daytona-mimeapps.list), then mimeapps.list; defaults.list last.
    QStringList mimeAppsLists()
    {
        QStringList names;
        for (const QString &desktop :
            qEnvironmentVariable("XDG_CURRENT_DESKTOP").split(QLatin1Char(':'), Qt::SkipEmptyParts))
            names << desktop.toLower() + QStringLiteral("-mimeapps.list");
        names << QStringLiteral("mimeapps.list");
        QStringList lists;
        const auto add = [&lists, &names](const QString &dir) {
            for (const QString &name : std::as_const(names))
                lists << dir + QLatin1Char('/') + name;
        };
        add(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation));
        for (const QString &dir :
            QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation).mid(1))
            add(dir);
        for (const QString &dir :
            QStandardPaths::standardLocations(QStandardPaths::GenericDataLocation)) {
            add(dir + QStringLiteral("/applications"));
            lists << dir + QStringLiteral("/applications/defaults.list");
        }
        return lists;
    }

} // namespace

QuickLaunch::QuickLaunch(QWidget *parent)
    : QWidget(parent)
    , m_watcher(new QFileSystemWatcher(this))
{
    setAcceptDrops(true);
    // Folder changes come in bursts (a copy, then a rename); read once.
    auto *reread = new QTimer(this);
    reread->setSingleShot(true);
    reread->setInterval(100);
    connect(reread, &QTimer::timeout, this, &QuickLaunch::reload);
    connect(m_watcher, &QFileSystemWatcher::directoryChanged, reread,
        static_cast<void (QTimer::*)()>(&QTimer::start));

    m_showDesktop = new QToolButton(this);
    m_showDesktop->setObjectName(QStringLiteral("showDesktop"));
    m_showDesktop->setAutoRaise(true);
    m_showDesktop->setFocusPolicy(Qt::NoFocus);
    m_showDesktop->setFixedSize(ButtonSize, ButtonSize);
    m_showDesktop->setIconSize(QSize(16, 16));
    m_showDesktop->setIcon(iconNamed(QStringLiteral("user-desktop"), QStringLiteral("desktop")));
    m_showDesktop->setToolTip(tr("Show Desktop"));
    connect(m_showDesktop, &QToolButton::clicked, this, &QuickLaunch::showDesktopRequested);

    // Windows 2000's », with the shortcuts that do not fit.
    m_overflowMenu = new QMenu(this);
    m_overflow = new QToolButton(this);
    m_overflow->setObjectName(QStringLiteral("overflow"));
    m_overflow->setAutoRaise(true);
    m_overflow->setFocusPolicy(Qt::NoFocus);
    m_overflow->setText(QStringLiteral("»"));
    m_overflow->setToolTip(tr("More shortcuts"));
    m_overflow->setPopupMode(QToolButton::InstantPopup);
    m_overflow->setMenu(m_overflowMenu);
    m_overflow->hide();
    // A right click there gives a shortcut's menu, as on its button.
    m_overflowMenu->installEventFilter(this);

    QAction *add = new QAction(tr("Add &Program..."), this);
    add->setObjectName(QStringLiteral("quickLaunchAddProgram"));
    connect(add, &QAction::triggered, this, &QuickLaunch::chooseProgram);
    QAction *openFolderAction = new QAction(tr("Open &Folder"), this);
    openFolderAction->setObjectName(QStringLiteral("quickLaunchOpenFolder"));
    connect(openFolderAction, &QAction::triggered, this, &QuickLaunch::openFolder);
    m_toolbarActions = { add, openFolderAction };

    setVertical(false);
}

QString QuickLaunch::defaultFolder()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation)
        + QStringLiteral("/daytona/Quick Launch");
}

void QuickLaunch::setFolder(const QString &folder)
{
    if (!m_watcher->directories().isEmpty())
        m_watcher->removePaths(m_watcher->directories());
    m_folder = folder;
    if (QFileInfo(folder).isDir())
        m_watcher->addPath(folder);
    reload();
}

void QuickLaunch::setSettings(Settings *settings)
{
    m_settings = settings;
    reload();
}

QString QuickLaunch::defaultApplication(const QString &mimeType)
{
    for (const QString &path : mimeAppsLists()) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        // Read by hand: QSettings takes the ; and , in values apart.
        bool defaults = false;
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.startsWith(QLatin1Char('['))) {
                defaults = line == QLatin1String("[Default Applications]");
                continue;
            }
            const qsizetype equals = line.indexOf(QLatin1Char('='));
            if (!defaults || equals < 0 || line.left(equals).trimmed() != mimeType)
                continue;
            const QStringList ids
                = line.mid(equals + 1).split(QLatin1Char(';'), Qt::SkipEmptyParts);
            for (const QString &id : ids) {
                const QString found
                    = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id.trimmed());
                if (!found.isEmpty())
                    return found;
            }
        }
    }
    return {};
}

bool QuickLaunch::seedFolder(const QString &folder)
{
    QDir dir(folder);
    if (dir.exists())
        return true;
    if (!dir.mkpath(QStringLiteral(".")))
        return false;
    // Windows 2000 came with Show Desktop and Internet Explorer (and
    // Outlook Express). Daytona's equivalents: the file manager and the web
    // browser, if there are defaults for them.
    for (const QString &type :
        { QStringLiteral("inode/directory"), QStringLiteral("x-scheme-handler/https") }) {
        const QString source = defaultApplication(type);
        if (source.isEmpty())
            continue;
        const QString target = dir.filePath(QFileInfo(source).fileName());
        if (!QFile::exists(target))
            QFile::copy(source, target);
    }
    return true;
}

void QuickLaunch::setVertical(bool vertical)
{
    m_vertical = vertical;
    if (vertical) {
        setMinimumHeight(0);
        setMaximumHeight(QWIDGETSIZE_MAX);
        m_overflow->setFixedSize(ButtonSize, ChevronSize);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
    } else {
        setFixedHeight(ButtonSize);
        m_overflow->setFixedSize(ChevronSize, ButtonSize);
        setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    }
    updateGeometry();
    layoutButtons();
}

void QuickLaunch::setLocked(bool locked)
{
    m_locked = locked;
    update();
}

QStringList QuickLaunch::fileNames() const
{
    QStringList names;
    for (const Item &item : m_items)
        names << item.fileName;
    return names;
}

QString QuickLaunch::displayName(const QString &fileName) const
{
    for (const Item &item : m_items) {
        if (item.fileName == fileName)
            return item.name;
    }
    return {};
}

void QuickLaunch::reload()
{
    // Later: reload() can be reached from a button's own event (Delete).
    for (Item &item : m_items) {
        item.button->hide();
        item.button->deleteLater();
    }
    m_items.clear();

    QDir dir(m_folder);
    if (!m_folder.isEmpty() && dir.exists()) {
        if (!m_watcher->directories().contains(m_folder))
            m_watcher->addPath(m_folder);
        QStringList files
            = dir.entryList(QDir::Files | QDir::Readable, QDir::Name | QDir::IgnoreCase);
        // The stored order first, then new files by name.
        QStringList ordered;
        if (m_settings) {
            for (const QString &name : m_settings->quickLaunchOrder()) {
                if (files.contains(name) && !ordered.contains(name))
                    ordered << name;
            }
        }
        for (const QString &name : std::as_const(files)) {
            if (!ordered.contains(name))
                ordered << name;
        }
        const QString locale = messagesLocale();
        for (const QString &fileName : std::as_const(ordered)) {
            const QString path = dir.filePath(fileName);
            Item item;
            item.fileName = fileName;
            if (fileName.endsWith(QLatin1String(".desktop"))) {
                const std::optional<DesktopEntry> entry
                    = DesktopEntry::parse(path, fileName, locale);
                if (!entry || entry->hidden)
                    continue;
                item.name
                    = entry->name.isEmpty() ? QFileInfo(fileName).completeBaseName() : entry->name;
                item.icon = iconNamed(entry->icon,
                    entry->type == QLatin1String("Link")
                        ? QStringLiteral("text-html")
                        : QStringLiteral("application-x-executable"));
            } else {
                static const QMimeDatabase mimeDatabase;
                item.name = fileName;
                item.icon = iconNamed(mimeDatabase.mimeTypeForFile(path).iconName(),
                    QStringLiteral("text-x-generic"));
            }
            auto *button = new QToolButton(this);
            button->setAutoRaise(true);
            button->setFocusPolicy(Qt::NoFocus);
            button->setFixedSize(ButtonSize, ButtonSize);
            button->setIconSize(QSize(16, 16));
            button->setIcon(item.icon);
            button->setToolTip(item.name);
            button->setProperty("quickLaunchFile", fileName);
            button->installEventFilter(this);
            connect(button, &QToolButton::clicked, this, [this, fileName] { open(fileName); });
            item.button = button;
            m_items.append(item);
        }
    }
    updateGeometry();
    layoutButtons();
}

void QuickLaunch::saveOrder()
{
    if (m_settings)
        m_settings->setQuickLaunchOrder(fileNames());
}

QSize QuickLaunch::sizeHint() const
{
    const int length = (1 + int(m_items.size())) * ButtonSize + GripSize;
    return m_vertical ? QSize(ButtonSize, length) : QSize(length, ButtonSize);
}

QSize QuickLaunch::minimumSizeHint() const
{
    // Show Desktop, and the » when there are shortcuts.
    const int length = ButtonSize + (m_items.isEmpty() ? 0 : ChevronSize) + GripSize;
    return m_vertical ? QSize(ButtonSize, length) : QSize(length, ButtonSize);
}

int QuickLaunch::fittingButtons(int length) const
{
    const int all = 1 + int(m_items.size());
    if (all * ButtonSize + GripSize <= length)
        return all;
    return qBound(1, (length - GripSize - ChevronSize) / ButtonSize, all);
}

void QuickLaunch::layoutButtons()
{
    const int length = m_vertical ? height() : width();
    const int fit = fittingButtons(length);
    m_visibleItems = fit - 1;
    const auto place = [this](QWidget *w, int offset) {
        if (m_vertical)
            w->move((width() - w->width()) / 2, offset);
        else
            w->move(offset, (height() - w->height()) / 2);
    };
    place(m_showDesktop, 0);
    m_overflowMenu->clear();
    for (int i = 0; i < m_items.size(); ++i) {
        const Item &item = m_items.at(i);
        const bool fits = i < m_visibleItems;
        item.button->setProperty("fits", fits);
        item.button->setVisible(fits);
        if (fits) {
            place(item.button, (i + 1) * ButtonSize);
        } else {
            QAction *action = m_overflowMenu->addAction(item.icon, item.name);
            const QString fileName = item.fileName;
            action->setData(fileName);
            connect(action, &QAction::triggered, this, [this, fileName] { open(fileName); });
        }
    }
    const bool overflow = m_visibleItems < m_items.size();
    m_overflow->setVisible(overflow);
    if (overflow)
        place(m_overflow, fit * ButtonSize);
    update();
}

QList<QToolButton *> QuickLaunch::visibleButtons() const
{
    QList<QToolButton *> buttons { m_showDesktop };
    for (int i = 0; i < m_visibleItems; ++i)
        buttons << m_items.at(i).button;
    return buttons;
}

void QuickLaunch::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    layoutButtons();
}

void QuickLaunch::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QPalette &pal = palette();
    // The toolbar's grip, at the end next to the window buttons: a raised
    // bar, shown only while the taskbar can be changed.
    if (!m_locked) {
        if (m_vertical) {
            const int y = height() - GripSize / 2 - 2;
            const QRect bar(2, y, width() - 4, 3);
            painter.fillRect(bar, pal.button());
            painter.fillRect(bar.left(), bar.top(), bar.width(), 1, pal.color(QPalette::Light));
            painter.fillRect(bar.left(), bar.bottom(), bar.width(), 1, pal.color(QPalette::Mid));
        } else {
            const int x = width() - GripSize / 2 - 2;
            const QRect bar(x, 2, 3, height() - 4);
            painter.fillRect(bar.left(), bar.top(), 1, bar.height(), pal.color(QPalette::Light));
            painter.fillRect(bar.right(), bar.top(), 1, bar.height(), pal.color(QPalette::Mid));
        }
    }
    // Where a drop would go: a line between two buttons.
    if (m_dropIndex >= 0) {
        const int slot = qMin(m_dropIndex, m_visibleItems) + 1;
        const int offset = slot * ButtonSize - 1;
        const QColor colour = pal.color(QPalette::ButtonText);
        if (m_vertical)
            painter.fillRect(0, offset - 1, width(), 2, colour);
        else
            painter.fillRect(offset - 1, 0, 2, height(), colour);
    }
}

int QuickLaunch::dropIndex(const QPoint &pos) const
{
    const int along = m_vertical ? pos.y() : pos.x();
    if (along >= (m_visibleItems + 1) * ButtonSize)
        return int(m_items.size());
    // The nearest boundary between buttons; never before Show Desktop.
    const int boundary = (along + ButtonSize / 2) / ButtonSize;
    return qBound(0, boundary - 1, m_visibleItems);
}

QStringList QuickLaunch::addFiles(const QList<QUrl> &urls, int index)
{
    QStringList added;
    QDir dir(m_folder);
    if (m_folder.isEmpty() || !dir.mkpath(QStringLiteral(".")))
        return added;
    static const QMimeDatabase mimeDatabase;
    for (const QUrl &url : urls) {
        if (!url.isValid())
            continue;
        QString fileName;
        if (url.isLocalFile()) {
            const QFileInfo info(url.toLocalFile());
            if (!info.exists())
                continue;
            if (info.isFile() && info.suffix() == QLatin1String("desktop")) {
                // A program from the Start menu, desktop or file manager.
                fileName = freeFileName(dir, info.completeBaseName());
                if (!QFile::copy(info.absoluteFilePath(), dir.filePath(fileName)))
                    continue;
                QFile::setPermissions(dir.filePath(fileName),
                    QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ReadGroup
                        | QFileDevice::ReadOther);
            } else {
                const QString icon = info.isDir() ? QStringLiteral("folder")
                                                  : mimeDatabase.mimeTypeForFile(info).iconName();
                fileName = freeFileName(dir, info.fileName());
                if (!writeLink(dir.filePath(fileName), info.fileName(), icon,
                        QUrl::fromLocalFile(info.absoluteFilePath())))
                    continue;
            }
        } else {
            const QString name = url.host().isEmpty() ? url.toString() : url.host();
            fileName = freeFileName(dir, name);
            if (!writeLink(dir.filePath(fileName), name, QStringLiteral("text-html"), url))
                continue;
        }
        added << fileName;
    }
    if (added.isEmpty())
        return added;
    QStringList order = fileNames();
    index = qBound(0, index, int(order.size()));
    for (int i = 0; i < added.size(); ++i)
        order.insert(index + i, added.at(i));
    if (m_settings)
        m_settings->setQuickLaunchOrder(order);
    reload();
    return added;
}

void QuickLaunch::moveItem(const QString &fileName, int index)
{
    QStringList order = fileNames();
    const qsizetype from = order.indexOf(fileName);
    if (from < 0)
        return;
    order.removeAt(from);
    if (index > from)
        --index;
    order.insert(qBound(0, index, int(order.size())), fileName);
    if (m_settings)
        m_settings->setQuickLaunchOrder(order);
    reload();
}

bool QuickLaunch::removeItem(const QString &fileName)
{
    QFile file(QDir(m_folder).filePath(fileName));
    // To the Recycle Bin, as Windows did; deleted outright where there is
    // no trash (another file system).
    const bool ok = file.moveToTrash() || file.remove();
    if (ok) {
        QStringList order = fileNames();
        order.removeAll(fileName);
        if (m_settings)
            m_settings->setQuickLaunchOrder(order);
        reload();
    }
    return ok;
}

bool QuickLaunch::open(const QString &fileName)
{
    const QString path = QDir(m_folder).filePath(fileName);
    bool ok = false;
    if (fileName.endsWith(QLatin1String(".desktop"))) {
        const std::optional<DesktopEntry> entry
            = DesktopEntry::parse(path, fileName, messagesLocale());
        if (entry && entry->type == QLatin1String("Application")) {
            ok = launch(*entry).ok;
        } else if (entry && entry->type == QLatin1String("Link")) {
            const QString url = linkUrl(path);
            ok = !url.isEmpty() && startProgram(QStringLiteral("xdg-open"), { url });
        } else {
            ok = startProgram(QStringLiteral("xdg-open"), { path });
        }
    } else {
        ok = startProgram(QStringLiteral("xdg-open"), { path });
    }
    if (!ok) {
        const QString name = displayName(fileName);
        qCWarning(lcQuickLaunch) << "Cannot open" << path;
        QMessageBox::critical(nullptr, name, tr("Cannot open '%1'.").arg(name));
    }
    return ok;
}

bool QuickLaunch::showItemMenu(const QString &fileName, const QPoint &globalPos)
{
    QMenu menu(this);
    QAction *openAction = menu.addAction(tr("&Open"));
    menu.setDefaultAction(openAction);
    menu.addSeparator();
    QAction *deleteAction = menu.addAction(tr("&Delete"));
    menu.addSeparator();
    QAction *propertiesAction = menu.addAction(tr("P&roperties"));
    QAction *chosen = menu.exec(globalPos);
    if (chosen == openAction) {
        open(fileName);
    } else if (chosen == deleteAction) {
        const QString name = displayName(fileName);
        const auto answer = QMessageBox::question(nullptr, tr("Confirm File Delete"),
            tr("Are you sure you want to send '%1' to the Recycle Bin?").arg(name),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer == QMessageBox::Yes && !removeItem(fileName))
            QMessageBox::critical(nullptr, name, tr("Cannot delete '%1'.").arg(name));
    } else if (chosen == propertiesAction) {
        showProperties(fileName);
    }
    return chosen != nullptr;
}

void QuickLaunch::showProperties(const QString &fileName)
{
    QIcon icon;
    for (const Item &item : std::as_const(m_items)) {
        if (item.fileName == fileName)
            icon = item.icon;
    }
    ProgramPropertiesDialog::open(
        ProgramPropertiesDialog::fromFile(QDir(m_folder).filePath(fileName), icon));
}

QString QuickLaunch::addProgram(const DesktopEntry &entry)
{
    const QStringList added
        = addFiles({ QUrl::fromLocalFile(entry.filePath) }, int(m_items.size()));
    return added.value(0);
}

bool QuickLaunch::hasProgram(const DesktopEntry &entry) const
{
    return !entry.filePath.isEmpty() && fileNames().contains(QFileInfo(entry.filePath).fileName());
}

void QuickLaunch::chooseProgram()
{
    QDialog dialog;
    dialog.setWindowTitle(tr("Add Program"));
    auto *label = new QLabel(tr("&Choose a program to add to the Quick Launch toolbar:"), &dialog);
    auto *list = new QListWidget(&dialog);
    list->setObjectName(QStringLiteral("programs"));
    list->setIconSize(QSize(16, 16));
    label->setBuddy(list);
    const QList<DesktopEntry> entries = m_index ? m_index->entries() : QList<DesktopEntry>();
    for (const DesktopEntry &entry : entries) {
        auto *item = new QListWidgetItem(
            iconNamed(entry.icon, QStringLiteral("application-x-executable")), entry.name, list);
        item->setData(Qt::UserRole, entry.filePath);
        // Already on the toolbar: shown, but not offered again.
        if (hasProgram(entry))
            item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
    }
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    QPushButton *ok = buttons->button(QDialogButtonBox::Ok);
    ok->setEnabled(false);
    connect(list, &QListWidget::currentItemChanged, ok, [ok](QListWidgetItem *current) {
        ok->setEnabled(current && (current->flags() & Qt::ItemIsEnabled));
    });
    connect(list, &QListWidget::itemActivated, &dialog, [&dialog](QListWidgetItem *item) {
        if (item->flags() & Qt::ItemIsEnabled)
            dialog.accept();
    });
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    auto *layout = new QVBoxLayout(&dialog);
    layout->addWidget(label);
    layout->addWidget(list);
    layout->addWidget(buttons);
    dialog.resize(320, 360);
    if (dialog.exec() != QDialog::Accepted || !list->currentItem())
        return;
    const QString path = list->currentItem()->data(Qt::UserRole).toString();
    for (const DesktopEntry &entry : entries) {
        if (entry.filePath == path) {
            if (addProgram(entry).isEmpty())
                QMessageBox::critical(nullptr, tr("Add Program"),
                    tr("Cannot add '%1' to the Quick Launch toolbar.").arg(entry.name));
            return;
        }
    }
}

void QuickLaunch::openFolder()
{
    if (m_folder.isEmpty() || !QDir().mkpath(m_folder)
        || !startProgram(QStringLiteral("xdg-open"), { m_folder })) {
        qCWarning(lcQuickLaunch) << "Cannot open" << m_folder;
        QMessageBox::critical(
            nullptr, tr("Quick Launch"), tr("Cannot open the Quick Launch folder."));
    }
}

void QuickLaunch::contextMenuEvent(QContextMenuEvent *event)
{
    // Empty toolbar space (and Show Desktop) gives the taskbar's menu.
    event->ignore();
}

bool QuickLaunch::eventFilter(QObject *watched, QEvent *event)
{
    // The » menu: a right click never opens a shortcut there (QMenu would
    // trigger on any button's release); it shows the shortcut's menu.
    if (watched == m_overflowMenu
        && (event->type() == QEvent::MouseButtonPress
            || event->type() == QEvent::MouseButtonRelease)) {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() != Qt::RightButton)
            return QWidget::eventFilter(watched, event);
        if (event->type() == QEvent::MouseButtonPress) {
            QAction *action = m_overflowMenu->actionAt(mouse->position().toPoint());
            const QString fileName = action ? action->data().toString() : QString();
            // Something chosen: the » menu closes too, as NT's menus did.
            if (!fileName.isEmpty() && showItemMenu(fileName, mouse->globalPosition().toPoint()))
                m_overflowMenu->hide();
        }
        return true;
    }
    auto *button = qobject_cast<QToolButton *>(watched);
    const QString fileName = button ? button->property("quickLaunchFile").toString() : QString();
    if (fileName.isEmpty())
        return QWidget::eventFilter(watched, event);
    switch (event->type()) {
    case QEvent::ContextMenu: {
        auto *menuEvent = static_cast<QContextMenuEvent *>(event);
        showItemMenu(fileName, menuEvent->globalPos());
        return true;
    }
    case QEvent::MouseButtonPress: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (mouse->button() == Qt::LeftButton) {
            m_pressed = button;
            m_pressPos = mouse->position().toPoint();
        }
        break;
    }
    case QEvent::MouseMove: {
        auto *mouse = static_cast<QMouseEvent *>(event);
        if (m_pressed == button && (mouse->buttons() & Qt::LeftButton)
            && (mouse->position().toPoint() - m_pressPos).manhattanLength()
                >= QApplication::startDragDistance()) {
            m_pressed = nullptr;
            startDrag(button);
            return true;
        }
        break;
    }
    case QEvent::MouseButtonRelease:
        m_pressed = nullptr;
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

void QuickLaunch::startDrag(QToolButton *button)
{
    const QString fileName = button->property("quickLaunchFile").toString();
    auto *data = new QMimeData;
    data->setData(MoveMimeType, fileName.toUtf8());
    auto *drag = new QDrag(this);
    drag->setMimeData(data);
    drag->setPixmap(button->icon().pixmap(16, 16));
    button->setDown(false);
    drag->exec(Qt::MoveAction);
    // The button may be gone: a drop reloads the toolbar.
}

void QuickLaunch::dragEnterEvent(QDragEnterEvent *event)
{
    const QMimeData *data = event->mimeData();
    if (data->hasFormat(MoveMimeType) && event->source() == this) {
        event->setDropAction(Qt::MoveAction);
        event->accept();
    } else if (data->hasUrls()) {
        // A shortcut is made; the dragged file stays where it is.
        event->setDropAction(Qt::CopyAction);
        event->accept();
    } else {
        event->ignore();
        return;
    }
    m_dropIndex = dropIndex(event->position().toPoint());
    update();
}

void QuickLaunch::dragMoveEvent(QDragMoveEvent *event)
{
    const QMimeData *data = event->mimeData();
    const bool move = data->hasFormat(MoveMimeType) && event->source() == this;
    event->setDropAction(move ? Qt::MoveAction : Qt::CopyAction);
    event->accept();
    const int index = dropIndex(event->position().toPoint());
    if (index != m_dropIndex) {
        m_dropIndex = index;
        update();
    }
}

void QuickLaunch::dragLeaveEvent(QDragLeaveEvent *event)
{
    m_dropIndex = -1;
    update();
    event->accept();
}

void QuickLaunch::dropEvent(QDropEvent *event)
{
    const int index = dropIndex(event->position().toPoint());
    m_dropIndex = -1;
    update();
    const QMimeData *data = event->mimeData();
    if (data->hasFormat(MoveMimeType) && event->source() == this) {
        event->setDropAction(Qt::MoveAction);
        event->accept();
        const QString fileName = QString::fromUtf8(data->data(MoveMimeType));
        // After the drag returns: the dragged button is still in use.
        QTimer::singleShot(0, this, [this, fileName, index] { moveItem(fileName, index); });
        return;
    }
    if (data->hasUrls()) {
        event->setDropAction(Qt::CopyAction);
        event->accept();
        addFiles(data->urls(), index);
        return;
    }
    event->ignore();
}

} // namespace Daytona
