// SPDX-License-Identifier: GPL-3.0-or-later

// Visual regression test for the Daytona style: each control the style
// draws, in every state, at 1x and 2x, compared pixel for pixel with the
// reference images in data/visual/. Nothing here draws text, so the images
// do not depend on the fonts installed; everything else the style paints
// (bevels, glyphs, check marks, arrows, focus rectangles, scroll bar
// patterns) is covered, not just the few pixels other tests probe.
//
// When a change to the style is intended, regenerate the references and
// look at them before committing:
//     DAYTONA_UPDATE_VISUAL=1 ctest --test-dir build -R tst_stylevisual
// On a mismatch the drawn image and a diff (changed pixels in red) are
// saved beside the test binary, and their paths printed.

#include "daytonastyle.h"

#include <QApplication>
#include <QDir>
#include <QImage>
#include <QPainter>
#include <QStyleOption>
#include <QTest>
#include <QWidget>
#include <functional>

using namespace Daytona;

namespace {

struct StateColumn
{
    const char *name;
    QStyle::State state;
};

const StateColumn Columns[] = {
    { "normal", QStyle::State_Enabled },
    { "hover", QStyle::State_Enabled | QStyle::State_MouseOver },
    { "pressed", QStyle::State_Enabled | QStyle::State_Sunken },
    { "on", QStyle::State_Enabled | QStyle::State_On },
    { "disabled", QStyle::State_None },
    { "focused", QStyle::State_Enabled | QStyle::State_HasFocus },
};

constexpr int Cell = 48;
constexpr int Gap = 4;

using Draw = std::function<void(QStyle *, QPainter *, const QWidget *, QRect, QStyle::State)>;

// One row: the control drawn in a Cell x Cell square for each state, on the
// window colour with a gap between.
QImage renderRow(const Draw &draw, qreal scale, const QWidget *widget)
{
    const int columns = int(std::size(Columns));
    const QSize size(Gap + columns * (Cell + Gap), Cell + 2 * Gap);
    QImage image(size * scale, QImage::Format_RGB32);
    image.setDevicePixelRatio(scale);
    image.fill(widget->palette().color(QPalette::Window));
    QPainter p(&image);
    for (int c = 0; c < columns; ++c) {
        // Each cell drawn as a widget at its own origin, as widgets are
        // painted (several of Qt's sub-control rectangles assume it).
        p.save();
        p.translate(Gap + c * (Cell + Gap), Gap);
        p.setClipRect(0, 0, Cell, Cell);
        draw(widget->style(), &p, widget, QRect(0, 0, Cell, Cell), Columns[c].state);
        p.restore();
    }
    return image;
}

template <typename Option> Option option(const QWidget *widget, QRect rect, QStyle::State state)
{
    Option o;
    o.initFrom(widget);
    o.rect = rect;
    o.state = state;
    return o;
}

QStyle::State raisedToolButton(QStyle::State s)
{
    return s | QStyle::State_Raised;
}

QStyleOptionSlider scrollBar(const QWidget *w, QRect r, QStyle::State s, Qt::Orientation o)
{
    auto opt = option<QStyleOptionSlider>(w, r, s);
    if (o == Qt::Horizontal)
        opt.state |= QStyle::State_Horizontal;
    opt.orientation = o;
    opt.minimum = 0;
    opt.maximum = 100;
    opt.pageStep = 30;
    opt.sliderPosition = opt.sliderValue = 40;
    opt.subControls = QStyle::SC_All;
    if (s & QStyle::State_Sunken)
        opt.activeSubControls = QStyle::SC_ScrollBarAddLine;
    else if (s & QStyle::State_MouseOver)
        opt.activeSubControls = QStyle::SC_ScrollBarSlider;
    return opt;
}

struct Row
{
    QByteArray name;
    Draw draw;
};

QList<Row> rows()
{
    using S = QStyle;
    QList<Row> list;
    list.append({ "pushbutton", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionButton>(w, r.adjusted(2, 12, -2, -12), s);
                     st->drawControl(S::CE_PushButton, &o, p, w);
                 } });
    list.append({ "defaultbutton", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionButton>(w, r.adjusted(2, 12, -2, -12), s);
                     o.features = QStyleOptionButton::DefaultButton;
                     st->drawControl(S::CE_PushButton, &o, p, w);
                 } });
    list.append({ "toolbutton", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionToolButton>(
                         w, QRect(r.center() - QPoint(11, 11), QSize(24, 24)), raisedToolButton(s));
                     o.subControls = S::SC_ToolButton;
                     o.activeSubControls = (s & S::State_Sunken) ? S::SC_ToolButton : S::SC_None;
                     o.toolButtonStyle = Qt::ToolButtonIconOnly;
                     st->drawComplexControl(S::CC_ToolButton, &o, p, w);
                 } });
    list.append({ "checkbox", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionButton>(
                         w, QRect(r.center() - QPoint(6, 6), QSize(13, 13)), s);
                     st->drawPrimitive(S::PE_IndicatorCheckBox, &o, p, w);
                 } });
    list.append(
        { "checkbox-partial", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
             auto o = option<QStyleOptionButton>(
                 w, QRect(r.center() - QPoint(6, 6), QSize(13, 13)), s | S::State_NoChange);
             o.state &= ~S::State_On;
             st->drawPrimitive(S::PE_IndicatorCheckBox, &o, p, w);
         } });
    list.append({ "radio", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionButton>(
                         w, QRect(r.center() - QPoint(6, 6), QSize(12, 12)), s);
                     st->drawPrimitive(S::PE_IndicatorRadioButton, &o, p, w);
                 } });
    list.append({ "lineedit", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionFrame>(w, r.adjusted(2, 13, -2, -13), s);
                     o.lineWidth = st->pixelMetric(S::PM_DefaultFrameWidth, &o, w);
                     st->drawPrimitive(S::PE_PanelLineEdit, &o, p, w);
                 } });
    list.append({ "groupbox", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionFrame>(w, r.adjusted(4, 4, -4, -4), s);
                     o.lineWidth = 1;
                     st->drawPrimitive(S::PE_FrameGroupBox, &o, p, w);
                 } });
    for (const auto shape : { QFrame::WinPanel, QFrame::Panel, QFrame::StyledPanel }) {
        for (const auto shadow : { QFrame::Raised, QFrame::Sunken }) {
            const char *shapeName = shape == QFrame::WinPanel ? "winpanel"
                : shape == QFrame::Panel                      ? "panel"
                                                              : "styledpanel";
            list.append({ QByteArray("frame-") + shapeName + '-'
                    + (shadow == QFrame::Raised ? "raised" : "sunken"),
                [shape, shadow](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                    auto o = option<QStyleOptionFrame>(w, r.adjusted(4, 4, -4, -4), s);
                    o.frameShape = shape;
                    o.state |= shadow == QFrame::Raised ? S::State_Raised : S::State_Sunken;
                    o.lineWidth = shape == QFrame::WinPanel ? 2 : 1;
                    st->drawControl(S::CE_ShapedFrame, &o, p, w);
                } });
        }
    }
    list.append(
        { "scrollbar-vertical", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
             const int extent = st->pixelMetric(S::PM_ScrollBarExtent, nullptr, w);
             auto o = scrollBar(w, QRect(r.center().x() - extent / 2, r.top(), extent, r.height()),
                 s, Qt::Vertical);
             st->drawComplexControl(S::CC_ScrollBar, &o, p, w);
         } });
    list.append(
        { "scrollbar-horizontal", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
             const int extent = st->pixelMetric(S::PM_ScrollBarExtent, nullptr, w);
             auto o = scrollBar(w, QRect(r.left(), r.center().y() - extent / 2, r.width(), extent),
                 s, Qt::Horizontal);
             st->drawComplexControl(S::CC_ScrollBar, &o, p, w);
         } });
    list.append({ "combobox", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionComboBox>(w, r.adjusted(2, 13, -2, -13), s);
                     o.editable = false;
                     o.subControls = S::SC_All;
                     o.activeSubControls = (s & S::State_Sunken) ? S::SC_ComboBoxArrow : S::SC_None;
                     st->drawComplexControl(S::CC_ComboBox, &o, p, w);
                 } });
    list.append(
        { "combobox-editable", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
             // The line edit is a child widget; this is what shows round it.
             auto o = option<QStyleOptionComboBox>(w, r.adjusted(2, 13, -2, -13), s);
             o.editable = true;
             o.subControls = S::SC_All;
             o.activeSubControls = (s & S::State_Sunken) ? S::SC_ComboBoxArrow : S::SC_None;
             st->drawComplexControl(S::CC_ComboBox, &o, p, w);
         } });
    list.append({ "spinbox", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionSpinBox>(w, r.adjusted(2, 13, -2, -13), s);
                     o.subControls = S::SC_All;
                     o.frame = true;
                     o.stepEnabled
                         = QAbstractSpinBox::StepUpEnabled | QAbstractSpinBox::StepDownEnabled;
                     o.activeSubControls = (s & S::State_Sunken) ? S::SC_SpinBoxUp : S::SC_None;
                     st->drawComplexControl(S::CC_SpinBox, &o, p, w);
                 } });
    list.append({ "slider", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionSlider>(
                         w, r.adjusted(2, 8, -2, -8), s | S::State_Horizontal);
                     o.orientation = Qt::Horizontal;
                     o.minimum = 0;
                     o.maximum = 10;
                     o.sliderPosition = o.sliderValue = 3;
                     o.tickPosition = QSlider::TicksBelow;
                     o.tickInterval = 2;
                     o.subControls
                         = S::SC_SliderGroove | S::SC_SliderHandle | S::SC_SliderTickmarks;
                     o.activeSubControls = (s & S::State_Sunken) ? S::SC_SliderHandle : S::SC_None;
                     st->drawComplexControl(S::CC_Slider, &o, p, w);
                 } });
    list.append({ "progressbar", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionProgressBar>(
                         w, r.adjusted(2, 14, -2, -14), s | S::State_Horizontal);
                     o.minimum = 0;
                     o.maximum = 100;
                     o.progress = 60;
                     o.textVisible = false;
                     st->drawControl(S::CE_ProgressBar, &o, p, w);
                 } });
    list.append({ "tab", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionTab>(w, r.adjusted(4, 12, -4, -12), s);
                     o.shape = QTabBar::RoundedNorth;
                     o.position = QStyleOptionTab::Middle;
                     if (s & S::State_On)
                         o.state |= S::State_Selected;
                     st->drawControl(S::CE_TabBarTabShape, &o, p, w);
                 } });
    list.append({ "header", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     // QHeaderView draws its sections raised.
                     // QHeaderView draws its sections raised (and horizontal) and never "on";
                     // that column shows the sort indicator instead.
                     auto o = option<QStyleOptionHeader>(w, r.adjusted(2, 14, -2, -14),
                         (s & ~S::State_On) | S::State_Raised | S::State_Horizontal);
                     o.orientation = Qt::Horizontal;
                     o.sortIndicator = (s & S::State_On) ? QStyleOptionHeader::SortDown
                                                         : QStyleOptionHeader::None;
                     st->drawControl(S::CE_Header, &o, p, w);
                 } });
    list.append({ "arrows", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     const S::PrimitiveElement arrows[]
                         = { S::PE_IndicatorArrowUp, S::PE_IndicatorArrowDown,
                               S::PE_IndicatorArrowLeft, S::PE_IndicatorArrowRight };
                     for (int i = 0; i < 4; ++i) {
                         auto o = option<QStyleOption>(
                             w, QRect(r.left() + (i % 2) * 24, r.top() + (i / 2) * 24, 24, 24), s);
                         st->drawPrimitive(arrows[i], &o, p, w);
                     }
                 } });
    list.append({ "menucheck", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionMenuItem>(
                         w, QRect(r.center() - QPoint(7, 7), QSize(15, 15)), s | S::State_On);
                     o.checkType = QStyleOptionMenuItem::NonExclusive;
                     o.checked = true;
                     st->drawPrimitive(S::PE_IndicatorMenuCheckMark, &o, p, w);
                 } });
    list.append({ "focusrect", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionFocusRect>(w, r.adjusted(8, 12, -8, -12), s);
                     st->drawPrimitive(S::PE_FrameFocusRect, &o, p, w);
                 } });
    list.append({ "sizegrip", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
                     auto o = option<QStyleOptionSizeGrip>(
                         w, QRect(r.bottomRight() - QPoint(15, 15), QSize(16, 16)), s);
                     o.corner = Qt::BottomRightCorner;
                     st->drawControl(S::CE_SizeGrip, &o, p, w);
                 } });
    list.append(
        { "titlebar-buttons", [](S *st, QPainter *p, const QWidget *w, QRect r, S::State s) {
             auto o = option<QStyleOptionTitleBar>(
                 w, QRect(r.left(), r.top() + 14, r.width(), 18), s | S::State_Active);
             o.titleBarState = Qt::WindowActive;
             o.titleBarFlags = Qt::Window | Qt::WindowTitleHint | Qt::WindowSystemMenuHint
                 | Qt::WindowMinMaxButtonsHint | Qt::WindowCloseButtonHint;
             o.subControls = S::SC_TitleBarCloseButton | S::SC_TitleBarMaxButton
                 | S::SC_TitleBarMinButton | S::SC_TitleBarLabel;
             o.activeSubControls = (s & S::State_Sunken) ? S::SC_TitleBarCloseButton : S::SC_None;
             st->drawComplexControl(S::CC_TitleBar, &o, p, w);
         } });
    return list;
}

} // namespace

