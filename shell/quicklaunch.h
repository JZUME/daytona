// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QIcon>
#include <QList>
#include <QWidget>

class QAction;
class QFileSystemWatcher;
class QMenu;
class QToolButton;

namespace Daytona {

class ApplicationIndex;
struct DesktopEntry;
class Settings;

// Windows 2000's Quick Launch toolbar: small program icons between the
// Start button and the window buttons, Show Desktop first. Its shortcuts
// are the files in a folder (defaultFolder()): .desktop files, copied there
// or made when something is dropped on the toolbar or added from the Start
// menu or the toolbar's own menu. Click opens one, as the Start menu does;
// the right-click menu opens or deletes it or shows its properties; dragging
// moves it. Icons that do not fit go in a » menu at the end.
class QuickLaunch : public QWidget
{
    Q_OBJECT

public:
    // Logical pixels: a 22 pixel button per icon, and the grip at the end.
    static constexpr int ButtonSize = 22;
    static constexpr int GripSize = 8;
    static constexpr int ChevronSize = 14;

    explicit QuickLaunch(QWidget *parent = nullptr);

    // $XDG_DATA_HOME/daytona/Quick Launch
    static QString defaultFolder();
    QString folder() const { return m_folder; }
    // Reads the folder now, and again whenever it changes.
    void setFolder(const QString &folder);
    // The order of the shortcuts is kept here.
    void setSettings(Settings *settings);
    // The installed programs Add Program... offers.
    void setApplicationIndex(ApplicationIndex *index) { m_index = index; }

    // Creates the folder, with the file manager and web browser (the
    // defaults in mimeapps.list, if they are installed), when it does not
    // exist yet. Returns false if it could not be made.
    static bool seedFolder(const QString &folder);
    // The desktop file of the default application for a MIME type, from
    // mimeapps.list (and the older defaults.list); empty if none is
    // installed.
    static QString defaultApplication(const QString &mimeType);

    void setVertical(bool vertical);
    bool isVertical() const { return m_vertical; }
    // The grip is drawn only when the taskbar is unlocked, as in XP.
    void setLocked(bool locked);

    // The shortcuts' file names, in toolbar order (Show Desktop is not one).
    QStringList fileNames() const;
    QString displayName(const QString &fileName) const;
    // Adds files (paths or URLs) before the shortcut at index: a .desktop
    // file is copied, anything else gets a link to it. Returns the new
    // shortcuts' file names.
    QStringList addFiles(const QList<QUrl> &urls, int index);
    // Moves a shortcut to index (counted before it is taken out).
    void moveItem(const QString &fileName, int index);
    // Sends a shortcut to the trash. Returns false if it could not.
    bool removeItem(const QString &fileName);
    // Opens a shortcut as the Start menu does.
    bool open(const QString &fileName);
    // Adds a program at the end. Returns the new shortcut's file name, or
    // nothing if it could not be added.
    QString addProgram(const DesktopEntry &entry);
    // Whether a copy of the program's .desktop file is already here.
    bool hasProgram(const DesktopEntry &entry) const;
    // Add Program...: picks an installed program to add.
    void chooseProgram();
    // Open Folder: the folder in the file manager, for adding anything else.
    void openFolder();
    // Add Program... and Open Folder, for the top of the taskbar's menu
    // when it is opened on the toolbar, as Windows XP did.
    QList<QAction *> toolbarActions() const { return m_toolbarActions; }

    // The buttons shown now: Show Desktop first, then the shortcuts that
    // fit. The others are in the overflow menu.
    QList<QToolButton *> visibleButtons() const;
    QToolButton *showDesktopButton() const { return m_showDesktop; }
    QToolButton *overflowButton() const { return m_overflow; }
    QMenu *overflowMenu() const { return m_overflowMenu; }
    // Where a drop at pos would insert, as a shortcut index.
    int dropIndex(const QPoint &pos) const;
    bool isDragHovering() const { return m_dropIndex >= 0; }

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

Q_SIGNALS:
    // Show Desktop was clicked: minimise every window, or bring them back.
    void showDesktopRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    struct Item
    {
        QString fileName;
        QString name;
        QIcon icon;
        QToolButton *button = nullptr;
    };

    void reload();
    void saveOrder();
    void layoutButtons();
    // The number of buttons (Show Desktop included) that fit in length.
    int fittingButtons(int length) const;
    // Returns whether an item was chosen.
    bool showItemMenu(const QString &fileName, const QPoint &globalPos);
    void showProperties(const QString &fileName);
    void startDrag(QToolButton *button);

    QString m_folder;
    Settings *m_settings = nullptr;
    ApplicationIndex *m_index = nullptr;
    QList<QAction *> m_toolbarActions;
    QFileSystemWatcher *m_watcher;
    bool m_vertical = false;
    bool m_locked = true;
    QList<Item> m_items;
    QToolButton *m_showDesktop;
    QToolButton *m_overflow;
    QMenu *m_overflowMenu;
    int m_visibleItems = 0;
    int m_dropIndex = -1;
    QPoint m_pressPos;
    QToolButton *m_pressed = nullptr;
};

} // namespace Daytona
