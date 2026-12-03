// SPDX-License-Identifier: GPL-3.0-or-later

#include "mouseproperties.h"

#include "xcursor.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFile>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace Daytona {

namespace {

    // NT's list of pointers, with the cursor names that show them.
    struct PointerRole
    {
        const char *text;
        const char *cursor;
    };
    const PointerRole Roles[] = {
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Normal Select"), "left_ptr" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Help Select"), "question_arrow" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Working In Background"),
            "left_ptr_watch" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Busy"), "watch" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Precision Select"), "crosshair" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Text Select"), "xterm" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Handwriting"), "pencil" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Unavailable"), "not-allowed" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Vertical Resize"),
            "sb_v_double_arrow" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Horizontal Resize"),
            "sb_h_double_arrow" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Diagonal Resize 1"), "nwse-resize" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Diagonal Resize 2"), "nesw-resize" },
        { QT_TRANSLATE_NOOP("Daytona::MousePropertiesDialog", "Move"), "fleur" },
    };

} // namespace

QPixmap pointerPreview(const QString &cursorName, PointerScheme scheme, qreal ratio)
{
    const QString file = findCursorFile(QString::fromLatin1(CursorThemeName), cursorName);
    QFile in(file);
    if (file.isEmpty() || !in.open(QIODevice::ReadOnly))
        return {};
    const int size = pointerSchemeSize(scheme);
    const QList<XcursorImage> images
        = imagesForSize(readXcursor(in.read(16 * 1024 * 1024)), qRound(size * ratio));
    if (images.isEmpty())
        return {};
    // The image is drawn at the scheme's size, however many pixels it has.
    QPixmap pixmap = QPixmap::fromImage(images.first().image);
    pixmap.setDevicePixelRatio(qreal(images.first().nominal) / size);
    return pixmap;
}

DoubleClickTestArea::DoubleClickTestArea(QWidget *parent)
    : QWidget(parent)
{
    setToolTip(tr("Double-click the folder to test your setting."));
}

void DoubleClickTestArea::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton)
        return;
    // Timed here, at the slider's setting, not by Qt's own double-click
    // interval, so the test follows the slider before Apply.
    if (m_lastPress.isValid() && m_lastPress.elapsed() <= m_interval) {
        m_open = !m_open;
        m_lastPress.invalidate();
        update();
        return;
    }
    m_lastPress.start();
}

void DoubleClickTestArea::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    const QIcon icon
        = QIcon::fromTheme(m_open ? QStringLiteral("folder-open") : QStringLiteral("folder"));
    const int size = qMin(32, qMin(width(), height()));
    icon.paint(&painter, QRect((width() - size) / 2, (height() - size) / 2, size, size));
}

MousePropertiesDialog::MousePropertiesDialog(Settings *settings, bool touchpad, QWidget *parent)
    : QDialog(parent)
    , m_settings(settings)
{
    setWindowTitle(tr("Mouse Properties"));
    m_tabs = new QTabWidget(this);
    // NT's order, then the touchpad.
    m_tabs->addTab(buttonsPage(), tr("Buttons"));
    m_tabs->addTab(pointersPage(), tr("Pointers"));
    m_tabs->addTab(motionPage(), tr("Motion"));
    if (touchpad)
        m_tabs->addTab(touchpadPage(), tr("Touchpad"));

    auto *ok = new QPushButton(tr("OK"), this);
    ok->setDefault(true);
    auto *cancel = new QPushButton(tr("Cancel"), this);
    m_apply = new QPushButton(tr("&Apply"), this);
    for (QPushButton *b : { ok, cancel, m_apply })
        b->setMinimumSize(75, 23);
    connect(ok, &QPushButton::clicked, this, &MousePropertiesDialog::accept);
    connect(cancel, &QPushButton::clicked, this, &MousePropertiesDialog::reject);
    connect(m_apply, &QPushButton::clicked, this, &MousePropertiesDialog::apply);
    auto *buttons = new QHBoxLayout;
    buttons->addStretch();
    buttons->addWidget(ok);
    buttons->addWidget(cancel);
    buttons->addWidget(m_apply);

    auto *main = new QVBoxLayout(this);
    main->setContentsMargins(6, 6, 6, 6);
    main->addWidget(m_tabs);
    main->addLayout(buttons);
    prepare();
}

