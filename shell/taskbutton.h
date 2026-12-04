// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QTimer>
#include <QToolButton>

namespace Daytona {

struct Toplevel;

// One window's taskbar button: its icon and title, shown pressed and bold
// while the window is active. The compositor decides the state; clicking
// never toggles the button by itself.
//
// As in NT, a drag (a file, text) held over the button for a moment asks
// for its window to be brought forward, so the drop can go into it. The
// button itself never takes the drop.
class TaskButton : public QToolButton
{
    Q_OBJECT

public:
    explicit TaskButton(quint32 id, QWidget *parent = nullptr);

    quint32 id() const { return m_id; }
    // iconName is the Icon of the window's application, if known (see
    // ApplicationIndex::iconForAppId).
    void update(const Toplevel &toplevel, const QString &iconName = {});

    // The icon for a window: iconName (an icon theme name or an absolute
    // path), else the icon theme's icon named as the app id (or its last
    // dotted part), else a generic application icon.
    static QIcon iconForAppId(const QString &appId, const QString &iconName = {});

    // How long a drag must stay over the button before its window is
    // brought forward.
    static constexpr int DragHoverDelay = 500;
    bool isDragHovering() const { return m_dragHovering; }

Q_SIGNALS:
    void windowMenuRequested(const QPoint &globalPos);
    // A drag stayed over the button for DragHoverDelay.
    void dragHoverActivated();
    // A drag came over the button, or left it (dropped, cancelled or moved
    // off).
    void dragHoverChanged(bool hovering);

protected:
    void contextMenuEvent(QContextMenuEvent *event) override;
    void nextCheckState() override;
    void resizeEvent(QResizeEvent *event) override;
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dragMoveEvent(QDragMoveEvent *event) override;
    void dragLeaveEvent(QDragLeaveEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private:
    void updateText();
    void setDragHovering(bool hovering);

    quint32 m_id;
    QString m_title;
    QString m_appId;
    QString m_iconName;
    QTimer m_dragHoverTimer;
    bool m_dragHovering = false;
};

} // namespace Daytona
