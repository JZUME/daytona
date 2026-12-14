// SPDX-License-Identifier: GPL-3.0-or-later

#include "taskbar.h"

#include "clock.h"
#include "notificationarea.h"
#include "quicklaunch.h"
#include "startbutton.h"
#include "taskbarplacement.h"
#include "tasklist.h"
#include "windowarranger.h"

#include <LayerShellQt/Window>
#include <QApplication>
#include <QBoxLayout>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QScreen>
#include <QTimer>
#include <QWindow>

namespace Daytona {

Taskbar::Taskbar(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("Taskbar"));
    setFixedHeight(RowHeight);
    setAttribute(Qt::WA_OpaquePaintEvent);
    // The taskbar is never the active window, but NT shows its tooltips
    // (such as the date on the clock) anyway.
    setAttribute(Qt::WA_AlwaysShowToolTips);

    m_layout = new QBoxLayout(QBoxLayout::LeftToRight, this);
    m_layout->setSpacing(4);
    m_startButton = new StartButton(this);
    m_layout->addWidget(m_startButton, 0, Qt::AlignLeft | Qt::AlignTop);
    m_quickLaunch = new QuickLaunch(this);
    m_quickLaunch->hide();
    connect(m_quickLaunch, &QuickLaunch::showDesktopRequested, this, &Taskbar::toggleShowDesktop);
    m_layout->addWidget(m_quickLaunch);
    m_taskList = new TaskList(this);
    // A drag over a window button shows an auto-hidden taskbar too.
    connect(m_taskList, &TaskList::dragHoverChanged, this, [this](bool hovering) {
        if (hovering)
            expand();
        else
            collapseLater();
    });
    m_layout->addWidget(m_taskList, 1);
    m_notificationArea = new NotificationArea(this);
    m_notificationArea->setFixedHeight(22);
    m_layout->addWidget(m_notificationArea);

