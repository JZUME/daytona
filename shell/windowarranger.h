// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QList>
#include <QObject>
#include <functional>

namespace Daytona {

class ToplevelList;

// The window arrangement items of NT's taskbar menu: Cascade Windows, Tile
// Windows Horizontally and Vertically, Minimize All Windows, and Undo for
// the last of them.
//
// Minimize All is done here with foreign-toplevel requests. Cascade and Tile
// move other programs' windows, which only the compositor can do: Daytona's
// labwc (patch 0004) does them on real-time signals, and says so in
// LABWC_ARRANGE_SIGNAL. Without it they are unavailable.
class WindowArranger : public QObject
{
    Q_OBJECT

public:
    // What labwc is asked to do, in the order of its signals.
    enum class Command
    {
        Cascade = 0,
        TileHorizontally,
        TileVertically,
        Undo
    };
    // What the Undo item would undo, as NT offered one level.
    enum class Undo
    {
        None,
        MinimizeAll,
        Cascade,
        Tile
    };

    using MinimizeFunction = std::function<void(quint32 id, bool minimized)>;
    // Returns false if the command could not be sent.
    using CommandFunction = std::function<bool(Command)>;

    explicit WindowArranger(QObject *parent = nullptr);

    void setList(const ToplevelList *list) { m_list = list; }
    void setMinimize(MinimizeFunction minimize) { m_minimize = std::move(minimize); }
    void setCommand(CommandFunction command) { m_command = std::move(command); }
    // Signals labwc, when LABWC_PID and LABWC_ARRANGE_SIGNAL are set;
    // otherwise an empty function.
    static CommandFunction labwcCommand();

    // Cascade and Tile: labwc can arrange and a window is open.
    bool canArrange() const;
    // A window is open and not minimised.
    bool canMinimizeAll() const;
    Undo undo() const;

    void cascade();
    void tileHorizontally();
    void tileVertically();
    void minimizeAll();
    void undoLast();

private:
    void arrange(Command command, Undo undo);

    const ToplevelList *m_list = nullptr;
    MinimizeFunction m_minimize;
    CommandFunction m_command;
    Undo m_undo = Undo::None;
    QList<quint32> m_minimized; // by Minimize All, for its Undo
};

} // namespace Daytona
