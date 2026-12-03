// SPDX-License-Identifier: GPL-3.0-or-later

#include "inputoptions.h"

#include "effectsoptions.h"
#include "gtktheme.h"
#include "keyboardlayout.h"
#include "labwctheme.h"
#include "settings.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QGuiApplication>
#include <QLoggingCategory>
#include <QStyleHints>

Q_LOGGING_CATEGORY(lcInput, "daytona.input", QtInfoMsg)

namespace Daytona {

namespace {

    const QByteArray BlockStart = "  <!-- Mouse and Keyboard Properties: begin -->\n";
    const QByteArray BlockEnd = "  <!-- Mouse and Keyboard Properties: end -->\n";
    const QByteArray ConfigEnd = "</labwc_config>";

    QByteArray yesNo(bool on)
    {
        return on ? "yes" : "no";
    }

    QByteArray element(const char *name, const QByteArray &value, int indent)
    {
        return QByteArray(indent, ' ') + '<' + name + '>' + value + "</" + name + ">\n";
    }

    // The pointer settings for one libinput category.
    QByteArray pointerSettings(const InputOptions &options, bool touchpad)
    {
        QByteArray xml;
        if (options.leftHanded)
            xml += element("leftHanded", yesNo(*options.leftHanded), 6);
        if (options.pointerSpeed) {
            const double speed = qBound(-1.0, *options.pointerSpeed, 1.0);
            xml += element("pointerSpeed", QByteArray::number(speed, 'f', 2), 6);
        }
        if (options.enhancePrecision)
            xml += element("accelProfile", *options.enhancePrecision ? "adaptive" : "flat", 6);
        if (touchpad) {
            if (options.tapToClick)
                xml += element("tap", yesNo(*options.tapToClick), 6);
            if (options.naturalScroll)
                xml += element("naturalScroll", yesNo(*options.naturalScroll), 6);
            if (options.disableWhileTyping)
                xml += element("disableWhileTyping", yesNo(*options.disableWhileTyping), 6);
        }
        return xml;
    }

} // namespace

QByteArray labwcInputXml(const InputOptions &options)
{
    QByteArray xml;
    // labwc uses the touchpad category for touchpads, else the default one,
    // so the pointer settings go in both.
    const QByteArray pointer = pointerSettings(options, false);
    const QByteArray touchpad = pointerSettings(options, true);
    if (!pointer.isEmpty() || !touchpad.isEmpty()) {
        xml += "  <libinput>\n";
        if (!pointer.isEmpty())
            xml += "    <device category=\"default\">\n" + pointer + "    </device>\n";
        if (!touchpad.isEmpty())
            xml += "    <device category=\"touchpad\">\n" + touchpad + "    </device>\n";
        xml += "  </libinput>\n";
    }
    QByteArray keyboard;
    if (options.repeatRate) {
        const int rate
            = qBound(InputOptions::MinRepeatRate, *options.repeatRate, InputOptions::MaxRepeatRate);
        keyboard += element("repeatRate", QByteArray::number(rate), 4);
    }
    if (options.repeatDelay) {
        const int delay = qBound(
            InputOptions::MinRepeatDelay, *options.repeatDelay, InputOptions::MaxRepeatDelay);
        keyboard += element("repeatDelay", QByteArray::number(delay), 4);
    }
    if (!keyboard.isEmpty())
        xml += "  <keyboard>\n" + keyboard + "  </keyboard>\n";
    if (options.doubleClickTime) {
        const int time = qBound(InputOptions::MinDoubleClickTime, *options.doubleClickTime,
            InputOptions::MaxDoubleClickTime);
        xml += "  <mouse>\n" + element("doubleClickTime", QByteArray::number(time), 4)
            + "  </mouse>\n";
    }
    return xml;
}

QByteArray labwcRcWithInput(const QByteArray &rc, const InputOptions &options)
{
    QByteArray result = rc;
    const qsizetype start = result.indexOf(BlockStart);
    const qsizetype end = start < 0 ? -1 : result.indexOf(BlockEnd, start);
    if (end >= 0)
        result.remove(start, end + BlockEnd.size() - start);
    const QByteArray block = labwcInputXml(options);
    if (block.isEmpty())
        return result;
    const qsizetype close = result.lastIndexOf(ConfigEnd);
    if (close < 0)
        return result;
    result.insert(close, BlockStart + block + BlockEnd);
    return result;
}

bool hasTouchpad(const QString &udevDataDir)
{
    // Input devices are character devices with major number 13.
    QDirIterator it(udevDataDir, { QStringLiteral("c13:*") }, QDir::Files);
    while (it.hasNext()) {
        QFile file(it.next());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QList<QByteArray> lines = file.read(64 * 1024).split('\n');
        if (lines.contains("E:ID_INPUT_TOUCHPAD=1"))
            return true;
    }
    return false;
}

bool applyInputOptions(const Settings &settings, QString *error)
{
    const InputOptions options = settings.inputOptions();

    // Qt in the shell itself; other Qt programs read daytona.ini through the
    // daytona style when they start.
    if (auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        if (options.doubleClickTime)
            app->styleHints()->setMouseDoubleClickInterval(*options.doubleClickTime);
        if (options.cursorBlinkTime)
            app->styleHints()->setCursorFlashTime(*options.cursorBlinkTime);
    }

    // GTK programs started from now on (GTK reads settings.ini at start).
    QList<QPair<QByteArray, QByteArray>> gtk;
    if (options.doubleClickTime)
        gtk.append({ "gtk-double-click-time", QByteArray::number(*options.doubleClickTime) });
    if (options.cursorBlinkTime) {
        gtk.append({ QByteArray("gtk-cursor-blink"),
            QByteArray(*options.cursorBlinkTime > 0 ? "true" : "false") });
        if (*options.cursorBlinkTime > 0)
            gtk.append({ "gtk-cursor-blink-time", QByteArray::number(*options.cursorBlinkTime) });
    }
    QString gtkError;
    if (!gtk.isEmpty() && !setGtkSettingValues(gtkSettingsPath(), gtk, &gtkError))
        qCWarning(lcInput) << "GTK settings not changed:" << gtkError;

    // labwc: pointer, touchpad, repeat and its own double-click time.
    if (!writeLabwcRc(labwcConfigDir(), settings.dragFullWindows(), options, error))
        return false;
    reconfigureLabwc();
    return true;
}

} // namespace Daytona