    // NT's taskbar menu, with Windows XP's Lock the Taskbar. Task Manager...
    // is left out: Daytona has none. Undo items appear only when there is
    // something to undo, as in NT.
    m_menu = new QMenu(this);
    // Opened on the Quick Launch toolbar, the menu starts with the
    // toolbar's own items, as in Windows XP.
    m_menu->addActions(m_quickLaunch->toolbarActions());
    m_quickLaunchSeparator = m_menu->addSeparator();
    setQuickLaunchItemsVisible(false);
    // Windows 2000's Toolbars submenu, with its one toolbar Daytona has.
    QMenu *toolbars = m_menu->addMenu(tr("&Toolbars"));
    toolbars->setObjectName(QStringLiteral("toolbars"));
    // The compositor may slide the menu to keep it on screen (it always does
    // from a bottom taskbar) without Qt knowing, so Qt's own submenu position
    // can be far off. Have the compositor place the submenu against its item
    // instead, as the Start menu does: to the right, flipped left or slid
    // up as needed.
    connect(toolbars, &QMenu::aboutToShow, this, [this, toolbars] {
        constexpr int SlideY = 2; // xdg_positioner constraint_adjustment
        constexpr int FlipX = 4;
        toolbars->winId();
        QWindow *window = toolbars->windowHandle();
        window->setProperty(
            "_q_waylandPopupAnchorRect", m_menu->actionGeometry(toolbars->menuAction()));
        window->setProperty(
            "_q_waylandPopupAnchor", QVariant::fromValue(Qt::Edges(Qt::TopEdge | Qt::RightEdge)));
        window->setProperty("_q_waylandPopupGravity",
            QVariant::fromValue(Qt::Edges(Qt::BottomEdge | Qt::RightEdge)));
        window->setProperty("_q_waylandPopupConstraintAdjustment", SlideY | FlipX);
    });
    m_quickLaunchAction = toolbars->addAction(tr("&Quick Launch"));
    m_quickLaunchAction->setObjectName(QStringLiteral("quickLaunch"));
    m_quickLaunchAction->setCheckable(true);
    connect(m_quickLaunchAction, &QAction::toggled, this, [this](bool show) {
        setShowQuickLaunch(show);
        if (m_settings)
            m_settings->setShowQuickLaunch(show);
    });
    m_menu->addSeparator();
    m_cascadeAction = m_menu->addAction(tr("&Cascade Windows"));
    m_cascadeAction->setObjectName(QStringLiteral("cascade"));
    m_tileHorizontallyAction = m_menu->addAction(tr("Tile Windows &Horizontally"));
    m_tileHorizontallyAction->setObjectName(QStringLiteral("tileHorizontally"));
    m_tileVerticallyAction = m_menu->addAction(tr("Tile Windows &Vertically"));
    m_tileVerticallyAction->setObjectName(QStringLiteral("tileVertically"));
    m_menu->addSeparator();
    m_minimizeAllAction = m_menu->addAction(tr("&Minimize All Windows"));
    m_minimizeAllAction->setObjectName(QStringLiteral("minimizeAll"));
    m_undoArrangeAction = m_menu->addAction(tr("&Undo Cascade"));
    m_undoArrangeAction->setObjectName(QStringLiteral("undoArrange"));
    m_menu->addSeparator();
    connect(m_cascadeAction, &QAction::triggered, this, [this] {
        if (m_arranger)
            m_arranger->cascade();
    });
    connect(m_tileHorizontallyAction, &QAction::triggered, this, [this] {
        if (m_arranger)
            m_arranger->tileHorizontally();
    });
    connect(m_tileVerticallyAction, &QAction::triggered, this, [this] {
        if (m_arranger)
            m_arranger->tileVertically();
    });
    connect(m_minimizeAllAction, &QAction::triggered, this, &Taskbar::toggleShowDesktop);
    connect(m_undoArrangeAction, &QAction::triggered, this, [this] {
        if (m_arranger)
            m_arranger->undoLast();
    });
    connect(m_menu, &QMenu::aboutToShow, this, &Taskbar::updateMenu);
    updateMenu();
    m_lockAction = m_menu->addAction(tr("&Lock the Taskbar"));
    m_lockAction->setObjectName(QStringLiteral("lock"));
    m_lockAction->setCheckable(true);
    m_lockAction->setChecked(m_locked);
    connect(m_lockAction, &QAction::toggled, this, &Taskbar::setLocked);
    m_menu->addSeparator();
    QAction *properties = m_menu->addAction(tr("P&roperties"));
    properties->setObjectName(QStringLiteral("properties"));
    connect(properties, &QAction::triggered, this, &Taskbar::propertiesRequested);

    // Auto hide: NT waited a moment after the pointer left before hiding.
    m_hideTimer = new QTimer(this);
    m_hideTimer->setSingleShot(true);
    m_hideTimer->setInterval(500);
    connect(m_hideTimer, &QTimer::timeout, this, [this] {
        if (!m_autoHide || m_collapsed)
            return;
        const bool keep = QApplication::activePopupWidget() || (m_keepShown && m_keepShown())
            || underMouse() || m_dragging || m_resizing || m_dragOver
            || m_taskList->isDragHovering() || m_quickLaunch->isDragHovering();
        if (keep) {
            m_hideTimer->start(); // check again shortly
            return;
        }
        m_collapsed = true;
        applyThickness();
    });

    // For the resize cursor over the inner edge.
    setMouseTracking(true);
    // A drag (a file, text) reaching an auto-hidden taskbar shows it, as
    // the pointer does, so the window buttons can be reached. Nothing is
    // ever dropped on the taskbar itself.
    setAcceptDrops(true);
    setEdge(TaskbarEdge::Bottom);
}

