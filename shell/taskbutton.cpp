// SPDX-License-Identifier: GPL-3.0-or-later

#include "taskbutton.h"

#include "toplevellist.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDragEnterEvent>
#include <QFileInfo>
#include <QStyle>

namespace Daytona {

namespace {
    constexpr int ButtonHeight = 22;
    constexpr int IconSize = 16;
    // Bevel, padding and the gap between icon and text, in total.
    constexpr int NonTextWidth = 2 + 3 + IconSize + 4 + 3 + 2;
} // namespace

TaskButton::TaskButton(quint32 id, QWidget *parent)
    : QToolButton(parent)
    , m_id(id)
{
    setCheckable(true);
    setAutoRaise(false);
    setFocusPolicy(Qt::NoFocus); // see StartButton

    setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    setIconSize(QSize(IconSize, IconSize));
    setFixedHeight(ButtonHeight);

    setAcceptDrops(true);
    m_dragHoverTimer.setSingleShot(true);
    m_dragHoverTimer.setInterval(DragHoverDelay);
    connect(&m_dragHoverTimer, &QTimer::timeout, this, &TaskButton::dragHoverActivated);
}

QIcon TaskButton::iconForAppId(const QString &appId, const QString &iconName)
{
    // Icon may be an absolute path (the Desktop Entry specification).
    if (QFileInfo(iconName).isAbsolute()) {
        const QIcon icon(iconName);
        if (!icon.availableSizes().isEmpty())
            return icon;
    } else if (!iconName.isEmpty() && QIcon::hasThemeIcon(iconName)) {
        return QIcon::fromTheme(iconName);
    }
    // App ids are untrusted; they are only ever used as icon theme names.
    if (!appId.isEmpty()) {
        if (QIcon::hasThemeIcon(appId))
            return QIcon::fromTheme(appId);
        const QString lastPart = appId.section(QLatin1Char('.'), -1).toLower();
        if (!lastPart.isEmpty() && QIcon::hasThemeIcon(lastPart))
            return QIcon::fromTheme(lastPart);
    }
    if (QIcon::hasThemeIcon(QStringLiteral("application-x-executable")))
        return QIcon::fromTheme(QStringLiteral("application-x-executable"));
    return QApplication::style()->standardIcon(QStyle::SP_TitleBarMenuButton);
}

void TaskButton::update(const Toplevel &toplevel, const QString &iconName)
{
    if (toplevel.appId != m_appId || iconName != m_iconName || icon().isNull()) {
        m_appId = toplevel.appId;
        m_iconName = iconName;
        setIcon(iconForAppId(m_appId, m_iconName));
    }
    // NT: the active window's button is latched down with bold text.
    const bool active = toplevel.activated && !toplevel.minimized;
    setChecked(active);
    QFont f = font();
    if (f.bold() != active) {
        f.setBold(active);
        setFont(f);
    }
    m_title = toplevel.title;
    setAccessibleName(m_title);
    updateText();
}

void TaskButton::contextMenuEvent(QContextMenuEvent *event)
{
    Q_EMIT windowMenuRequested(event->globalPos());
    event->accept();
}

void TaskButton::nextCheckState()
{
    // The checked state follows the compositor's "activated" state only.
}

void TaskButton::resizeEvent(QResizeEvent *event)
{
    QToolButton::resizeEvent(event);
    updateText();
}

void TaskButton::dragEnterEvent(QDragEnterEvent *event)
{
    // Accepted only so that the moves and the leave come here; every move
    // is refused, so the pointer shows that nothing can be dropped.
    setDragHovering(true);
    m_dragHoverTimer.start();
    event->accept();
}

void TaskButton::dragMoveEvent(QDragMoveEvent *event)
{
    event->ignore();
}

void TaskButton::dragLeaveEvent(QDragLeaveEvent *event)
{
    setDragHovering(false);
    m_dragHoverTimer.stop();
    event->accept();
}

void TaskButton::dropEvent(QDropEvent *event)
{
    // Released over the button: nothing happens. (NT showed a message box
    // saying a file cannot be dropped on a taskbar button.)
    setDragHovering(false);
    m_dragHoverTimer.stop();
    event->ignore();
}

void TaskButton::setDragHovering(bool hovering)
{
    if (hovering == m_dragHovering)
        return;
    m_dragHovering = hovering;
    Q_EMIT dragHoverChanged(hovering);
}

void TaskButton::updateText()
{
    const int available = std::max(0, width() - NonTextWidth);
    const QString shown = fontMetrics().elidedText(m_title, Qt::ElideRight, available);
    setText(shown);
    setToolTip(shown == m_title ? QString() : m_title);
}

} // namespace Daytona