QWidget *MousePropertiesDialog::buttonsPage()
{
    auto *page = new QWidget;
    auto *config = new QGroupBox(tr("Button configuration"), page);
    m_rightHanded = new QRadioButton(tr("&Right-handed"), config);
    m_leftHanded = new QRadioButton(tr("&Left-handed"), config);
    m_leftLabel = new QLabel(config);
    m_rightLabel = new QLabel(config);
    for (QLabel *label : { m_leftLabel, m_rightLabel })
        label->setAlignment(Qt::AlignLeft | Qt::AlignTop);
    connect(m_leftHanded, &QRadioButton::toggled, this, [this] {
        updateButtonLabels();
        changed();
    });
    auto *handed = new QHBoxLayout;
    handed->addWidget(m_rightHanded);
    handed->addWidget(m_leftHanded);
    handed->addStretch();
    auto *roles = new QHBoxLayout;
    roles->addWidget(m_leftLabel);
    roles->addStretch();
    roles->addWidget(m_rightLabel);
    auto *configLayout = new QVBoxLayout(config);
    configLayout->addLayout(handed);
    configLayout->addLayout(roles);

    auto *speed = new QGroupBox(tr("Double-click speed"), page);
    m_doubleClick = new QSlider(Qt::Horizontal, speed);
    m_doubleClick->setRange(0, doubleClickPosition(InputOptions::MinDoubleClickTime));
    m_doubleClick->setPageStep(1);
    m_doubleClick->setTickPosition(QSlider::TicksBelow);
    m_testArea = new DoubleClickTestArea(speed);
    connect(m_doubleClick, &QSlider::valueChanged, this, [this](int position) {
        m_testArea->setInterval(doubleClickTime(position));
        changed();
    });
    auto *slider = new QHBoxLayout;
    slider->addWidget(new QLabel(tr("Slow"), speed));
    slider->addWidget(m_doubleClick, 1);
    slider->addWidget(new QLabel(tr("Fast"), speed));
    auto *test = new QHBoxLayout;
    test->addWidget(new QLabel(tr("Test area:"), speed));
    test->addWidget(m_testArea);
    test->addStretch();
    auto *speedLayout = new QVBoxLayout(speed);
    speedLayout->addLayout(slider);
    speedLayout->addLayout(test);

    auto *layout = new QVBoxLayout(page);
    layout->addWidget(config);
    layout->addWidget(speed);
    layout->addStretch();
    return page;
}

QWidget *MousePropertiesDialog::pointersPage()
{
    auto *page = new QWidget;
    auto *group = new QGroupBox(tr("Scheme"), page);
    m_schemes = new QComboBox(group);
    m_schemes->addItem(tr("Standard"), int(PointerScheme::Standard));
    m_schemes->addItem(tr("Standard (large)"), int(PointerScheme::Large));
    m_schemes->addItem(tr("Standard (extra large)"), int(PointerScheme::ExtraLarge));
    connect(m_schemes, &QComboBox::currentIndexChanged, this, [this] {
        updatePointers();
        changed();
    });
    auto *groupLayout = new QVBoxLayout(group);
    groupLayout->addWidget(m_schemes);

    m_pointers = new QTreeWidget(page);
    m_pointers->setColumnCount(2);
    m_pointers->setHeaderHidden(true);
    m_pointers->setRootIsDecorated(false);
    m_pointers->setSelectionMode(QAbstractItemView::SingleSelection);
    m_pointers->header()->setStretchLastSection(false);
    m_pointers->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_pointers->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    for (const PointerRole &role : Roles) {
        auto *item = new QTreeWidgetItem(m_pointers, { tr(role.text) });
        item->setData(1, Qt::UserRole, QString::fromLatin1(role.cursor));
    }
    m_pointers->setMinimumSize(320, 260);

    auto *note = new QLabel(tr("A new scheme is used from the next time you log on."), page);
    note->setWordWrap(true);

    auto *layout = new QVBoxLayout(page);
    layout->addWidget(group);
    layout->addWidget(m_pointers, 1);
    layout->addWidget(note);
    return page;
}