void Taskbar::setSettings(Settings *settings)
{
    m_settings = settings;
    if (!settings)
        return;
    setLocked(settings->taskbarLocked());
    m_rows = settings->taskbarRows();
    m_verticalWidth = settings->taskbarWidth();
    m_onTop = settings->taskbarAlwaysOnTop();
    m_autoHide = settings->taskbarAutoHide();
    m_collapsed = m_autoHide;
    setShowClock(settings->showClock());
    setEdge(settings->taskbarEdge());
    m_startButton->setUseSystemLogo(settings->systemStartLogo());
    m_quickLaunch->setSettings(settings);
    setShowQuickLaunch(settings->showQuickLaunch());
    // Taskbar Properties (or daytona.ini edited by hand) take effect at once.
    connect(settings, &Settings::changed, this, [this](const QString &key) {
        if (!m_settings)
            return;
        if (key.isEmpty() || key == QLatin1String("Taskbar/AlwaysOnTop"))
            setAlwaysOnTop(m_settings->taskbarAlwaysOnTop());
        if (key.isEmpty() || key == QLatin1String("Taskbar/AutoHide"))
            setAutoHide(m_settings->taskbarAutoHide());
        if (key.isEmpty() || key == QLatin1String("Taskbar/ShowClock"))
            setShowClock(m_settings->showClock());
        if (key.isEmpty() || key == QLatin1String("Taskbar/QuickLaunch"))
            setShowQuickLaunch(m_settings->showQuickLaunch());
        if (key.isEmpty() || key == QLatin1String("Taskbar/Locked"))
            setLocked(m_settings->taskbarLocked());
        if (key.isEmpty() || key == QLatin1String("Appearance/SystemStartLogo"))
            m_startButton->setUseSystemLogo(m_settings->systemStartLogo());
        if ((key.isEmpty() || key == QLatin1String("Taskbar/Edge"))
            && m_settings->taskbarEdge() != m_edge && !m_dragging)
            setEdge(m_settings->taskbarEdge());
    });
}

void Taskbar::toggleShowDesktop()
{
    if (!m_arranger)
        return;
    if (m_arranger->undo() == WindowArranger::Undo::MinimizeAll)
        m_arranger->undoLast();
    else
        m_arranger->minimizeAll();
}

void Taskbar::setShowQuickLaunch(bool show)
{
    if (show && m_quickLaunch->folder().isEmpty()) {
        const QString folder = QuickLaunch::defaultFolder();
        QuickLaunch::seedFolder(folder);
        m_quickLaunch->setFolder(folder);
    }
    m_quickLaunchShown = show;
    if (m_quickLaunchAction->isChecked() != show) {
        const QSignalBlocker blocker(m_quickLaunchAction);
        m_quickLaunchAction->setChecked(show);
    }
    m_quickLaunch->setVisible(show && !isCollapsed());
}

void Taskbar::setArranger(WindowArranger *arranger)
{
    m_arranger = arranger;
    updateMenu();
}

void Taskbar::updateMenu()
{
    const bool arrange = m_arranger && m_arranger->canArrange();
    m_cascadeAction->setEnabled(arrange);
    m_tileHorizontallyAction->setEnabled(arrange);
    m_tileVerticallyAction->setEnabled(arrange);
    const WindowArranger::Undo undo = m_arranger ? m_arranger->undo() : WindowArranger::Undo::None;
    if (undo == WindowArranger::Undo::MinimizeAll) {
        m_minimizeAllAction->setText(tr("&Undo Minimize All"));
        m_minimizeAllAction->setEnabled(true);
    } else {
        m_minimizeAllAction->setText(tr("&Minimize All Windows"));
        m_minimizeAllAction->setEnabled(m_arranger && m_arranger->canMinimizeAll());
    }
    m_undoArrangeAction->setVisible(
        undo == WindowArranger::Undo::Cascade || undo == WindowArranger::Undo::Tile);
    m_undoArrangeAction->setText(
        undo == WindowArranger::Undo::Tile ? tr("&Undo Tile") : tr("&Undo Cascade"));
}

void Taskbar::setLocked(bool locked)
{
    m_locked = locked;
    m_dragging = m_dragging && !locked;
    m_resizing = m_resizing && !locked;
    if (locked)
        unsetCursor();
    m_quickLaunch->setLocked(locked);
    if (m_lockAction->isChecked() != locked)
        m_lockAction->setChecked(locked);
    if (m_settings)
        m_settings->setTaskbarLocked(locked);
}