class TestStyleVisual : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        QApplication::setStyle(new Style);
        QApplication::setPalette(QApplication::style()->standardPalette());
        m_widget.setPalette(QApplication::style()->standardPalette());
        m_widget.resize(Cell, Cell);
    }

    void controls_data()
    {
        QTest::addColumn<int>("index");
        QTest::addColumn<qreal>("scale");
        const QList<Row> all = rows();
        for (int i = 0; i < all.size(); ++i) {
            for (const qreal scale : { 1.0, 2.0 })
                QTest::addRow("%s@%dx", all[i].name.constData(), int(scale)) << i << scale;
        }
    }

    void controls()
    {
        QFETCH(int, index);
        QFETCH(qreal, scale);
        const Row row = rows().at(index);
        const QString name
            = QStringLiteral("%1@%2x.png").arg(QString::fromLatin1(row.name)).arg(int(scale));
        const QString reference = QStringLiteral(DAYTONA_VISUAL_DATA "/") + name;
        QImage actual = renderRow(row.draw, scale, &m_widget);
        actual.setDevicePixelRatio(1);

        if (qEnvironmentVariableIsSet("DAYTONA_UPDATE_VISUAL")) {
            QDir().mkpath(QStringLiteral(DAYTONA_VISUAL_DATA));
            QVERIFY(actual.save(reference));
            QSKIP("reference image written");
        }

        QImage expected(reference);
        QVERIFY2(!expected.isNull(),
            qPrintable(QStringLiteral("no reference image %1 (DAYTONA_UPDATE_VISUAL=1 writes it)")
                    .arg(reference)));
        expected = expected.convertToFormat(QImage::Format_RGB32);
        if (expected.size() != actual.size()) {
            QFAIL(qPrintable(QStringLiteral("%1: drawn %2x%3, reference %4x%5")
                    .arg(name)
                    .arg(actual.width())
                    .arg(actual.height())
                    .arg(expected.width())
                    .arg(expected.height())));
        }

        QImage diff = expected.convertToFormat(QImage::Format_RGB32);
        int changed = 0;
        QRect box;
        for (int y = 0; y < actual.height(); ++y) {
            for (int x = 0; x < actual.width(); ++x) {
                if (actual.pixel(x, y) != expected.pixel(x, y)) {
                    ++changed;
                    box |= QRect(x, y, 1, 1);
                    diff.setPixel(x, y, qRgb(255, 0, 0));
                }
            }
        }
        if (changed) {
            const QString dir
                = QCoreApplication::applicationDirPath() + QStringLiteral("/visual-failures/");
            QDir().mkpath(dir);
            actual.save(dir + QStringLiteral("actual-") + name);
            diff.save(dir + QStringLiteral("diff-") + name);
            // Which state's cell changed, to read the failure without the images.
            QStringList states;
            const int cell = int((Cell + Gap) * scale);
            for (int c = 0; c < int(std::size(Columns)); ++c) {
                const QRect column(int(Gap * scale) + c * cell, 0, cell, actual.height());
                if (column.intersects(box))
                    states << QString::fromLatin1(Columns[c].name);
            }
            QFAIL(qPrintable(
                QStringLiteral("%1: %2 pixels differ in (%3,%4) %5x%6, states %7; see %8")
                    .arg(name)
                    .arg(changed)
                    .arg(box.x())
                    .arg(box.y())
                    .arg(box.width())
                    .arg(box.height())
                    .arg(states.join(QStringLiteral(", ")), dir)));
        }
    }

private:
    QWidget m_widget;
};

QTEST_MAIN(TestStyleVisual)
#include "tst_stylevisual.moc"
