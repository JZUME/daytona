// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "inputoptions.h"
#include "settings.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QPixmap>

class QCheckBox;
class QComboBox;
class QLabel;
class QPushButton;
class QRadioButton;
class QSlider;
class QTabWidget;
class QTreeWidget;

namespace Daytona {

// A pointer at a scheme's size, from Daytona's cursor theme, or a null
// pixmap when the theme is not installed. ratio is the screen's device
// pixel ratio.
QPixmap pointerPreview(const QString &cursorName, PointerScheme scheme, qreal ratio);

// Windows 2000's double-click test area: a folder that opens, or closes
// again, when double-clicked within the time the Buttons tab sets.
class DoubleClickTestArea : public QWidget
{
    Q_OBJECT

public:
    explicit DoubleClickTestArea(QWidget *parent = nullptr);
    void setInterval(int ms) { m_interval = ms; }
    bool isOpen() const { return m_open; }
    QSize sizeHint() const override { return { 48, 48 }; }

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    int m_interval = InputOptions::DefaultDoubleClickTime;
    bool m_open = false;
    QElapsedTimer m_lastPress;
};

// NT's Mouse Properties: the Buttons tab (button configuration and
// double-click speed), the Pointers tab (a pointer scheme, Standard, Large
// or Extra Large, applied at the next log on, when daytona-session sets the
// cursor size for everything), the Motion tab (pointer speed and Windows
// 2000's Enhance pointer precision) and, on machines with a touchpad, a
// Touchpad tab. The options apply at once (inputApplied()).
class MousePropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit MousePropertiesDialog(
        Settings *settings, bool touchpad = hasTouchpad(), QWidget *parent = nullptr);

    // Reads the current settings.
    void prepare();

    QTabWidget *tabs() const { return m_tabs; }
    QComboBox *schemeBox() const { return m_schemes; }
    QTreeWidget *pointerList() const { return m_pointers; }
    QPushButton *applyButton() const { return m_apply; }
    QRadioButton *leftHandedButton() const { return m_leftHanded; }
    QSlider *doubleClickSlider() const { return m_doubleClick; }
    DoubleClickTestArea *testArea() const { return m_testArea; }
    QSlider *speedSlider() const { return m_speed; }
    QCheckBox *precisionBox() const { return m_precision; }
    QCheckBox *tapBox() const { return m_tap; }
    QCheckBox *naturalScrollBox() const { return m_naturalScroll; }
    QCheckBox *typingBox() const { return m_disableWhileTyping; }
    PointerScheme selectedScheme() const;

    // The double-click time a slider position stands for, and back.
    static int doubleClickTime(int position);
    static int doubleClickPosition(int ms);

public Q_SLOTS:
    void accept() override;
    void apply();

Q_SIGNALS:
    // The mouse options were saved and should be applied now
    // (applyInputOptions).
    void inputApplied();

private:
    QWidget *buttonsPage();
    QWidget *pointersPage();
    QWidget *motionPage();
    QWidget *touchpadPage();
    void updatePointers();
    void updateButtonLabels();
    void changed();
    // The saved options with what the user changed on these tabs: a value
    // the user did not change stays as it was (possibly unset).
    InputOptions chosenOptions() const;

    Settings *m_settings;
    QTabWidget *m_tabs;
    QComboBox *m_schemes;
    QTreeWidget *m_pointers;
    QRadioButton *m_rightHanded;
    QRadioButton *m_leftHanded;
    QLabel *m_leftLabel;
    QLabel *m_rightLabel;
    QSlider *m_doubleClick;
    DoubleClickTestArea *m_testArea;
    QSlider *m_speed;
    QCheckBox *m_precision;
    QCheckBox *m_tap = nullptr;
    QCheckBox *m_naturalScroll = nullptr;
    QCheckBox *m_disableWhileTyping = nullptr;
    QPushButton *m_apply;
    InputOptions m_loaded;
    // What the widgets showed after prepare().
    bool m_shownLeftHanded = false;
    int m_shownDoubleClick = 0;
    int m_shownSpeed = 0;
    bool m_shownPrecision = true;
    bool m_shownTap = true;
    bool m_shownNatural = false;
    bool m_shownTyping = true;
    bool m_preparing = false;
};

} // namespace Daytona