int Taskbar::minimumVerticalWidth() const
{
    // NT's narrowest vertical taskbar: room for the Start button.
    const int content
        = qMax(m_startButton->sizeHint().width(), m_notificationArea->sizeHint().width());
    return content + 2 + 4; // the raised edge, padding
}

void Taskbar::setAlwaysOnTop(bool onTop)
{
    if (onTop == m_onTop)
        return;
    m_onTop = onTop;
    if (windowHandle())
        applyLayerShell();
}

void Taskbar::setAutoHide(bool autoHide)
{
    if (autoHide == m_autoHide)
        return;
    m_autoHide = autoHide;
    m_collapsed = autoHide; // shown again when the pointer reaches the strip
    applyThickness();
}

void Taskbar::setShowClock(bool show)
{
    m_notificationArea->clock()->setVisible(show);
}

void Taskbar::expand()
{
    m_hideTimer->stop();
    if (m_autoHide && m_collapsed) {
        m_collapsed = false;
        applyThickness();
    }
}

void Taskbar::collapseLater()
{
    if (m_autoHide && !m_collapsed)
        m_hideTimer->start();
}

void Taskbar::enterEvent(QEnterEvent *event)
{
    // The pointer reached the strip. (A pending hide needs no cancelling:
    // it does not hide while the pointer is over the taskbar.)
    if (isCollapsed())
        expand();
    QWidget::enterEvent(event);
}

void Taskbar::leaveEvent(QEvent *event)
{
    collapseLater();
    QWidget::leaveEvent(event);
}

void Taskbar::dragEnterEvent(QDragEnterEvent *event)
{
    // Accepted only so that the leave comes here.
    m_dragOver = true;
    expand();
    event->accept();
}

void Taskbar::dragMoveEvent(QDragMoveEvent *event)
{
    event->ignore();
}

void Taskbar::dragLeaveEvent(QDragLeaveEvent *event)
{
    m_dragOver = false;
    collapseLater();
    event->accept();
}

void Taskbar::dropEvent(QDropEvent *event)
{
    m_dragOver = false;
    collapseLater();
    event->ignore();
}

int Taskbar::thickness() const
{
    // Auto-hidden: a 2 pixel strip along the edge, as NT left.
    if (isCollapsed())
        return 2;
    if (isVertical(m_edge))
        return qMax(minimumVerticalWidth(), m_verticalWidth);
    return TaskbarThickness::forRows(m_rows);
}

void Taskbar::setRows(int rows)
{
    m_rows = qMax(1, rows);
    if (!isVertical(m_edge))
        applyThickness();
}

void Taskbar::setVerticalWidth(int width)
{
    m_verticalWidth = qMax(0, width);
    if (isVertical(m_edge))
        applyThickness();
}

void Taskbar::applyThickness()
{
    const bool vertical = isVertical(m_edge);
    for (QWidget *child : { static_cast<QWidget *>(m_startButton),
             static_cast<QWidget *>(m_taskList), static_cast<QWidget *>(m_notificationArea) })
        child->setVisible(!isCollapsed());
    m_quickLaunch->setVisible(m_quickLaunchShown && !isCollapsed());
    m_taskList->setRows(vertical ? 1 : m_rows);
    setMinimumSize(0, 0);
    setMaximumSize(QWIDGETSIZE_MAX, QWIDGETSIZE_MAX);
    if (vertical)
        setFixedWidth(thickness());
    else
        setFixedHeight(thickness());
    if (windowHandle())
        applyLayerShell();
    update();
}

bool Taskbar::isResizeHandle(const QPoint &pos) const
{
    // The inner edge: the raised edge and padding facing the screen.
    constexpr int Strip = 4;
    switch (m_edge) {
    case TaskbarEdge::Bottom:
        return pos.y() >= 0 && pos.y() < Strip;
    case TaskbarEdge::Top:
        return pos.y() >= height() - Strip && pos.y() < height();
    case TaskbarEdge::Left:
        return pos.x() >= width() - Strip && pos.x() < width();
    case TaskbarEdge::Right:
        return pos.x() >= 0 && pos.x() < Strip;
    }
    return false;
}

