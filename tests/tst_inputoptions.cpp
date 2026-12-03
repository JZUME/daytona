// SPDX-License-Identifier: GPL-3.0-or-later

#include "effectsoptions.h"
#include "inputoptions.h"
#include "settings.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTest>

using namespace Daytona;

namespace {

const QByteArray Rc = "<?xml version=\"1.0\"?>\n<labwc_config>\n  <keyboard>\n"
                      "  </keyboard>\n  <mouse>\n    <doubleClickTime>500</doubleClickTime>\n"
                      "  </mouse>\n</labwc_config>\n";

void writeFile(const QString &path, const QByteArray &data)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write(data);
}

QByteArray readFile(const QString &path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class TestInputOptions : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void nothingChosen()
    {
        // No [Mouse] or [Keyboard] options: labwc's file as installed.
        QVERIFY(labwcInputXml({}).isEmpty());
        QCOMPARE(labwcRcWithInput(Rc, {}), Rc);
    }

    void everyOption()
    {
        InputOptions options;
        options.leftHanded = true;
        options.pointerSpeed = -0.5;
        options.enhancePrecision = false;
        options.tapToClick = false;
        options.naturalScroll = true;
        options.disableWhileTyping = false;
        options.repeatDelay = 250;
        options.repeatRate = 30;
        options.doubleClickTime = 300;
        options.cursorBlinkTime = 0; // not labwc's
        const QByteArray expected = "  <libinput>\n"
                                    "    <device category=\"default\">\n"
                                    "      <leftHanded>yes</leftHanded>\n"
                                    "      <pointerSpeed>-0.50</pointerSpeed>\n"
                                    "      <accelProfile>flat</accelProfile>\n"
                                    "    </device>\n"
                                    "    <device category=\"touchpad\">\n"
                                    "      <leftHanded>yes</leftHanded>\n"
                                    "      <pointerSpeed>-0.50</pointerSpeed>\n"
                                    "      <accelProfile>flat</accelProfile>\n"
                                    "      <tap>no</tap>\n"
                                    "      <naturalScroll>yes</naturalScroll>\n"
                                    "      <disableWhileTyping>no</disableWhileTyping>\n"
                                    "    </device>\n"
                                    "  </libinput>\n"
                                    "  <keyboard>\n"
                                    "    <repeatRate>30</repeatRate>\n"
                                    "    <repeatDelay>250</repeatDelay>\n"
                                    "  </keyboard>\n"
                                    "  <mouse>\n"
                                    "    <doubleClickTime>300</doubleClickTime>\n"
                                    "  </mouse>\n";
        QCOMPARE(labwcInputXml(options), expected);

        // Placed last, so it wins over the installed blocks.
        const QByteArray rc = labwcRcWithInput(Rc, options);
        QVERIFY(rc.endsWith(expected
            + "  <!-- Mouse and Keyboard Properties: end -->\n"
              "</labwc_config>\n"));
        QVERIFY(rc.startsWith(Rc.left(Rc.indexOf("</labwc_config>"))));
        // Replaced, never added twice; and taken out when nothing is set.
        QCOMPARE(labwcRcWithInput(rc, options), rc);
        options.repeatRate = 10;
        QVERIFY(labwcRcWithInput(rc, options).contains("<repeatRate>10</repeatRate>"));
        QCOMPARE(labwcRcWithInput(rc, options).count("<libinput>"), 1);
        QCOMPARE(labwcRcWithInput(rc, {}), Rc);
    }

    void onlyTouchpadOptions()
    {
        InputOptions options;
        options.tapToClick = true;
        const QByteArray xml = labwcInputXml(options);
        QVERIFY(!xml.contains("category=\"default\""));
        QVERIFY(xml.contains("<device category=\"touchpad\">\n      <tap>yes</tap>\n"));
        QVERIFY(!xml.contains("<keyboard>"));
        QVERIFY(!xml.contains("<mouse>"));
    }

    void withEffects()
    {
        // The Effects tab's block and this one live side by side.
        QTemporaryDir dir;
        writeFile(dir.filePath(QStringLiteral("rc.xml")), Rc);
        InputOptions options;
        options.repeatDelay = 500;
        QVERIFY(writeLabwcRc(dir.path(), false, options));
        const QByteArray rc = readFile(dir.filePath(QStringLiteral("rc.xml")));
        QVERIFY(rc.contains("<drawContents>no</drawContents>"));
        QVERIFY(rc.contains("<repeatDelay>500</repeatDelay>"));
        QVERIFY(writeLabwcRc(dir.path(), true, {}));
        QCOMPARE(readFile(dir.filePath(QStringLiteral("rc.xml"))), Rc);
    }

    void settingsRoundTrip()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("daytona.ini"));
        Settings settings(path);
        QCOMPARE(settings.inputOptions(), InputOptions());

        InputOptions options;
        options.leftHanded = true;
        options.doubleClickTime = 700;
        options.pointerSpeed = 0.3;
        options.enhancePrecision = false;
        options.tapToClick = true;
        options.naturalScroll = false;
        options.disableWhileTyping = true;
        options.repeatDelay = 750;
        options.repeatRate = 12;
        options.cursorBlinkTime = 0;
        settings.setInputOptions(options);
        QCOMPARE(Settings(path).inputOptions(), options);

        // Unset again: the keys go.
        options.repeatRate.reset();
        settings.setInputOptions(options);
        QVERIFY(!readFile(path).contains("RepeatRate"));
        QCOMPARE(Settings(path).inputOptions(), options);
    }

    void invalidValuesIgnored()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("daytona.ini"));
        writeFile(path,
            "[Mouse]\nLeftHanded=maybe\nDoubleClickTime=5\nPointerSpeed=2\n"
            "[Keyboard]\nRepeatDelay=abc\nRepeatRate=100\nCursorBlinkTime=50\n");
        QCOMPARE(Settings(path).inputOptions(), InputOptions());
    }

    void touchpadDetection()
    {
        QTemporaryDir udev;
        QVERIFY(!hasTouchpad(udev.path()));
        writeFile(udev.filePath(QStringLiteral("c13:64")), "E:ID_INPUT=1\nE:ID_INPUT_MOUSE=1\n");
        writeFile(udev.filePath(QStringLiteral("b8:0")), "E:ID_INPUT_TOUCHPAD=1\n"); // not input
        QVERIFY(!hasTouchpad(udev.path()));
        writeFile(udev.filePath(QStringLiteral("c13:65")),
            "E:ID_INPUT=1\nE:ID_INPUT_TOUCHPAD=1\nE:ID_INPUT_MOUSE=1\n");
        QVERIFY(hasTouchpad(udev.path()));
    }
};

QTEST_GUILESS_MAIN(TestInputOptions)
#include "tst_inputoptions.moc"
