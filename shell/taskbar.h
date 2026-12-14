// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "settings.h"

#include <QWidget>
#include <functional>

class QBoxLayout;
class QMenu;
class QScreen;
class QTimer;

namespace Daytona {

class NotificationArea;
class QuickLaunch;
class StartButton;
class TaskList;
class WindowArranger;

// The NT taskbar: a strip along an edge of the primary screen (the bottom by
// default) that reserves its space, so maximised windows clear it. Unlocked,
// it can be dragged to any edge.
class Taskbar : public QWidget
{
    Q_OBJECT

public:
    // One taskbar row, in logical pixels: a 2 pixel raised top edge, 2
    // pixels of padding, 22 pixel buttons and 2 pixels of padding.
    static constexpr int RowHeight = 28;

    explicit Taskbar(QWidget *parent = nullptr);

    // Makes the window a layer-shell surface. Call before show().
    void attachToLayerShell();
    // Puts the taskbar on another output (NT had one taskbar, on the primary
    // output): the surface is made afresh there.
    void moveToScreen(QScreen *screen);

    // Reads and saves edge and lock state. Call before show().
    void setSettings(Settings *settings);

    TaskbarEdge edge() const { return m_edge; }
    // Docks to edge: layout direction, size, anchors and exclusive zone.
    void setEdge(TaskbarEdge edge);
    // Height when horizontal, width when vertical.
    int thickness() const;

    // Rows of a horizontal taskbar, and the width of a vertical one (0 for
    // the narrowest).
    int rows() const { return m_rows; }
    void setRows(int rows);
    void setVerticalWidth(int width);
    int minimumVerticalWidth() const;
    // True within the inner edge's resize strip.
    bool isResizeHandle(const QPoint &pos) const;

    // Taskbar Properties: on the top layer or below windows; auto hide to a
    // thin strip; the clock shown or not.
    void setAlwaysOnTop(bool onTop);
    bool isAlwaysOnTop() const { return m_onTop; }
    void setAutoHide(bool autoHide);
    bool isAutoHide() const { return m_autoHide; }
    bool isCollapsed() const { return m_autoHide && m_collapsed; }
    void setShowClock(bool show);
    // Windows 2000's Quick Launch toolbar, off by default. Shown the first
    // time, its folder is made with a few shortcuts in it.
    void setShowQuickLaunch(bool show);
    bool isQuickLaunchShown() const { return m_quickLaunchShown; }
    // Minimise every window, or bring back the ones this minimised (the
    // Quick Launch toolbar's Show Desktop, and Minimize All Windows).
    void toggleShowDesktop();
    // While this returns true an auto-hidden taskbar stays shown, e.g. while
    // the Start menu is open. Popup menus always keep it shown.
    void setKeepShown(std::function<bool()> keepShown) { m_keepShown = std::move(keepShown); }
    // Auto hide: show now, or hide once nothing keeps the taskbar shown.
    void expand();
    void collapseLater();

    bool isLocked() const { return m_locked; }
    void setLocked(bool locked);

    // Cascade, Tile and Minimize All in the right-click menu act through
    // arranger; without one they are greyed out.
    void setArranger(WindowArranger *arranger);

    // The right-click menu on empty taskbar space.
    QMenu *contextMenu() const { return m_menu; }

    StartButton *startButton() const { return m_startButton; }
    NotificationArea *notificationArea() const { return m_notificationArea; }
    TaskList *taskList() const { return m_taskList; }
    QuickLaunch *quickLaunch() const { return m_quickLaunch; }

Q_SIGNALS:
    void edgeChanged(Daytona::TaskbarEdge edge);
    void propertiesRequested();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void contextMenuEvent(QContextMenuEvent *event) override;
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void applyLayerShell();
    void applyThickness();
    void updateCursor(const QPoint &pos);
    // Enables and names the arrangement items for the windows now open.
    void updateMenu();
    // Shows Quick Launch's items at the top of the menu, or hides them.
    void setQuickLaunchItemsVisible(bool visible);

    Settings *m_settings = nullptr;
    TaskbarEdge m_edge = TaskbarEdge::Bottom;
    bool m_locked = true;
    bool m_dragging = false;
    bool m_resizing = false;
    int m_rows = 1;
    int m_verticalWidth = 0;
    bool m_onTop = true;
    bool m_autoHide = false;
    bool m_collapsed = false;
    bool m_dragOver = false; // a drag is over the taskbar (not a button)
    QTimer *m_hideTimer;
    std::function<bool()> m_keepShown;
    QBoxLayout *m_layout;
    QMenu *m_menu;
    QAction *m_lockAction;
    QAction *m_quickLaunchAction;
    QAction *m_quickLaunchSeparator;
    QAction *m_cascadeAction;
    QAction *m_tileHorizontallyAction;
    QAction *m_tileVerticallyAction;
    QAction *m_minimizeAllAction;
    QAction *m_undoArrangeAction;
    WindowArranger *m_arranger = nullptr;
    StartButton *m_startButton;
    NotificationArea *m_notificationArea;
    TaskList *m_taskList;
    QuickLaunch *m_quickLaunch;
    bool m_quickLaunchShown = false;
};

} // namespace Daytona
