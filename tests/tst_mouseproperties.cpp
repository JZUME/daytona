// SPDX-License-Identifier: GPL-3.0-or-later

#include "mouseproperties.h"
#include "settings.h"

#include <QCheckBox>
#include <QComboBox>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalSpy>
#include <QSlider>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTest>
#include <QTreeWidget>

using namespace Daytona;

class TestMouseProperties : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        // The cursor theme this build generated.
        qputenv("XCURSOR_PATH", DAYTONA_CURSOR_ICONS);
    }

    void schemes()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        MousePropertiesDialog dialog(&settings, false);
        QCOMPARE(dialog.windowTitle(), QStringLiteral("Mouse Properties"));
        QCOMPARE(dialog.schemeBox()->count(), 3);
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Standard"));
        QCOMPARE(dialog.pointerList()->topLevelItemCount(), 13);
        QCOMPARE(dialog.pointerList()->topLevelItem(0)->text(0), QStringLiteral("Normal Select"));
        QVERIFY(!dialog.applyButton()->isEnabled());

        dialog.schemeBox()->setCurrentIndex(2);
        QCOMPARE(dialog.selectedScheme(), PointerScheme::ExtraLarge);
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.apply();
        QCOMPARE(settings.pointerScheme(), PointerScheme::ExtraLarge);
        QVERIFY(!dialog.applyButton()->isEnabled());
        // It takes effect at the next log on, and says so (not modal).
        const auto boxes = dialog.findChildren<QMessageBox *>();
        QCOMPARE(boxes.size(), 1);
        QVERIFY(boxes.first()->text().contains(QStringLiteral("next time you log on")));
        boxes.first()->close();

        MousePropertiesDialog again(&settings, false);
        QCOMPARE(again.schemeBox()->currentText(), QStringLiteral("Standard (extra large)"));
    }

    void tabs()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        MousePropertiesDialog without(&settings, false);
        QCOMPARE(without.tabs()->count(), 3);
        QCOMPARE(without.tabs()->tabText(0), QStringLiteral("Buttons"));
        QCOMPARE(without.tabs()->tabText(1), QStringLiteral("Pointers"));
        QCOMPARE(without.tabs()->tabText(2), QStringLiteral("Motion"));
        QVERIFY(!without.tapBox());
        MousePropertiesDialog with(&settings, true);
        QCOMPARE(with.tabs()->count(), 4);
        QCOMPARE(with.tabs()->tabText(3), QStringLiteral("Touchpad"));
    }

    void buttonsAndMotion()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        MousePropertiesDialog dialog(&settings, true);
        QSignalSpy applied(&dialog, &MousePropertiesDialog::inputApplied);
        // Nothing chosen: labwc's and libinput's defaults.
        QVERIFY(!dialog.leftHandedButton()->isChecked());
        QCOMPARE(MousePropertiesDialog::doubleClickTime(dialog.doubleClickSlider()->value()), 500);
        QCOMPARE(dialog.speedSlider()->value(), 0);
        QVERIFY(dialog.precisionBox()->isChecked());
        QVERIFY(dialog.tapBox()->isChecked());
        QVERIFY(!dialog.naturalScrollBox()->isChecked());
        QVERIFY(dialog.typingBox()->isChecked());

        dialog.leftHandedButton()->setChecked(true);
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.speedSlider()->setValue(5);
        dialog.naturalScrollBox()->setChecked(true);
        dialog.apply();
        QCOMPARE(applied.count(), 1);
        // Only what was changed is saved; the rest stays labwc's own.
        InputOptions expected;
        expected.leftHanded = true;
        expected.pointerSpeed = 0.5;
        expected.naturalScroll = true;
        QCOMPARE(settings.inputOptions(), expected);
        QVERIFY(!dialog.applyButton()->isEnabled());
        // The pointer scheme was not changed, so no log-on notice.
        QVERIFY(dialog.findChildren<QMessageBox *>().isEmpty());

        // Applying again with nothing new saves nothing.
        dialog.apply();
        QCOMPARE(applied.count(), 1);

        // Keyboard Properties' options are kept.
        InputOptions withKeyboard = settings.inputOptions();
        withKeyboard.repeatRate = 10;
        settings.setInputOptions(withKeyboard);
        dialog.doubleClickSlider()->setValue(MousePropertiesDialog::doubleClickPosition(300));
        dialog.apply();
        QCOMPARE(settings.inputOptions().repeatRate, std::optional<int>(10));
        QCOMPARE(settings.inputOptions().doubleClickTime, std::optional<int>(300));

        MousePropertiesDialog again(&settings, false);
        QVERIFY(again.leftHandedButton()->isChecked());
        QCOMPARE(again.speedSlider()->value(), 5);
    }

    void doubleClickSlider()
    {
        QCOMPARE(MousePropertiesDialog::doubleClickTime(0), 900); // Slow
        QCOMPARE(MousePropertiesDialog::doubleClickTime(8), 100); // Fast
        for (int ms : { 100, 300, 500, 900 })
            QCOMPARE(MousePropertiesDialog::doubleClickTime(
                         MousePropertiesDialog::doubleClickPosition(ms)),
                ms);
        QCOMPARE(MousePropertiesDialog::doubleClickPosition(5000), 0);
    }

    void testArea()
    {
        DoubleClickTestArea area;
        area.resize(48, 48);
        area.setInterval(900);
        QTest::mouseClick(&area, Qt::LeftButton);
        QTest::mouseClick(&area, Qt::LeftButton);
        QVERIFY(area.isOpen());
        // Two presses further apart than the setting are not a double-click.
        area.setInterval(100);
        QTest::mouseClick(&area, Qt::LeftButton);
        QTest::qWait(250);
        QTest::mouseClick(&area, Qt::LeftButton);
        QVERIFY(area.isOpen());
    }

    void previews()
    {
        // Each scheme's pointers, drawn at its size from the cursor theme.
        for (const auto &[scheme, size] :
            { std::pair { PointerScheme::Standard, 32 }, std::pair { PointerScheme::Large, 64 },
                std::pair { PointerScheme::ExtraLarge, 96 } }) {
            for (qreal ratio : { 1.0, 2.0 }) {
                const QPixmap pixmap = pointerPreview(QStringLiteral("left_ptr"), scheme, ratio);
                QVERIFY(!pixmap.isNull());
                QCOMPARE(pixmap.deviceIndependentSize().toSize(), QSize(size, size));
            }
        }
        QVERIFY(
            pointerPreview(QStringLiteral("no-such-cursor"), PointerScheme::Standard, 1).isNull());

        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        MousePropertiesDialog dialog(&settings, false);
        for (int i = 0; i < dialog.pointerList()->topLevelItemCount(); ++i) {
            QTreeWidgetItem *item = dialog.pointerList()->topLevelItem(i);
            QVERIFY2(!item->icon(1).isNull(), qPrintable(item->text(0)));
        }
    }
};

QTEST_MAIN(TestMouseProperties)
#include "tst_mouseproperties.moc"