QWidget *MousePropertiesDialog::motionPage()
{
    auto *page = new QWidget;
    auto *group = new QGroupBox(tr("Pointer speed"), page);
    m_speed = new QSlider(Qt::Horizontal, group);
    // labwc's -1 to 1, in tenths.
    m_speed->setRange(-10, 10);
    m_speed->setPageStep(2);
    m_speed->setTickInterval(2);
    m_speed->setTickPosition(QSlider::TicksBelow);
    connect(m_speed, &QSlider::valueChanged, this, &MousePropertiesDialog::changed);
    m_precision = new QCheckBox(tr("&Enhance pointer precision"), group);
    connect(m_precision, &QCheckBox::toggled, this, &MousePropertiesDialog::changed);
    auto *slider = new QHBoxLayout;
    slider->addWidget(new QLabel(tr("Slow"), group));
    slider->addWidget(m_speed, 1);
    slider->addWidget(new QLabel(tr("Fast"), group));
    auto *groupLayout = new QVBoxLayout(group);
    groupLayout->addLayout(slider);
    groupLayout->addWidget(m_precision);

    auto *layout = new QVBoxLayout(page);
    layout->addWidget(group);
    layout->addStretch();
    return page;
}

QWidget *MousePropertiesDialog::touchpadPage()
{
    auto *page = new QWidget;
    auto *group = new QGroupBox(tr("Touchpad"), page);
    m_tap = new QCheckBox(tr("&Tap to click"), group);
    m_naturalScroll = new QCheckBox(tr("&Reverse scrolling direction"), group);
    m_disableWhileTyping = new QCheckBox(tr("&Disable while typing"), group);
    auto *groupLayout = new QVBoxLayout(group);
    for (QCheckBox *box : { m_tap, m_naturalScroll, m_disableWhileTyping }) {
        groupLayout->addWidget(box);
        connect(box, &QCheckBox::toggled, this, &MousePropertiesDialog::changed);
    }
    auto *layout = new QVBoxLayout(page);
    layout->addWidget(group);
    layout->addStretch();
    return page;
}

int MousePropertiesDialog::doubleClickTime(int position)
{
    // Slow on the left, in NT's 100 ms steps.
    return InputOptions::MaxDoubleClickTime - 100 * position;
}

int MousePropertiesDialog::doubleClickPosition(int ms)
{
    const int clamped
        = qBound(InputOptions::MinDoubleClickTime, ms, InputOptions::MaxDoubleClickTime);
    return (InputOptions::MaxDoubleClickTime - clamped + 50) / 100;
}

void MousePropertiesDialog::updateButtonLabels()
{
    // What each button does, as NT's picture of the mouse listed it.
    const bool left = m_leftHanded->isChecked();
    const QString select = tr("- Normal Select\n- Normal Drag");
    const QString context = tr("- Context Menu\n- Special Drag");
    m_leftLabel->setText(tr("Left Button:") + QLatin1Char('\n') + (left ? context : select));
    m_rightLabel->setText(tr("Right Button:") + QLatin1Char('\n') + (left ? select : context));
}

void MousePropertiesDialog::changed()
{
    if (!m_preparing)
        m_apply->setEnabled(true);
}
PointerScheme MousePropertiesDialog::selectedScheme() const
{
    return PointerScheme(m_schemes->currentData().toInt());
}

