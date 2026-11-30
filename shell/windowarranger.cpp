// SPDX-License-Identifier: GPL-3.0-or-later

#include "windowarranger.h"

#include "toplevellist.h"

#include <csignal>
#include <sys/types.h>

namespace Daytona {

WindowArranger::WindowArranger(QObject *parent)
    : QObject(parent)
    , m_command(labwcCommand())
{
}

WindowArranger::CommandFunction WindowArranger::labwcCommand()
{
    bool pidOk = false;
    bool signalOk = false;
    const pid_t pid = qEnvironmentVariableIntValue("LABWC_PID", &pidOk);
    const int first = qEnvironmentVariableIntValue("LABWC_ARRANGE_SIGNAL", &signalOk);
    // Any other signal would end labwc, so only those it says it handles.
    if (!pidOk || pid <= 0 || !signalOk || first < SIGRTMIN || first + 3 > SIGRTMAX)
        return {};
    return [pid, first](
               Command command) { return ::kill(pid, first + static_cast<int>(command)) == 0; };
}

bool WindowArranger::canArrange() const
{
    if (!m_command || !m_list)
        return false;
    for (const Toplevel &toplevel : m_list->toplevels()) {
        if (!toplevel.minimized && !toplevel.fullscreen && !toplevel.parent)
            return true;
    }
    return false;
}

bool WindowArranger::canMinimizeAll() const
{
    if (!m_list)
        return false;
    for (const Toplevel &toplevel : m_list->toplevels()) {
        if (!toplevel.minimized)
            return true;
    }
    return false;
}

WindowArranger::Undo WindowArranger::undo() const
{
    if (m_undo != Undo::MinimizeAll)
        return m_undo;
    // Nothing to undo once every window it minimised is back or closed.
    for (quint32 id : m_minimized) {
        const Toplevel *toplevel = m_list ? m_list->find(id) : nullptr;
        if (toplevel && toplevel->minimized)
            return Undo::MinimizeAll;
    }
    return Undo::None;
}

void WindowArranger::arrange(Command command, Undo undo)
{
    if (!canArrange())
        return;
    if (m_command(command)) {
        m_undo = undo;
        m_minimized.clear();
    }
}

void WindowArranger::cascade()
{
    arrange(Command::Cascade, Undo::Cascade);
}

void WindowArranger::tileHorizontally()
{
    arrange(Command::TileHorizontally, Undo::Tile);
}

void WindowArranger::tileVertically()
{
    arrange(Command::TileVertically, Undo::Tile);
}

void WindowArranger::minimizeAll()
{
    if (!m_list || !m_minimize)
        return;
    m_minimized.clear();
    for (const Toplevel &toplevel : m_list->toplevels()) {
        if (!toplevel.minimized) {
            m_minimized.append(toplevel.id);
            m_minimize(toplevel.id, true);
        }
    }
    m_undo = m_minimized.isEmpty() ? Undo::None : Undo::MinimizeAll;
}

void WindowArranger::undoLast()
{
    switch (undo()) {
    case Undo::None:
        break;
    case Undo::MinimizeAll:
        for (quint32 id : std::as_const(m_minimized)) {
            const Toplevel *toplevel = m_list->find(id);
            if (toplevel && toplevel->minimized && m_minimize)
                m_minimize(id, false);
        }
        break;
    case Undo::Cascade:
    case Undo::Tile:
        if (m_command)
            m_command(Command::Undo);
        break;
    }
    m_undo = Undo::None;
    m_minimized.clear();
}

} // namespace Daytona
