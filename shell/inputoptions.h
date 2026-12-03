// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QByteArray>
#include <QString>
#include <optional>

namespace Daytona {

class Settings;

// Mouse Properties' Buttons, Motion and Touchpad tabs and Keyboard
// Properties' Speed tab. A value that was never chosen is empty, and the
// compositor's (or toolkit's) own default applies.
struct InputOptions
{
    // NT's ranges, in labwc's and the toolkits' units.
    static constexpr int MinDoubleClickTime = 100; // ms, Fast
    static constexpr int MaxDoubleClickTime = 900; // ms, Slow
    static constexpr int DefaultDoubleClickTime = 500;
    static constexpr int MinRepeatDelay = 250; // ms, Short
    static constexpr int MaxRepeatDelay = 1000; // ms, Long
    static constexpr int DefaultRepeatDelay = 600; // labwc's
    static constexpr int MinRepeatRate = 2; // characters a second, Slow
    static constexpr int MaxRepeatRate = 30; // Fast
    static constexpr int DefaultRepeatRate = 25; // labwc's
    // A whole on-and-off cycle, as Qt's cursorFlashTime and GTK's
    // gtk-cursor-blink-time; 0 is NT's None (no blinking).
    static constexpr int MinCursorBlinkTime = 200; // Fast
    static constexpr int MaxCursorBlinkTime = 2000; // Slow
    static constexpr int DefaultCursorBlinkTime = 1060; // NT's 530 ms each way

    // Buttons: primary and secondary buttons swapped; double-click time.
    std::optional<bool> leftHanded;
    std::optional<int> doubleClickTime;
    // Motion: pointer speed, -1 (slow) to 1 (fast); Windows 2000's "Enhance
    // pointer precision", libinput's adaptive (on) or flat (off) profile.
    std::optional<double> pointerSpeed;
    std::optional<bool> enhancePrecision;
    // Touchpad: tap to click, natural (reverse) scrolling and disable while
    // typing.
    std::optional<bool> tapToClick;
    std::optional<bool> naturalScroll;
    std::optional<bool> disableWhileTyping;
    // Keyboard Speed: repeat delay (ms), repeat rate (characters a second)
    // and cursor blink time (ms per cycle, 0 for none).
    std::optional<int> repeatDelay;
    std::optional<int> repeatRate;
    std::optional<int> cursorBlinkTime;

    bool operator==(const InputOptions &other) const
    {
        return leftHanded == other.leftHanded && doubleClickTime == other.doubleClickTime
            && pointerSpeed == other.pointerSpeed && enhancePrecision == other.enhancePrecision
            && tapToClick == other.tapToClick && naturalScroll == other.naturalScroll
            && disableWhileTyping == other.disableWhileTyping && repeatDelay == other.repeatDelay
            && repeatRate == other.repeatRate && cursorBlinkTime == other.cursorBlinkTime;
    }
    bool operator!=(const InputOptions &other) const { return !(*this == other); }
};

// labwc's configuration for the options that labwc applies: a <libinput>
// block (default and touchpad categories), <keyboard> repeat and <mouse>
// double-click time. Empty when none of them is set. Placed after the
// installed rc.xml's own blocks, it wins over them.
QByteArray labwcInputXml(const InputOptions &options);

// rc with Daytona's input block in it (labwcInputXml), replacing any block
// added before, so the result never depends on what rc held. An empty
// block leaves rc as installed.
QByteArray labwcRcWithInput(const QByteArray &rc, const InputOptions &options);

// Whether this machine has a touchpad: an input device udev marks with
// ID_INPUT_TOUCHPAD=1, from its database (udevDataDir, /run/udev/data).
bool hasTouchpad(const QString &udevDataDir = QStringLiteral("/run/udev/data"));

// Applies the options now: labwc's rc.xml in its configuration directory
// (with the Effects tab's settings, see writeLabwcRc) and a reconfigure,
// GTK's double-click and cursor blink times in Daytona's own settings.ini
// (for GTK programs started from now on), and Qt's in this process. Other
// Qt programs take them when they next start (the daytona style reads
// daytona.ini). Returns false, with error, when labwc's file cannot be written.
bool applyInputOptions(const Settings &settings, QString *error = nullptr);

} // namespace Daytona