void Taskbar::updateCursor(const QPoint &pos)
{
    if (!m_locked && isResizeHandle(pos))
        setCursor(isVertical(m_edge) ? Qt::SizeHorCursor : Qt::SizeVerCursor);
    else
        unsetCursor();
}

void Taskbar::setEdge(TaskbarEdge edge)
{
    m_edge = edge;
    const bool vertical = isVertical(edge);
    m_layout->setDirection(vertical ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight);
    // The 2 pixel raised edge faces the screen; 2 pixels of padding elsewhere.
    switch (edge) {
    case TaskbarEdge::Bottom:
        m_layout->setContentsMargins(2, 4, 2, 2);
        break;
    case TaskbarEdge::Top:
        m_layout->setContentsMargins(2, 2, 2, 4);
        break;
    case TaskbarEdge::Left:
        m_layout->setContentsMargins(2, 2, 4, 2);
        break;
    case TaskbarEdge::Right:
        m_layout->setContentsMargins(4, 2, 2, 2);
        break;
    }
    m_taskList->setVertical(vertical);
    m_quickLaunch->setVertical(vertical);
    m_layout->setAlignment(m_quickLaunch, vertical ? Qt::Alignment() : Qt::AlignTop);
    // Several rows tall, the notification area stays in the first row.
    m_layout->setAlignment(m_notificationArea, vertical ? Qt::Alignment() : Qt::AlignTop);
    applyThickness();
    Q_EMIT edgeChanged(edge);
}

void Taskbar::attachToLayerShell()
{
    winId(); // creates the QWindow the layer surface is attached to
    auto *layer = LayerShellQt::Window::get(windowHandle());
    layer->setScope(QStringLiteral("daytona-taskbar"));
    // Keyboard focus only when the user interacts with the taskbar.
    layer->setKeyboardInteractivity(LayerShellQt::Window::KeyboardInteractivityOnDemand);
    applyLayerShell();
}

void Taskbar::moveToScreen(QScreen *screen)
{
    if (!screen || (windowHandle() && windowHandle()->screen() == screen && isVisible()))
        return;
    const bool shown = isVisible();
    if (windowHandle()) {
        hide();
        destroy(true, false);
    }
    create();
    windowHandle()->setScreen(screen);
    attachToLayerShell();
    if (shown)
        show();
}

void Taskbar::applyLayerShell()
{
    using A = LayerShellQt::Window;
    auto *layer = A::get(windowHandle());
    switch (m_edge) {
    case TaskbarEdge::Bottom:
        layer->setAnchors(A::Anchors(A::AnchorBottom | A::AnchorLeft | A::AnchorRight));
        break;
    case TaskbarEdge::Top:
        layer->setAnchors(A::Anchors(A::AnchorTop | A::AnchorLeft | A::AnchorRight));
        break;
    case TaskbarEdge::Left:
        layer->setAnchors(A::Anchors(A::AnchorLeft | A::AnchorTop | A::AnchorBottom));
        break;
    case TaskbarEdge::Right:
        layer->setAnchors(A::Anchors(A::AnchorRight | A::AnchorTop | A::AnchorBottom));
        break;
    }
    // Always on top: NT's taskbar above windows, or below them when off.
    layer->setLayer(m_onTop ? A::LayerTop : A::LayerBottom);
    // Auto hide reserves no space: maximised windows use the whole screen.
    layer->setExclusiveZone(m_autoHide ? 0 : thickness());
    // Layer properties take effect on the next commit; when the size stays
    // the same (bottom to top), only a repaint makes one.
    // See docs/taskbar-placement.md.
    update();
}

