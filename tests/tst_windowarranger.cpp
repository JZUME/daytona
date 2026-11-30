// SPDX-License-Identifier: GPL-3.0-or-later

#include "toplevellist.h"
#include "windowarranger.h"

#include <QTest>

using Daytona::ToplevelList;
using Daytona::WindowArranger;

namespace {

QByteArray minimizedState()
{
    const quint32 value = ToplevelList::Minimized;
    return QByteArray(reinterpret_cast<const char *>(&value), sizeof(value));
}

void open(ToplevelList &list, quint32 id)
{
    list.create(id);
    list.done(id);
}

// Applies minimise requests to the list at once, as labwc would report them.
struct Harness
{
    ToplevelList list;
    WindowArranger arranger;
    QList<WindowArranger::Command> commands;

    explicit Harness(bool labwcArranges = true)
    {
        arranger.setList(&list);
        arranger.setMinimize([this](quint32 id, bool minimized) {
            list.setState(id, minimized ? minimizedState() : QByteArray());
            list.done(id);
        });
        if (labwcArranges) {
            arranger.setCommand([this](WindowArranger::Command command) {
                commands.append(command);
                return true;
            });
        } else {
            arranger.setCommand({});
        }
    }
};

} // namespace

class TestWindowArranger : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void nothingToDoWithoutWindows()
    {
        Harness h;
        QVERIFY(!h.arranger.canArrange());
        QVERIFY(!h.arranger.canMinimizeAll());
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::None);
        h.arranger.cascade();
        QVERIFY(h.commands.isEmpty());
    }

    void arrangingNeedsLabwc()
    {
        Harness h(false);
        open(h.list, 1);
        QVERIFY(!h.arranger.canArrange());
        QVERIFY(h.arranger.canMinimizeAll());
    }

    void noLabwcSignalWithoutItsVariable()
    {
        qunsetenv("LABWC_ARRANGE_SIGNAL");
        qputenv("LABWC_PID", "1");
        QVERIFY(!WindowArranger::labwcCommand());
        qputenv("LABWC_ARRANGE_SIGNAL", "15"); // SIGTERM: never sent
        QVERIFY(!WindowArranger::labwcCommand());
    }

    void cascadeAndTileOfferUndo()
    {
        Harness h;
        open(h.list, 1);
        QVERIFY(h.arranger.canArrange());
        h.arranger.cascade();
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::Cascade);
        h.arranger.tileVertically();
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::Tile);
        h.arranger.undoLast();
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::None);
        const QList<WindowArranger::Command> expected = { WindowArranger::Command::Cascade,
            WindowArranger::Command::TileVertically, WindowArranger::Command::Undo };
        QCOMPARE(h.commands, expected);
    }

    void minimizedWindowsAreNotArranged()
    {
        Harness h;
        open(h.list, 1);
        h.arranger.minimizeAll();
        QVERIFY(!h.arranger.canArrange());
    }

    void undoMinimizeAllRestoresOnlyThoseItMinimized()
    {
        Harness h;
        open(h.list, 1);
        open(h.list, 2);
        open(h.list, 3);
        h.list.setState(3, minimizedState());
        h.list.done(3);

        h.arranger.minimizeAll();
        QVERIFY(h.list.find(1)->minimized);
        QVERIFY(h.list.find(2)->minimized);
        QVERIFY(!h.arranger.canMinimizeAll());
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::MinimizeAll);

        h.arranger.undoLast();
        QVERIFY(!h.list.find(1)->minimized);
        QVERIFY(!h.list.find(2)->minimized);
        QVERIFY(h.list.find(3)->minimized); // was minimised before
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::None);
    }

    void undoMinimizeAllGoesOnceTheWindowsAreBack()
    {
        Harness h;
        open(h.list, 1);
        h.arranger.minimizeAll();
        h.list.setState(1, QByteArray()); // restored from its taskbar button
        h.list.done(1);
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::None);
    }

    void minimizeAllReplacesUndoCascade()
    {
        Harness h;
        open(h.list, 1);
        h.arranger.cascade();
        h.arranger.minimizeAll();
        QCOMPARE(h.arranger.undo(), WindowArranger::Undo::MinimizeAll);
        h.arranger.undoLast();
        QCOMPARE(h.commands.size(), 1); // only the cascade went to labwc
    }
};

QTEST_GUILESS_MAIN(TestWindowArranger)
#include "tst_windowarranger.moc"