void MousePropertiesDialog::prepare()
{
    m_preparing = true;
    const PointerScheme scheme = m_settings ? m_settings->pointerScheme() : PointerScheme::Standard;
    m_schemes->setCurrentIndex(m_schemes->findData(int(scheme)));
    updatePointers();

    // Unchosen values show labwc's and libinput's defaults.
    m_loaded = m_settings ? m_settings->inputOptions() : InputOptions();
    m_shownLeftHanded = m_loaded.leftHanded.value_or(false);
    m_shownDoubleClick = doubleClickPosition(
        m_loaded.doubleClickTime.value_or(InputOptions::DefaultDoubleClickTime));
    m_shownSpeed = qRound(m_loaded.pointerSpeed.value_or(0.0) * 10);
    m_shownPrecision = m_loaded.enhancePrecision.value_or(true);
    m_shownTap = m_loaded.tapToClick.value_or(true);
    m_shownNatural = m_loaded.naturalScroll.value_or(false);
    m_shownTyping = m_loaded.disableWhileTyping.value_or(true);
    (m_shownLeftHanded ? m_leftHanded : m_rightHanded)->setChecked(true);
    updateButtonLabels();
    m_doubleClick->setValue(m_shownDoubleClick);
    m_testArea->setInterval(doubleClickTime(m_shownDoubleClick));
    m_speed->setValue(m_shownSpeed);
    m_precision->setChecked(m_shownPrecision);
    if (m_tap) {
        m_tap->setChecked(m_shownTap);
        m_naturalScroll->setChecked(m_shownNatural);
        m_disableWhileTyping->setChecked(m_shownTyping);
    }
    m_apply->setEnabled(false);
    m_preparing = false;
}

InputOptions MousePropertiesDialog::chosenOptions() const
{
    // Keyboard Properties may have changed its own options since.
    InputOptions options = m_settings ? m_settings->inputOptions() : m_loaded;
    if (m_leftHanded->isChecked() != m_shownLeftHanded)
        options.leftHanded = m_leftHanded->isChecked();
    if (m_doubleClick->value() != m_shownDoubleClick)
        options.doubleClickTime = doubleClickTime(m_doubleClick->value());
    if (m_speed->value() != m_shownSpeed)
        options.pointerSpeed = m_speed->value() / 10.0;
    if (m_precision->isChecked() != m_shownPrecision)
        options.enhancePrecision = m_precision->isChecked();
    if (m_tap) {
        if (m_tap->isChecked() != m_shownTap)
            options.tapToClick = m_tap->isChecked();
        if (m_naturalScroll->isChecked() != m_shownNatural)
            options.naturalScroll = m_naturalScroll->isChecked();
        if (m_disableWhileTyping->isChecked() != m_shownTyping)
            options.disableWhileTyping = m_disableWhileTyping->isChecked();
    }
    return options;
}

void MousePropertiesDialog::updatePointers()
{
    // Each pointer as the selected scheme draws it.
    const PointerScheme scheme = selectedScheme();
    const int size = pointerSchemeSize(scheme);
    m_pointers->setIconSize(QSize(size, size));
    for (int i = 0; i < m_pointers->topLevelItemCount(); ++i) {
        QTreeWidgetItem *item = m_pointers->topLevelItem(i);
        item->setIcon(1,
            QIcon(pointerPreview(
                item->data(1, Qt::UserRole).toString(), scheme, devicePixelRatioF())));
    }
}

void MousePropertiesDialog::apply()
{
    if (m_settings) {
        const InputOptions options = chosenOptions();
        if (options != m_settings->inputOptions()) {
            m_settings->setInputOptions(options);
            Q_EMIT inputApplied();
        }
        // What is shown is now what is saved.
        m_shownLeftHanded = m_leftHanded->isChecked();
        m_shownDoubleClick = m_doubleClick->value();
        m_shownSpeed = m_speed->value();
        m_shownPrecision = m_precision->isChecked();
        if (m_tap) {
            m_shownTap = m_tap->isChecked();
            m_shownNatural = m_naturalScroll->isChecked();
            m_shownTyping = m_disableWhileTyping->isChecked();
        }
    }
    if (m_settings && selectedScheme() != m_settings->pointerScheme()) {
        m_settings->setPointerScheme(selectedScheme());
        // As NT said of settings that wait for the next log on.
        auto *box = new QMessageBox(QMessageBox::Information, tr("Mouse Properties"),
            tr("The new pointers will be used the next time you log on."), QMessageBox::Ok, this);
        box->setAttribute(Qt::WA_DeleteOnClose);
        box->open();
    }
    m_apply->setEnabled(false);
}

void MousePropertiesDialog::accept()
{
    apply();
    QDialog::accept();
}

} // namespace Daytona