void Taskbar::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QPalette &pal = palette();
    painter.fillRect(rect(), pal.button());
    // NT's raised edge on the side facing the screen: light lines when that
    // is the top or left of the bar, shadow lines when it is the bottom or
    // right, as a raised bevel is lit from the top left.
    const QColor light = pal.color(QPalette::Light);
    const QColor midlight = pal.color(QPalette::Midlight);
    const QColor mid = pal.color(QPalette::Mid);
    const QColor shadow = pal.color(QPalette::Shadow);
    switch (m_edge) {
    case TaskbarEdge::Bottom:
        painter.fillRect(QRect(0, 0, width(), 1), midlight);
        painter.fillRect(QRect(0, 1, width(), 1), light);
        break;
    case TaskbarEdge::Top:
        painter.fillRect(QRect(0, height() - 2, width(), 1), mid);
        painter.fillRect(QRect(0, height() - 1, width(), 1), shadow);
        break;
    case TaskbarEdge::Left:
        painter.fillRect(QRect(width() - 2, 0, 1, height()), mid);
        painter.fillRect(QRect(width() - 1, 0, 1, height()), shadow);
        break;
    case TaskbarEdge::Right:
        painter.fillRect(QRect(0, 0, 1, height()), midlight);
        painter.fillRect(QRect(1, 0, 1, height()), light);
        break;
    }
}

void Taskbar::mousePressEvent(QMouseEvent *event)
{
    // A press on the inner edge resizes; elsewhere on empty taskbar space it
    // starts a move. Both only when unlocked.
    if (event->button() == Qt::LeftButton && !m_locked
        && isResizeHandle(event->position().toPoint())) {
        m_resizing = true;
        event->accept();
        return;
    }
    if (event->button() == Qt::LeftButton && !m_locked) {
        m_dragging = true;
        event->accept();
        return;
    }
    QWidget::mousePressEvent(event);
}

void Taskbar::mouseMoveEvent(QMouseEvent *event)
{
    if (!m_dragging && !m_resizing) {
        updateCursor(event->position().toPoint());
        return;
    }
    if (!screen())
        return;
    if (m_resizing) {
        const QSize screenSize = screen()->size();
        const QPoint onScreen
            = taskbarToScreen(m_edge, screenSize, thickness(), event->position().toPoint());
        const int wanted = draggedThickness(m_edge, screenSize, onScreen);
        if (isVertical(m_edge)) {
            const int width = clampTaskbarWidth(wanted, minimumVerticalWidth(), screenSize.width());
            if (width != thickness())
                setVerticalWidth(width);
        } else {
            const int rows = snapTaskbarRows(wanted, screenSize.height());
            if (rows != m_rows)
                setRows(rows);
        }
        return;
    }
    // The compositor keeps sending motion to the taskbar while the button is
    // held (implicit grab), with positions relative to the taskbar surface.
    const QSize screenSize = screen()->size();
    const QPoint onScreen
        = taskbarToScreen(m_edge, screenSize, thickness(), event->position().toPoint());
    const TaskbarEdge target = nearestEdge(onScreen, screenSize);
    if (target != m_edge)
        setEdge(target); // snaps live, as NT does
}

void Taskbar::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_resizing && event->button() == Qt::LeftButton) {
        m_resizing = false;
        if (m_settings) {
            m_settings->setTaskbarRows(m_rows);
            m_settings->setTaskbarWidth(m_verticalWidth);
        }
        return;
    }
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        if (m_settings)
            m_settings->setTaskbarEdge(m_edge);
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

void Taskbar::setQuickLaunchItemsVisible(bool visible)
{
    for (QAction *action : m_quickLaunch->toolbarActions())
        action->setVisible(visible);
    m_quickLaunchSeparator->setVisible(visible);
}

void Taskbar::contextMenuEvent(QContextMenuEvent *event)
{
    // The Quick Launch toolbar passes on right clicks on its empty space
    // and on Show Desktop.
    setQuickLaunchItemsVisible(
        m_quickLaunch->isVisible() && m_quickLaunch->geometry().contains(event->pos()));
    m_menu->popup(event->globalPos());
}

} // namespace Daytona
