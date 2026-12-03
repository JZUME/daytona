// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include "inputoptions.h"
#include "keyboardlayout.h"
#include "settings.h"

#include <QDialog>
#include <QTimer>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QSlider;
class QTabWidget;
class QTreeWidget;

namespace Daytona {

// NT's Add Input Locale: a language, then one of its keyboard layouts.
class AddInputLocaleDialog : public QDialog
{
    Q_OBJECT

public:
    explicit AddInputLocaleDialog(const LayoutRegistry *registry, QWidget *parent = nullptr);

    QComboBox *languageBox() const { return m_languages; }
    QComboBox *layoutBox() const { return m_layouts; }
    InputLocale selectedLocale() const;

private:
    void updateLayouts();

    const LayoutRegistry *m_registry;
    QComboBox *m_languages;
    QComboBox *m_layouts;
};

// NT's cursor blink rate sample: a text cursor blinking at the Speed tab's
// rate (a whole cycle in ms, 0 for none).
class CursorBlinkSample : public QWidget
{
    Q_OBJECT

public:
    explicit CursorBlinkSample(QWidget *parent = nullptr);
    void setCycle(int ms);
    QSize sizeHint() const override { return { 24, 24 }; }

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QTimer m_timer;
    bool m_visible = true;
};

// NT's Keyboard Properties: the Speed tab (repeat delay and rate, with a box
// to try them, and the cursor blink rate) and the Input Locales tab (the
// installed input locales, the default one and the hot key that switches
// between them). Applied straight away through labwc, and kept for the
// next log on.
class KeyboardPropertiesDialog : public QDialog
{
    Q_OBJECT

public:
    explicit KeyboardPropertiesDialog(Settings *settings, QWidget *parent = nullptr);

    // Reads the current settings.
    void prepare();
    // The system's keyboard file, for tests (defaultSystemKeyboardFile()).
    void setSystemKeyboardFile(const QString &path) { m_systemFile = path; }

    QTabWidget *tabs() const { return m_tabs; }
    QSlider *repeatDelaySlider() const { return m_repeatDelay; }
    QSlider *repeatRateSlider() const { return m_repeatRate; }
    QLineEdit *repeatTestBox() const { return m_repeatTest; }
    QSlider *blinkSlider() const { return m_blink; }
    QTreeWidget *localeList() const { return m_list; }
    QPushButton *addButton() const { return m_add; }
    QPushButton *removeButton() const { return m_remove; }
    QPushButton *defaultButton() const { return m_setDefault; }
    QPushButton *applyButton() const { return m_apply; }
    QRadioButton *hotkeyButton(LayoutHotkey hotkey) const;
    QLabel *defaultLabel() const { return m_defaultLabel; }

    QList<InputLocale> locales() const { return m_locales; }
    LayoutHotkey hotkey() const;
    const LayoutRegistry &registry() const { return m_registry; }

    // Adds a locale to the end of the list, as Add... does.
    void addLocale(const InputLocale &locale);
    void removeSelected();
    void setSelectedAsDefault();

    // The repeat delay and cursor blink cycle a slider position stands for,
    // and back.
    static int repeatDelay(int position);
    static int repeatDelayPosition(int ms);
    static int cursorBlinkTime(int position);
    static int cursorBlinkPosition(int ms);

public Q_SLOTS:
    void accept() override;
    void apply();

Q_SIGNALS:
    // The input locales were saved; the session's keyboard should follow
    // them.
    void applied();
    // The Speed tab's options were saved and should be applied now
    // (applyInputOptions).
    void inputApplied();

private:
    QWidget *speedPage();
    QWidget *localesPage();
    void localesChanged();
    void rebuildList(int select);
    void updateButtons();
    void changed();

    Settings *m_settings;
    QTabWidget *m_tabs;
    QSlider *m_repeatDelay;
    QSlider *m_repeatRate;
    QLineEdit *m_repeatTest;
    QSlider *m_blink;
    CursorBlinkSample *m_blinkSample;
    InputOptions m_loaded;
    int m_shownDelay = 0;
    int m_shownRate = 0;
    int m_shownBlink = 0;
    bool m_localesChanged = false;
    QString m_systemFile = defaultSystemKeyboardFile();
    LayoutRegistry m_registry;
    QList<InputLocale> m_locales;
    QTreeWidget *m_list;
    QPushButton *m_add;
    QPushButton *m_remove;
    QPushButton *m_setDefault;
    QLabel *m_defaultLabel;
    QRadioButton *m_leftAltShift;
    QRadioButton *m_ctrlShift;
    QRadioButton *m_noHotkey;
    QPushButton *m_apply;
    bool m_preparing = false;
};

} // namespace Daytona
