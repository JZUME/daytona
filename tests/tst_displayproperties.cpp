// SPDX-License-Identifier: GPL-3.0-or-later

#include "colourscheme.h"
#include "displayproperties.h"
#include "effectsoptions.h"
#include "monitorlayout.h"
#include "outputmanager.h"
#include "settings.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFontComboBox>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalSpy>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <QTimer>
#include <QToolButton>

using namespace Daytona;

namespace {

// Stands in for the compositor: records requests and answers them at once,
// applying them when it accepts. DP-1 has screenModes; with screenList set,
// HDMI-1 is a second, smaller screen.
class FakeScaler : public ScreenSettings
{
public:
    QStringList screens() const override { return screenList; }
    QString description(const QString &screen) const override
    {
        return QStringLiteral("Maker Model (%1)").arg(screen);
    }
    bool isEnabled(const QString &screen) const override { return !disabled.contains(screen); }
    QPoint position(const QString &screen) const override { return positions.value(screen); }
    double scale(const QString &screen) const override { return scales.value(screen); }
    QList<ScreenMode> modes(const QString &screen) const override
    {
        if (screen == QStringLiteral("DP-1"))
            return screenModes;
        if (screen == QStringLiteral("HDMI-1"))
            return { mode(1280, 1024, 60000, true), mode(1024, 768, 60000) };
        return {};
    }
    ScreenMode currentMode(const QString &screen) const override
    {
        if (disabled.contains(screen))
            return {};
        if (screen == QStringLiteral("DP-1"))
            return current;
        if (screen == QStringLiteral("HDMI-1"))
            return hdmiCurrent;
        return {};
    }
    QString identity(const QString &screen) const override
    {
        return QStringLiteral("Maker Model ") + screen;
    }
    void change(const QList<ScreenChange> &changes, const std::function<void(bool)> &done) override
    {
        batches.append(changes);
        for (const ScreenChange &one : changes) {
            if (one.scale > 0)
                requests.append({ one.screen, one.scale });
            if (one.mode.isValid())
                modeRequests.append(modeKey(one.mode));
            if (!accept)
                continue;
            if (one.scale > 0)
                scales.insert(one.screen, one.scale);
            if (one.mode.isValid() && one.screen == QStringLiteral("DP-1"))
                current = one.mode;
            if (one.mode.isValid() && one.screen == QStringLiteral("HDMI-1"))
                hdmiCurrent = one.mode;
            if (one.position)
                positions.insert(one.screen, *one.position);
            if (one.enabled && *one.enabled)
                disabled.remove(one.screen);
            else if (one.enabled)
                disabled.insert(one.screen);
        }
        if (done)
            done(accept);
    }

    static ScreenMode mode(int w, int h, int refresh, bool preferred = false)
    {
        ScreenMode m;
        m.size = QSize(w, h);
        m.refresh = refresh;
        m.preferred = preferred;
        return m;
    }

    // Two screens: DP-1 (1920x1080) with HDMI-1 (1280x1024) on its right.
    void addSecondScreen()
    {
        screenList = { QStringLiteral("DP-1"), QStringLiteral("HDMI-1") };
        scales.insert(QStringLiteral("HDMI-1"), 1.0);
        positions.insert(QStringLiteral("DP-1"), QPoint(0, 0));
        positions.insert(QStringLiteral("HDMI-1"), QPoint(1920, 0));
    }

    QStringList screenList;
    QHash<QString, double> scales { { QStringLiteral("DP-1"), 1.0 } };
    QHash<QString, QPoint> positions;
    QSet<QString> disabled;
    QList<ScreenMode> screenModes { mode(1920, 1080, 60000, true), mode(1920, 1080, 59940),
        mode(1920, 1080, 144000), mode(1024, 768, 75000), mode(1024, 768, 60000),
        mode(800, 600, 60000) };
    ScreenMode current = mode(1920, 1080, 60000, true);
    ScreenMode hdmiCurrent = mode(1280, 1024, 60000, true);
    QList<QPair<QString, double>> requests; // scale requests
    QStringList modeRequests;
    QList<QList<ScreenChange>> batches; // every request, as sent
    bool accept = true;
};

} // namespace

class TestDisplayProperties : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void initTestCase()
    {
        // Keep the theme tool and settings inside a temporary home.
        QVERIFY(m_home.isValid());
        qputenv("XDG_CONFIG_HOME", QFile::encodeName(m_home.filePath(QStringLiteral("config"))));
        qputenv("XDG_DATA_HOME", QFile::encodeName(m_home.filePath(QStringLiteral("data"))));
        qputenv("XDG_CACHE_HOME", QFile::encodeName(m_home.filePath(QStringLiteral("cache"))));
        qputenv("LABWC_PID", "");
    }

    void candidates()
    {
        QTemporaryDir a, b;
        for (const char *name : { "b.png", "A.bmp", "notes.txt", "c.JPG" })
            writeImage(a.filePath(QLatin1String(name)));
        writeImage(b.filePath(QStringLiteral("z.png")));
        const QStringList files = wallpaperCandidates({ a.path(), b.path(), a.path() });
        QCOMPARE(files,
            QStringList({ a.filePath(QStringLiteral("A.bmp")), a.filePath(QStringLiteral("b.png")),
                // Any case, as Windows-era files are often upper case.
                a.filePath(QStringLiteral("c.JPG")), b.filePath(QStringLiteral("z.png")) }));
        QCOMPARE(wallpaperCandidates({ a.path() }, 1).size(), 1);
        QVERIFY(wallpaperCandidates({ a.filePath(QStringLiteral("missing")) }).isEmpty());
    }

    void backgroundTab()
    {
        QTemporaryDir dir;
        const QString wall = dir.filePath(QStringLiteral("wall.png"));
        writeImage(wall);
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        settings.setWallpaperPath(wall);
        settings.setWallpaperMode(WallpaperMode::Tile);
        DisplayPropertiesDialog dialog(&settings);
        // The current wallpaper is listed and selected, after (None).
        QCOMPARE(dialog.wallpaperList()->item(0)->text(), QStringLiteral("(None)"));
        QCOMPARE(dialog.selectedWallpaper(), wall);
        QCOMPARE(dialog.selectedMode(), WallpaperMode::Tile);
        QVERIFY(!dialog.applyButton()->isEnabled());

        // The later Windows modes are offered and selected from settings too.
        for (WallpaperMode mode :
            { WallpaperMode::Stretch, WallpaperMode::Fit, WallpaperMode::Fill }) {
            settings.setWallpaperMode(mode);
            QCOMPARE(DisplayPropertiesDialog(&settings).selectedMode(), mode);
        }
        settings.setWallpaperMode(WallpaperMode::Tile);

        dialog.wallpaperList()->setCurrentRow(0); // (None)
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.apply();
        QVERIFY(settings.wallpaperPath().isEmpty());
        QVERIFY(!dialog.applyButton()->isEnabled());
    }

    void appearanceTab()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Daytona Classic"));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("ActiveTitle")), QColor(0, 0, 128));
        dialog.schemeBox()->setCurrentText(QStringLiteral("High Contrast Black"));
        QCOMPARE(
            dialog.candidateColours().value(QStringLiteral("ActiveTitle")), QColor(128, 0, 128));

        // Loading a .theme file lists and selects it.
        const QString theme = QStringLiteral(DAYTONA_TEST_DATA "/themes/Sample.theme");
        dialog.loadThemeFile(theme);
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Sample"));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("ActiveTitle")), QColor(128, 0, 0));
        const int count = dialog.schemeBox()->count();
        dialog.loadThemeFile(theme); // not twice
        QCOMPARE(dialog.schemeBox()->count(), count);
    }

    void itemEditor()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        // Only items whose colours or fonts Daytona applies, in NT's order.
        QStringList names;
        for (int i = 0; i < dialog.itemBox()->count(); ++i)
            names << dialog.itemBox()->itemText(i);
        QCOMPARE(names,
            QStringList({ QStringLiteral("3D Objects"), QStringLiteral("Active Title Bar"),
                QStringLiteral("Active Window Border"), QStringLiteral("Desktop"),
                QStringLiteral("Icon"), QStringLiteral("Inactive Title Bar"),
                QStringLiteral("Inactive Window Border"), QStringLiteral("Menu"),
                QStringLiteral("Message Box"), QStringLiteral("Selected Items"),
                QStringLiteral("ToolTip"), QStringLiteral("Window") }));

        // The Desktop has one colour; the rest is greyed out.
        dialog.selectItem(AppearanceItem::Desktop);
        QCOMPARE(dialog.colourButton()->colour(), QColor(0, 128, 128));
        QVERIFY(!dialog.colour2Button()->isEnabled());
        QVERIFY(!dialog.textColourButton()->isEnabled());
        QVERIFY(!dialog.applyButton()->isEnabled());
        dialog.colourButton()->choose(QColor(0, 0, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("Background")), QColor(0, 0, 0));
        // An edited scheme is no longer the listed one, until saved.
        QCOMPARE(dialog.schemeBox()->currentIndex(), -1);
        QVERIFY(dialog.applyButton()->isEnabled());
        QVERIFY(!dialog.deleteSchemeButton()->isEnabled());

        // NT's solid title bar stays solid when its colour changes; Color 2
        // makes it a gradient.
        dialog.selectItem(AppearanceItem::ActiveTitleBar);
        QVERIFY(dialog.colour2Button()->isEnabled());
        QVERIFY(dialog.textColourButton()->isEnabled());
        dialog.colourButton()->choose(QColor(128, 0, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("ActiveTitle")), QColor(128, 0, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("GradientActiveTitle")),
            QColor(128, 0, 0));
        dialog.colour2Button()->choose(QColor(255, 0, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("GradientActiveTitle")),
            QColor(255, 0, 0));
        dialog.colourButton()->choose(QColor(0, 128, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("GradientActiveTitle")),
            QColor(255, 0, 0));
        dialog.textColourButton()->choose(QColor(255, 255, 0));
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("TitleText")), QColor(255, 255, 0));

        // Choosing a scheme again drops the edits.
        dialog.schemeBox()->setCurrentText(QStringLiteral("Daytona Classic"));
        QCOMPARE(dialog.candidateColours(), standardColours());
    }

    void itemFonts()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        // Items without text have no font.
        dialog.selectItem(AppearanceItem::Desktop);
        QVERIFY(!dialog.fontBox()->isEnabled());
        QVERIFY(!dialog.boldButton()->isEnabled());

        // Title bars: bold 8 point sans until changed.
        dialog.selectItem(AppearanceItem::ActiveTitleBar);
        QVERIFY(dialog.fontBox()->isEnabled());
        QCOMPARE(dialog.fontSizeItemBox()->currentText(), QStringLiteral("8"));
        QVERIFY(dialog.boldButton()->isChecked());
        QVERIFY(!dialog.italicButton()->isChecked());
        QVERIFY(dialog.candidateFonts().isEmpty());

        dialog.italicButton()->setChecked(true);
        dialog.fontSizeItemBox()->setEditText(QStringLiteral("10"));
        const ItemFont caption = dialog.candidateFonts().value(QStringLiteral("CaptionFont"));
        QVERIFY(caption.italic && caption.bold);
        QCOMPARE(caption.pointSize, 10);
        QCOMPARE(dialog.schemeBox()->currentIndex(), -1);
        QVERIFY(dialog.applyButton()->isEnabled());
        // The inactive title bar shares it, as on NT.
        dialog.selectItem(AppearanceItem::InactiveTitleBar);
        QVERIFY(dialog.italicButton()->isChecked());
        QCOMPARE(dialog.fontSizeItemBox()->currentText(), QStringLiteral("10"));

        // Font-only items.
        dialog.selectItem(AppearanceItem::MessageBox);
        QVERIFY(dialog.fontBox()->isEnabled());
        QVERIFY(!dialog.colourButton()->isEnabled());
        QVERIFY(!dialog.boldButton()->isChecked());
        dialog.boldButton()->setChecked(true);
        QVERIFY(dialog.candidateFonts().value(QStringLiteral("MessageFont")).bold);
        // Back to the default: no font of its own.
        dialog.boldButton()->setChecked(false);
        QVERIFY(!dialog.candidateFonts().contains(QStringLiteral("MessageFont")));

        // Saved with the scheme, and read back when it is chosen.
        dialog.setSchemeNamePrompt([] { return QStringLiteral("Fonts"); });
        dialog.saveSchemeButton()->click();
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Fonts"));
        dialog.schemeBox()->setCurrentText(QStringLiteral("Daytona Classic"));
        QVERIFY(dialog.candidateFonts().isEmpty());
        dialog.schemeBox()->setCurrentText(QStringLiteral("Fonts"));
        QCOMPARE(dialog.candidateFonts().value(QStringLiteral("CaptionFont")), caption);
        QFile::remove(dialog.schemeBox()->currentData().toString());
    }

    void threeDObjectsShades()
    {
        // NT's grey gives NT's highlight and shadow.
        SchemeColours colours = standardColours();
        setItemColour(colours, QStringLiteral("ButtonFace"), QColor(192, 192, 192));
        QCOMPARE(colours.value(QStringLiteral("ButtonHilight")), QColor(255, 255, 255));
        QCOMPARE(colours.value(QStringLiteral("ButtonShadow")), QColor(128, 128, 128));
        QCOMPARE(colours.value(QStringLiteral("ButtonLight")), QColor(192, 192, 192));
        // Another colour: lighter and darker shades of it.
        setItemColour(colours, QStringLiteral("ButtonFace"), QColor(0, 96, 96));
        QVERIFY(colours.value(QStringLiteral("ButtonHilight")).value() > 96);
        QVERIFY(colours.value(QStringLiteral("ButtonShadow")).value() < 96);
        QCOMPARE(colours.value(QStringLiteral("ButtonDkShadow")), QColor(0, 0, 0));
        // Other keys change alone.
        setItemColour(colours, QStringLiteral("Menu"), QColor(1, 2, 3));
        QCOMPARE(colours.value(QStringLiteral("Menu")), QColor(1, 2, 3));
        QCOMPARE(colours.value(QStringLiteral("ButtonFace")), QColor(0, 96, 96));
    }

    void previewClickSelectsItem_data()
    {
        QTest::addColumn<QPoint>("pos");
        QTest::addColumn<int>("item");
        QTest::newRow("desktop") << QPoint(300, 15) << int(AppearanceItem::Desktop);
        QTest::newRow("inactive title") << QPoint(40, 20) << int(AppearanceItem::InactiveTitleBar);
        QTest::newRow("inactive border")
            << QPoint(11, 30) << int(AppearanceItem::InactiveWindowBorder);
        QTest::newRow("active title") << QPoint(60, 42) << int(AppearanceItem::ActiveTitleBar);
        QTest::newRow("active border")
            << QPoint(21, 100) << int(AppearanceItem::ActiveWindowBorder);
        QTest::newRow("menu") << QPoint(30, 60) << int(AppearanceItem::Menu);
        QTest::newRow("window") << QPoint(40, 100) << int(AppearanceItem::Window);
        QTest::newRow("message box") << QPoint(140, 150) << int(AppearanceItem::ThreeDObjects);
        QTest::newRow("message text") << QPoint(160, 124) << int(AppearanceItem::MessageBox);
    }

    void previewClickSelectsItem()
    {
        QFETCH(QPoint, pos);
        QFETCH(int, item);
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        AppearancePreview *preview = dialog.appearancePreview();
        preview->resize(preview->sizeHint());
        preview->grab(); // lays out what it draws
        QTest::mouseClick(preview, Qt::LeftButton, {}, pos);
        QCOMPARE(dialog.itemBox()->currentData().toInt(), item);
    }

    void previewSelectedMenuItem()
    {
        AppearancePreview preview;
        preview.resize(preview.sizeHint());
        preview.grab();
        // The menu bar's Selected item, right of Normal and Disabled.
        bool found = false;
        for (int x = 30; x < 250 && !found; ++x)
            found = preview.itemAt(QPoint(x, 60)) == AppearanceItem::SelectedItems;
        QVERIFY(found);
        // Application Background is no item.
        QVERIFY(!preview.itemAt(QPoint(16, 50)).has_value());
        QCOMPARE(preview.itemAt(QPoint(12, 50)), AppearanceItem::InactiveWindowBorder);
    }

    void previewTitleBarsFitTheirFont()
    {
        // The active window's title bar starts 34 pixels down; at the
        // default font it is 16 pixels tall.
        AppearancePreview preview;
        preview.resize(preview.sizeHint());
        preview.grab();
        QCOMPARE(preview.itemAt(QPoint(60, 49)), AppearanceItem::ActiveTitleBar);
        QVERIFY(preview.itemAt(QPoint(60, 50)) != AppearanceItem::ActiveTitleBar);

        // A larger title font makes taller bars, and larger caption buttons
        // (#95).
        ItemFont large;
        large.family = preview.font().family();
        large.pointSize = 16;
        large.bold = true;
        large.italic = true;
        preview.setFonts({ { QStringLiteral("CaptionFont"), large } });
        preview.grab();
        const int height = QFontMetrics(large.font()).height() + 2;
        QVERIFY(height > 16);
        QCOMPARE(preview.itemAt(QPoint(60, 34 + height - 1)), AppearanceItem::ActiveTitleBar);
        QVERIFY(preview.itemAt(QPoint(60, 34 + height)) != AppearanceItem::ActiveTitleBar);
        // The active window is 250 wide from x 20: its bar ends at 265, and
        // its buttons fill the bar's height less 2 pixels each side.
        QCOMPARE(preview.itemAt(QPoint(262, 34 + height - 3)), AppearanceItem::ThreeDObjects);
        QCOMPARE(preview.itemAt(QPoint(262, 34 + height - 2)), AppearanceItem::ActiveTitleBar);
    }

    void saveAndDeleteSchemes()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        QStringList asked;
        bool answer = true;
        dialog.setConfirmation([&](const QString &question) {
            asked << question;
            return answer;
        });
        // Built-in schemes cannot be deleted.
        QVERIFY(!dialog.deleteSchemeButton()->isEnabled());

        dialog.selectItem(AppearanceItem::Desktop);
        dialog.colourButton()->choose(QColor(1, 2, 3));
        dialog.setSchemeNamePrompt([] { return QStringLiteral("  My Scheme "); });
        dialog.saveSchemeButton()->click();
        const QString file
            = QDir(userSchemeDirectory()).filePath(QStringLiteral("My Scheme.theme"));
        QVERIFY(QFile::exists(file));
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("My Scheme"));
        QVERIFY(dialog.deleteSchemeButton()->isEnabled());
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("Background")), QColor(1, 2, 3));
        QVERIFY(asked.isEmpty());

        // Listed after the built-in schemes when the dialog opens again.
        {
            DisplayPropertiesDialog again(&settings);
            const int index = again.schemeBox()->findText(QStringLiteral("My Scheme"));
            QCOMPARE(index, builtInSchemeNames().size());
            again.schemeBox()->setCurrentIndex(index);
            QCOMPARE(again.candidateColours().value(QStringLiteral("Background")), QColor(1, 2, 3));
        }

        // Saving over it asks first.
        dialog.colourButton()->choose(QColor(4, 5, 6));
        answer = false;
        QVERIFY(!dialog.saveScheme(QStringLiteral("My Scheme")));
        QCOMPARE(asked.size(), 1);
        QCOMPARE(readThemeFile(file)->colours.value(QStringLiteral("Background")), QColor(1, 2, 3));
        answer = true;
        QVERIFY(dialog.saveScheme(QStringLiteral("My Scheme")));
        QCOMPARE(readThemeFile(file)->colours.value(QStringLiteral("Background")), QColor(4, 5, 6));
        QCOMPARE(dialog.schemeBox()->findText(QStringLiteral("My Scheme")),
            dialog.schemeBox()->currentIndex());

        // Names that would leave the folder, or replace a built-in scheme, are refused.
        QTimer::singleShot(0, this, &TestDisplayProperties::closeMessageBoxes);
        QVERIFY(!dialog.saveScheme(QStringLiteral("../Escape")));
        QTimer::singleShot(0, this, &TestDisplayProperties::closeMessageBoxes);
        QVERIFY(!dialog.saveScheme(QStringLiteral("daytona classic")));
        QTimer::singleShot(0, this, &TestDisplayProperties::closeMessageBoxes);
        QVERIFY(!dialog.saveScheme(QStringLiteral(".hidden")));
        QCOMPARE(QDir(userSchemeDirectory()).entryList(QDir::Files),
            QStringList({ QStringLiteral("My Scheme.theme") }));

        // Delete asks, then removes the file; the colours stay.
        answer = false;
        dialog.deleteSchemeButton()->click();
        QVERIFY(QFile::exists(file));
        answer = true;
        dialog.deleteSchemeButton()->click();
        QVERIFY(!QFile::exists(file));
        QCOMPARE(dialog.schemeBox()->findText(QStringLiteral("My Scheme")), -1);
        QCOMPARE(dialog.schemeBox()->currentIndex(), -1);
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("Background")), QColor(4, 5, 6));
    }

    void labwcRc()
    {
        const QByteArray rc = "<labwc_config>\n  <core/>\n</labwc_config>\n";
        QCOMPARE(labwcRcXml(rc, true), rc);
        const QByteArray outline = labwcRcXml(rc, false);
        QVERIFY(outline.contains("<resize>\n    <drawContents>no</drawContents>\n  </resize>"));
        QVERIFY(outline.indexOf("drawContents") < outline.indexOf("</labwc_config>"));
        // Never added twice, and taken out again exactly.
        QCOMPARE(labwcRcXml(outline, false), outline);
        QCOMPARE(labwcRcXml(outline, true), rc);
        // Not a labwc configuration: left alone.
        QCOMPARE(labwcRcXml("junk", false), QByteArray("junk"));

        // The scheme's title bar and menu fonts, after the shipped ones.
        SchemeFonts fonts;
        QCOMPARE(labwcRcWithFonts(rc, fonts), rc);
        fonts.insert(QStringLiteral("CaptionFont"), { QStringLiteral("A&B"), 10, true, true });
        fonts.insert(QStringLiteral("IconFont"), { QStringLiteral("Serif"), 9, false, false });
        const QByteArray withFonts = labwcRcWithFonts(rc, fonts);
        QVERIFY(withFonts.contains("<font place=\"ActiveWindow\">\n      <name>A&amp;B</name>\n"
                                   "      <size>10</size>\n      <slant>italic</slant>\n"
                                   "      <weight>bold</weight>"));
        QVERIFY(withFonts.contains("<font place=\"InactiveWindow\">"));
        QVERIFY(!withFonts.contains("MenuItem"));
        QVERIFY(withFonts.endsWith("</theme>\n  <!-- Display Properties, Appearance fonts: end "
                                   "-->\n</labwc_config>\n"));
        QCOMPARE(labwcRcWithFonts(withFonts, fonts), withFonts);
        QCOMPARE(labwcRcWithFonts(withFonts, {}), rc);
    }

    void plusTab()
    {
        QTemporaryDir dir;
        // daytona-session's labwc directory, with rc.xml linked in.
        const QString installed = dir.filePath(QStringLiteral("installed-rc.xml"));
        {
            QFile file(installed);
            QVERIFY(file.open(QIODevice::WriteOnly));
            file.write("<labwc_config>\n</labwc_config>\n");
        }
        const QString config = dir.filePath(QStringLiteral("labwc"));
        QVERIFY(QDir().mkpath(config));
        QVERIFY(QFile::link(installed, config + QStringLiteral("/rc.xml")));
        qputenv("DAYTONA_LABWC_CONFIG", QFile::encodeName(config));

        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        int notices = 0;
        dialog.setLogOnNotice([&notices] { ++notices; });
        QVERIFY(!dialog.largeIconsBox()->isChecked());
        QVERIFY(dialog.dragFullWindowsBox()->isChecked());
        QVERIFY(dialog.fontSmoothingBox()->isChecked());
        QVERIFY(!dialog.applyButton()->isEnabled());

        dialog.largeIconsBox()->setChecked(true);
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.dragFullWindowsBox()->setChecked(false);
        dialog.fontSmoothingBox()->setChecked(false);
        dialog.apply();
        QVERIFY(settings.largeIcons());
        QVERIFY(!settings.dragFullWindows());
        // labwc's rc.xml is now a file of the session's own; the installed
        // one is untouched.
        const QString rc = config + QStringLiteral("/rc.xml");
        QVERIFY(!QFileInfo(rc).isSymLink());
        QFile rcFile(rc);
        QVERIFY(rcFile.open(QIODevice::ReadOnly));
        QVERIFY(rcFile.readAll().contains("<drawContents>no</drawContents>"));
        QFile original(installed);
        QVERIFY(original.open(QIODevice::ReadOnly));
        QVERIFY(!original.readAll().contains("drawContents"));
        // Font smoothing: a fontconfig file for the next log on, and a notice.
        QFile fonts(fontconfigFilePath());
        QVERIFY(fonts.open(QIODevice::ReadOnly));
        QVERIFY(fonts.readAll().contains(
            "<edit name=\"antialias\" mode=\"assign\"><bool>false</bool>"));
        fonts.close();
        QCOMPARE(notices, 1);

        // Shown as applied when the dialog opens again.
        DisplayPropertiesDialog again(&settings);
        again.setLogOnNotice([&notices] { ++notices; });
        QVERIFY(again.largeIconsBox()->isChecked());
        QVERIFY(!again.dragFullWindowsBox()->isChecked());
        QVERIFY(!again.fontSmoothingBox()->isChecked());
        // Applying something else changes neither file.
        again.apply();
        QCOMPARE(notices, 1);

        // And back.
        again.dragFullWindowsBox()->setChecked(true);
        again.fontSmoothingBox()->setChecked(true);
        again.apply();
        QVERIFY(!QFile::exists(fontconfigFilePath()));
        QCOMPARE(notices, 2);
        QVERIFY(rcFile.seek(0));
        rcFile.close();
        QVERIFY(rcFile.open(QIODevice::ReadOnly));
        QVERIFY(!rcFile.readAll().contains("drawContents"));
        qunsetenv("DAYTONA_LABWC_CONFIG");
    }

    void systemLogoSetting()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        QVERIFY(dialog.systemLogoBox()->isChecked());
        QVERIFY(!dialog.applyButton()->isEnabled());
        dialog.systemLogoBox()->setChecked(false);
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.apply();
        QCOMPARE(settings.systemStartLogo(), false);
        dialog.prepare();
        QVERIFY(!dialog.systemLogoBox()->isChecked());
    }

    void screenSaverTab()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        DisplayPropertiesDialog dialog(&settings);
        QCOMPARE(dialog.screenSaverBox()->currentText(), QStringLiteral("Blank Screen"));
        QCOMPARE(dialog.screenSaverWaitBox()->value(), 15);
        QVERIFY(!dialog.screenSaverPasswordBox()->isChecked());
        QVERIFY(dialog.screenSaverPreviewButton()->isEnabled());

        dialog.screenSaverWaitBox()->setValue(3);
        dialog.screenSaverPasswordBox()->setChecked(true);
        QVERIFY(dialog.applyButton()->isEnabled());
        QSignalSpy preview(&dialog, &DisplayPropertiesDialog::screenSaverPreviewRequested);
        dialog.screenSaverPreviewButton()->click();
        QCOMPARE(preview.count(), 1);
        dialog.apply();
        QCOMPARE(settings.screenSaverWait(), 3);
        QCOMPARE(settings.screenSaverPassword(), true);
        QCOMPARE(settings.screenSaver(), ScreenSaver::Blank);

        // (None): nothing to preview, protect or wait for.
        dialog.screenSaverBox()->setCurrentIndex(0);
        QVERIFY(!dialog.screenSaverPreviewButton()->isEnabled());
        QVERIFY(!dialog.screenSaverPasswordBox()->isEnabled());
        QVERIFY(!dialog.screenSaverWaitBox()->isEnabled());
        dialog.apply();
        QCOMPARE(settings.screenSaver(), ScreenSaver::None);
        dialog.prepare();
        QCOMPARE(dialog.screenSaverBox()->currentText(), QStringLiteral("(None)"));
        QCOMPARE(dialog.screenSaverWaitBox()->value(), 3);
    }

    void fontSizeChoices()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.prepare();
        QVERIFY(dialog.fontSizeBox()->isEnabled());
        QCOMPARE(dialog.fontSizeBox()->count(), 2);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Small Fonts"));
        QCOMPARE(dialog.selectedScale(), 1.0);
        QVERIFY(!dialog.applyButton()->isEnabled());

        // Large Fonts is 150% (NT's 125% is a custom size).
        dialog.selectScale(1.5);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Large Fonts"));
        QVERIFY(dialog.applyButton()->isEnabled());
        // A custom size gets one entry of its own, reused for the next one.
        dialog.selectScale(1.25);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Other (125%)"));
        dialog.selectScale(2.0);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Other (200%)"));
        QCOMPARE(dialog.fontSizeBox()->count(), 3);
        QCOMPARE(dialog.selectedScale(), 2.0);

        // Opening the dialog again shows the screen's actual scale.
        scaler.scales.insert(QStringLiteral("DP-1"), 1.75);
        dialog.prepare();
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Other (175%)"));
        QVERIFY(!dialog.applyButton()->isEnabled());
    }

    void fontSizeKeptWhenConfirmed()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        int asked = 0;
        dialog.setScaleConfirmation([&asked](const std::function<void(bool)> &done) {
            ++asked;
            done(true);
        });
        dialog.prepare();

        dialog.selectScale(1.25);
        dialog.apply();
        QCOMPARE(scaler.requests.size(), 1);
        QCOMPARE(scaler.requests.first(), qMakePair(QStringLiteral("DP-1"), 1.25));
        QCOMPARE(asked, 1);
        // Saved for that monitor, not for the connector.
        QCOMPARE(settings.outputScale(QStringLiteral("Maker Model DP-1")), 1.25);
        QCOMPARE(settings.outputScale(QStringLiteral("DP-1")), 0.0);
        QVERIFY(!dialog.applyButton()->isEnabled());

        // Applying again without a change asks nothing.
        dialog.apply();
        QCOMPARE(scaler.requests.size(), 1);
    }

    void fontSizeRevertsWhenNotConfirmed()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.setScaleConfirmation([](const std::function<void(bool)> &done) { done(false); });
        dialog.prepare();

        dialog.selectScale(2.0);
        dialog.apply();
        // Set, then set back.
        QCOMPARE(scaler.requests.size(), 2);
        QCOMPARE(scaler.requests.at(0).second, 2.0);
        QCOMPARE(scaler.requests.at(1).second, 1.0);
        QCOMPARE(scaler.scale(QStringLiteral("DP-1")), 1.0);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Small Fonts"));
        QCOMPARE(settings.outputScale(QStringLiteral("Maker Model DP-1")), 0.0);
        QVERIFY(!dialog.applyButton()->isEnabled());
    }

    void fontSizeRefusedByCompositor()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        scaler.accept = false;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        bool asked = false;
        dialog.setScaleConfirmation([&asked](const std::function<void(bool)> &done) {
            asked = true;
            done(true);
        });
        dialog.prepare();

        dialog.selectScale(1.25);
        dialog.apply();
        QCOMPARE(scaler.requests.size(), 1);
        QVERIFY(!asked);
        QCOMPARE(dialog.fontSizeBox()->currentText(), QStringLiteral("Small Fonts"));
        QCOMPARE(settings.outputScale(QStringLiteral("Maker Model DP-1")), 0.0);
        // The warning is not modal; close it.
        const auto boxes = dialog.findChildren<QMessageBox *>();
        QCOMPARE(boxes.size(), 1);
        QCOMPARE(
            boxes.first()->text(), QStringLiteral("The display settings could not be changed."));
        boxes.first()->close();
    }

    void fontSizeUnavailableWithoutCompositorSupport()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("UNKNOWN-1")); // not reported
        dialog.prepare();
        QVERIFY(!dialog.fontSizeBox()->isEnabled());
        QVERIFY(!dialog.customFontSizeButton()->isEnabled());
        QVERIFY(!dialog.desktopAreaSlider()->isEnabled());
        QVERIFY(!dialog.refreshBox()->isEnabled());
        QCOMPARE(dialog.desktopAreaLabel()->text(), QStringLiteral("Not available"));

        DisplayPropertiesDialog noScaler(&settings);
        QVERIFY(!noScaler.fontSizeBox()->isEnabled());
        noScaler.selectScale(1.25);
        noScaler.apply(); // nothing to apply it with; must not crash
    }

    void desktopArea()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.prepare();
        // Less to more, one notch per size; the current one selected.
        QVERIFY(dialog.desktopAreaSlider()->isEnabled());
        QCOMPARE(dialog.desktopAreaSlider()->maximum(), 2);
        QCOMPARE(dialog.desktopAreaSlider()->value(), 2);
        QCOMPARE(dialog.desktopAreaLabel()->text(), QStringLiteral("1920 by 1080 pixels"));
        // 59.94 and 60 Hz would both read "60", so they keep their decimals.
        QStringList rates;
        for (int i = 0; i < dialog.refreshBox()->count(); ++i)
            rates << dialog.refreshBox()->itemText(i);
        QCOMPARE(rates,
            QStringList({ QStringLiteral("59.94 Hertz"), QStringLiteral("60.00 Hertz"),
                QStringLiteral("144 Hertz") }));
        QCOMPARE(dialog.refreshBox()->currentText(), QStringLiteral("60.00 Hertz"));
        QVERIFY(!dialog.applyButton()->isEnabled());

        // A smaller size: its own rates, keeping 60 Hz.
        dialog.desktopAreaSlider()->setValue(1);
        QCOMPARE(dialog.desktopAreaLabel()->text(), QStringLiteral("1024 by 768 pixels"));
        QCOMPARE(dialog.refreshBox()->count(), 2);
        QCOMPARE(dialog.refreshBox()->currentText(), QStringLiteral("60 Hertz"));
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.desktopAreaSlider()->setValue(0);
        QCOMPARE(modeKey(dialog.selectedScreenMode()), QStringLiteral("800x600@60000"));
        // Back up: the size's preferred mode wins over a rate it lacks.
        dialog.refreshBox()->setCurrentIndex(0);
        dialog.desktopAreaSlider()->setValue(2);
        QCOMPARE(modeKey(dialog.selectedScreenMode()), QStringLiteral("1920x1080@60000"));
    }

    void modeKeptWhenConfirmed()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        int asked = 0;
        dialog.setScaleConfirmation([&asked](const std::function<void(bool)> &done) {
            ++asked;
            done(true);
        });
        dialog.prepare();

        // Mode and font size together: one change, one question.
        dialog.desktopAreaSlider()->setValue(1);
        dialog.refreshBox()->setCurrentIndex(dialog.refreshBox()->findData(75000));
        dialog.selectScale(1.5);
        dialog.apply();
        QCOMPARE(scaler.modeRequests, QStringList({ QStringLiteral("1024x768@75000") }));
        QCOMPARE(scaler.requests.size(), 1);
        QCOMPARE(asked, 1);
        QCOMPARE(modeKey(settings.outputMode(QStringLiteral("Maker Model DP-1"))),
            QStringLiteral("1024x768@75000"));
        QCOMPARE(settings.outputScale(QStringLiteral("Maker Model DP-1")), 1.5);

        // Only what changed is sent and saved.
        dialog.refreshBox()->setCurrentIndex(dialog.refreshBox()->findData(60000));
        dialog.apply();
        QCOMPARE(scaler.modeRequests.size(), 2);
        QCOMPARE(scaler.requests.size(), 1);
        QCOMPARE(modeKey(settings.outputMode(QStringLiteral("Maker Model DP-1"))),
            QStringLiteral("1024x768@60000"));
    }

    void modeRevertsWhenNotConfirmed()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.setScaleConfirmation([](const std::function<void(bool)> &done) { done(false); });
        dialog.prepare();

        dialog.desktopAreaSlider()->setValue(0);
        dialog.apply();
        QCOMPARE(scaler.modeRequests,
            QStringList({ QStringLiteral("800x600@60000"), QStringLiteral("1920x1080@60000") }));
        QCOMPARE(scaler.requests.size(), 0); // the font size was not touched
        QCOMPARE(modeKey(scaler.current), QStringLiteral("1920x1080@60000"));
        QCOMPARE(dialog.desktopAreaLabel()->text(), QStringLiteral("1920 by 1080 pixels"));
        QVERIFY(!settings.outputMode(QStringLiteral("Maker Model DP-1")).isValid());
        QVERIFY(!dialog.applyButton()->isEnabled());
    }

    void snapMonitorEdgeToEdge()
    {
        const QRect main(0, 0, 1920, 1080);
        // Dropped a little away from the right edge: touches it, tops lined up.
        QCOMPARE(snapMonitor(QRect(1950, 20, 1280, 1024), { main }, 40), QPoint(1920, 0));
        // Further down, it keeps its height but shares part of the edge.
        QCOMPARE(snapMonitor(QRect(1950, 300, 1280, 1024), { main }, 40), QPoint(1920, 300));
        // Bottoms line up when close.
        QCOMPARE(snapMonitor(QRect(1950, 70, 1280, 1024), { main }, 40), QPoint(1920, 56));
        // Dropped on top of it, towards the left: goes to its left.
        QCOMPARE(snapMonitor(QRect(-900, 0, 1280, 1024), { main }, 40), QPoint(-1280, 0));
        // Below it, left edges lined up.
        QCOMPARE(snapMonitor(QRect(10, 1500, 1280, 1024), { main }, 40), QPoint(0, 1080));
        // Far below and to the side: still kept touching, sharing an edge.
        const QPoint far = snapMonitor(QRect(5000, 5000, 1280, 1024), { main }, 40);
        const QRect placed(far, QSize(1280, 1024));
        QVERIFY(!placed.intersects(main));
        QVERIFY(placed.adjusted(-1, -1, 1, 1).intersects(main));
        // Never on top of another.
        const QRect right(1920, 0, 1280, 1024);
        const QPoint third = snapMonitor(QRect(1900, 10, 800, 600), { main, right }, 40);
        QVERIFY(!QRect(third, QSize(800, 600)).intersects(main));
        QVERIFY(!QRect(third, QSize(800, 600)).intersects(right));
        // Nothing to touch: stays put.
        QCOMPARE(snapMonitor(QRect(30, 40, 800, 600), {}, 40), QPoint(30, 40));
    }

    void resizeAndNormaliseMonitors()
    {
        const QList<QRect> row
            = { QRect(0, 0, 1920, 1080), QRect(1920, 0, 1280, 1024), QRect(3200, 0, 800, 600) };
        // The first gets smaller: the others follow its right edge.
        const QList<QRect> smaller = resizeMonitor(row, 0, QSize(1024, 768));
        QCOMPARE(smaller.at(0), QRect(0, 0, 1024, 768));
        QCOMPARE(smaller.at(1).topLeft(), QPoint(1024, 0));
        QCOMPARE(smaller.at(2).topLeft(), QPoint(2304, 0));
        // Stacked: the lower one follows the bottom edge.
        const QList<QRect> stacked = resizeMonitor(
            { QRect(0, 0, 1920, 1080), QRect(0, 1080, 1280, 1024) }, 0, QSize(1920, 1200));
        QCOMPARE(stacked.at(1).topLeft(), QPoint(0, 1200));
        // Normalised: the top left at 0,0.
        const QList<QRect> moved
            = normaliseMonitors({ QRect(0, 0, 1920, 1080), QRect(-1280, 56, 1280, 1024) });
        QCOMPARE(moved.at(0).topLeft(), QPoint(1280, 0));
        QCOMPARE(moved.at(1).topLeft(), QPoint(0, 56));
    }

    void monitorDiagramDrag()
    {
        MonitorArrangement arrangement;
        arrangement.resize(360, 140);
        arrangement.setMonitors({ { QStringLiteral("1"), QRect(0, 0, 1920, 1080), true },
            { QStringLiteral("2"), QRect(1920, 0, 1280, 1024), true },
            { QStringLiteral("3"), QRect(0, 0, 1024, 768), false } });
        QSignalSpy selected(&arrangement, &MonitorArrangement::selectedChanged);
        QSignalSpy moved(&arrangement, &MonitorArrangement::monitorMoved);
        // Drawn side by side, to scale; the switched-off one below them.
        const QRect one = arrangement.monitorRect(0);
        const QRect two = arrangement.monitorRect(1);
        QVERIFY(one.right() < two.left());
        QVERIFY(one.width() > two.width());
        QVERIFY(arrangement.monitorRect(2).top() > one.bottom());

        // A click selects without moving.
        QTest::mouseClick(&arrangement, Qt::LeftButton, {}, two.center());
        QCOMPARE(arrangement.selected(), 1);
        QCOMPARE(selected.size(), 1);
        QCOMPARE(moved.size(), 0);

        // Dragged over to the left of the first: it lands edge to edge there.
        const QPoint start = two.center();
        const QPoint end(one.left() - two.width() / 2 + 4, two.center().y() + 2);
        QTest::mousePress(&arrangement, Qt::LeftButton, {}, start);
        QTest::mouseMove(&arrangement, (start + end) / 2);
        QTest::mouseMove(&arrangement, end);
        QTest::mouseRelease(&arrangement, Qt::LeftButton, {}, end);
        QCOMPARE(moved.size(), 1);
        QCOMPARE(moved.first().at(0).toInt(), 1);
        QCOMPARE(moved.first().at(1).toPoint(), QPoint(-1280, 0));

        // A switched-off monitor can be selected but not dragged.
        const QRect three = arrangement.monitorRect(2);
        QTest::mousePress(&arrangement, Qt::LeftButton, {}, three.center());
        QTest::mouseMove(&arrangement, three.center() + QPoint(40, -60));
        QTest::mouseRelease(&arrangement, Qt::LeftButton, {}, three.center() + QPoint(40, -60));
        QCOMPARE(arrangement.selected(), 2);
        QCOMPARE(moved.size(), 1);
    }

    void oneScreenHasNoArrangement()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.prepare();
        // NT's own Settings tab.
        QVERIFY(dialog.monitorArrangement()->isHidden()
            || dialog.monitorArrangement()->parentWidget()->isHidden());
        QVERIFY(dialog.primaryBox()->isHidden());
        QVERIFY(dialog.extendBox()->isHidden());
        // The controls start at the top of the page, not below the space
        // the diagram would take (#96).
        QWidget *area = dialog.desktopAreaSlider()->parentWidget();
        QWidget *page = area->parentWidget();
        page->resize(400, 400);
        page->layout()->activate();
        QVERIFY2(area->y() < 20, qPrintable(QString::number(area->y())));
    }

    void twoScreensArrangement()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        scaler.addSecondScreen();
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        int asked = 0;
        dialog.setScaleConfirmation([&asked](const std::function<void(bool)> &done) {
            ++asked;
            done(true);
        });
        dialog.prepare();

        QVERIFY(!dialog.monitorArrangement()->parentWidget()->isHidden());
        QVERIFY(!dialog.primaryBox()->isHidden());
        QCOMPARE(dialog.displayBox()->count(), 2);
        QCOMPARE(dialog.displayBox()->itemText(0), QStringLiteral("1. Maker Model (DP-1)"));
        QCOMPARE(dialog.displayBox()->itemText(1), QStringLiteral("2. Maker Model (HDMI-1)"));
        const QList<MonitorArrangement::Monitor> drawn = dialog.monitorArrangement()->monitors();
        QCOMPARE(drawn.size(), 2);
        QCOMPARE(drawn.at(0).geometry, QRect(0, 0, 1920, 1080));
        QCOMPARE(drawn.at(1).geometry, QRect(1920, 0, 1280, 1024));
        // The first is primary (the test has no screen of either name), so it
        // stays extended.
        QCOMPARE(dialog.displayBox()->currentIndex(), 0);
        QVERIFY(dialog.primaryBox()->isChecked());
        QVERIFY(!dialog.primaryBox()->isEnabled());
        QVERIFY(dialog.extendBox()->isChecked());
        QVERIFY(!dialog.extendBox()->isEnabled());

        // Choosing the second shows its own settings.
        dialog.displayBox()->setCurrentIndex(1);
        QCOMPARE(dialog.monitorArrangement()->selected(), 1);
        QCOMPARE(dialog.desktopAreaLabel()->text(), QStringLiteral("1280 by 1024 pixels"));
        QVERIFY(!dialog.primaryBox()->isChecked());
        QVERIFY(dialog.primaryBox()->isEnabled());
        QVERIFY(dialog.extendBox()->isEnabled());
        QVERIFY(!dialog.applyButton()->isEnabled());

        // Dragged to the left of the first: both move, so the desktop starts
        // at 0,0, and are saved once kept.
        Q_EMIT dialog.monitorArrangement()->monitorMoved(1, QPoint(-1280, 0));
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.apply();
        QCOMPARE(asked, 1);
        QCOMPARE(scaler.batches.size(), 1);
        QCOMPARE(scaler.positions.value(QStringLiteral("HDMI-1")), QPoint(0, 0));
        QCOMPARE(scaler.positions.value(QStringLiteral("DP-1")), QPoint(1280, 0));
        QCOMPARE(settings.outputPosition(QStringLiteral("Maker Model HDMI-1")), QPoint(0, 0));
        QCOMPARE(settings.outputPosition(QStringLiteral("Maker Model DP-1")), QPoint(1280, 0));
        QVERIFY(scaler.modeRequests.isEmpty());
        QVERIFY(scaler.requests.isEmpty());

        // A smaller Desktop Area on the left one (HDMI-1, still selected)
        // pulls the right one along.
        dialog.desktopAreaSlider()->setValue(0);
        QCOMPARE(dialog.monitorArrangement()->monitors().at(1).geometry, QRect(0, 0, 1024, 768));
        QCOMPARE(dialog.monitorArrangement()->monitors().at(0).geometry.topLeft(), QPoint(1024, 0));
    }

    void arrangementRevertsWhenNotConfirmed()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        scaler.addSecondScreen();
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        dialog.setScaleConfirmation([](const std::function<void(bool)> &done) { done(false); });
        dialog.prepare();

        Q_EMIT dialog.monitorArrangement()->monitorMoved(1, QPoint(0, 1080));
        dialog.apply();
        QCOMPARE(scaler.batches.size(), 2);
        QCOMPARE(scaler.positions.value(QStringLiteral("HDMI-1")), QPoint(1920, 0));
        QCOMPARE(scaler.positions.value(QStringLiteral("DP-1")), QPoint(0, 0));
        QCOMPARE(dialog.monitorArrangement()->monitors().at(1).geometry.topLeft(), QPoint(1920, 0));
        QVERIFY(!settings.outputPosition(QStringLiteral("Maker Model HDMI-1")));
        QVERIFY(!dialog.applyButton()->isEnabled());
    }

    void extendTurnsScreenOff()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        scaler.addSecondScreen();
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("HDMI-1"));
        dialog.setScaleConfirmation([](const std::function<void(bool)> &done) { done(true); });
        dialog.prepare();
        QCOMPARE(dialog.displayBox()->currentIndex(), 1);

        dialog.extendBox()->setChecked(false);
        // Its settings cannot be changed while it is off.
        QVERIFY(!dialog.desktopAreaSlider()->isEnabled());
        QVERIFY(!dialog.fontSizeBox()->isEnabled());
        QVERIFY(!dialog.primaryBox()->isEnabled());
        QVERIFY(!dialog.monitorArrangement()->monitors().at(1).enabled);
        dialog.apply();
        QCOMPARE(scaler.batches.size(), 1);
        QCOMPARE(scaler.batches.first().size(), 1);
        QCOMPARE(scaler.batches.first().first().screen, QStringLiteral("HDMI-1"));
        QCOMPARE(scaler.batches.first().first().enabled, std::optional<bool>(false));
        QVERIFY(scaler.disabled.contains(QStringLiteral("HDMI-1")));
        QVERIFY(!settings.outputEnabled(QStringLiteral("Maker Model HDMI-1")));
        QVERIFY(settings.outputEnabled(QStringLiteral("Maker Model DP-1")));

        // Back on: beside the desktop, in its preferred mode.
        dialog.prepare();
        dialog.displayBox()->setCurrentIndex(1);
        QVERIFY(!dialog.extendBox()->isChecked());
        dialog.extendBox()->setChecked(true);
        QVERIFY(dialog.desktopAreaSlider()->isEnabled());
        dialog.apply();
        const ScreenChange on = scaler.batches.last().last();
        QCOMPARE(on.screen, QStringLiteral("HDMI-1"));
        QCOMPARE(on.enabled, std::optional<bool>(true));
        QCOMPARE(modeKey(on.mode), QStringLiteral("1280x1024@60000"));
        QCOMPARE(on.position, std::optional<QPoint>(QPoint(1920, 0)));
        QVERIFY(settings.outputEnabled(QStringLiteral("Maker Model HDMI-1")));
    }

    void primaryMonitor()
    {
        QTemporaryDir dir;
        Settings settings(dir.filePath(QStringLiteral("daytona.ini")));
        FakeScaler scaler;
        scaler.addSecondScreen();
        DisplayPropertiesDialog dialog(&settings);
        dialog.setScreenSettings(&scaler);
        dialog.setScreenName(QStringLiteral("DP-1"));
        int asked = 0;
        dialog.setScaleConfirmation([&asked](const std::function<void(bool)> &done) {
            ++asked;
            done(true);
        });
        dialog.prepare();

        dialog.displayBox()->setCurrentIndex(1);
        dialog.primaryBox()->setChecked(true);
        // Now primary: it cannot be unticked or switched off.
        QVERIFY(!dialog.primaryBox()->isEnabled());
        QVERIFY(!dialog.extendBox()->isEnabled());
        QVERIFY(dialog.applyButton()->isEnabled());
        dialog.apply();
        QCOMPARE(settings.primaryOutput(), QStringLiteral("Maker Model HDMI-1"));
        // Nothing for the compositor to do, so nothing to confirm.
        QCOMPARE(scaler.batches.size(), 0);
        QCOMPARE(asked, 0);
        // The other one can now be switched off.
        dialog.displayBox()->setCurrentIndex(0);
        QVERIFY(!dialog.primaryBox()->isChecked());
        QVERIFY(dialog.extendBox()->isEnabled());

        // Remembered next time.
        dialog.prepare();
        dialog.displayBox()->setCurrentIndex(1);
        QVERIFY(dialog.primaryBox()->isChecked());
    }

    void customFontSizeDialog()
    {
        CustomFontSizeDialog custom;
        QCOMPARE(custom.windowTitle(), QStringLiteral("Custom Font Size"));
        custom.setPercent(150);
        QCOMPARE(custom.percent(), 150);
        custom.setPercent(500);
        QCOMPARE(custom.percent(), 300);
        custom.setPercent(10);
        QCOMPARE(custom.percent(), 100);
        custom.percentBox()->setCurrentText(QStringLiteral("abc"));
        QCOMPARE(custom.percent(), 100);
    }

    void applyRunsThemeTool()
    {
        Settings settings(Settings::defaultFilePath());
        DisplayPropertiesDialog dialog(&settings);
        dialog.setThemeTool(QStringLiteral(DAYTONA_THEMETOOL));
        QSignalSpy applied(&dialog, &DisplayPropertiesDialog::schemeApplied);

        dialog.loadThemeFile(QStringLiteral(DAYTONA_TEST_DATA "/themes/Sample.theme"));
        dialog.apply();
        QVERIFY(applied.wait(10000));
        QCOMPARE(applied.first().first().toBool(), true);
        QVERIFY(QFile::exists(colourFilePath()));
        // The tool records the scheme name in the file; read it afresh.
        QCOMPARE(Settings(Settings::defaultFilePath()).colourScheme(), QStringLiteral("Sample"));
        QCOMPARE(settings.themeFiles().size(), 1);

        // Listed with the schemes next time.
        dialog.prepare();
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Sample"));
        QVERIFY(dialog.schemeBox()->findText(QStringLiteral("High Contrast White")) >= 0);
        QVERIFY(!dialog.applyButton()->isEnabled());

        // An edited scheme can be applied without saving it.
        applied.clear();
        dialog.selectItem(AppearanceItem::Window);
        dialog.colourButton()->choose(QColor(10, 20, 30));
        dialog.apply();
        QVERIFY(applied.wait(10000));
        QCOMPARE(applied.first().first().toBool(), true);
        std::optional<ColourFile> inUse = readColourFile(colourFilePath());
        QVERIFY(inUse);
        QCOMPARE(inUse->colours.value(QStringLiteral("Window")), QColor(10, 20, 30));
        // Not listed as a loaded .theme file, and shown again under no scheme.
        QCOMPARE(settings.themeFiles().size(), 1);
        dialog.prepare();
        QCOMPARE(dialog.schemeBox()->currentIndex(), -1);
        QCOMPARE(dialog.candidateColours().value(QStringLiteral("Window")), QColor(10, 20, 30));

        // A saved scheme is applied from its folder, and selected next time.
        QVERIFY(dialog.saveScheme(QStringLiteral("Applied")));
        applied.clear();
        dialog.apply();
        QVERIFY(applied.wait(10000));
        QCOMPARE(Settings(Settings::defaultFilePath()).colourScheme(), QStringLiteral("Applied"));
        QCOMPARE(settings.themeFiles().size(), 1);
        dialog.prepare();
        QCOMPARE(dialog.schemeBox()->currentText(), QStringLiteral("Applied"));
    }

    void closeMessageBoxes()
    {
        for (QWidget *widget : QApplication::topLevelWidgets()) {
            if (auto *box = qobject_cast<QMessageBox *>(widget))
                box->reject();
        }
    }

private:
    static void writeImage(const QString &path)
    {
        QImage image(4, 4, QImage::Format_RGB32);
        image.fill(Qt::red);
        if (path.endsWith(QLatin1String(".txt"))) {
            QFile file(path);
            QVERIFY(file.open(QIODevice::WriteOnly));
            return;
        }
        QVERIFY(image.save(path, path.endsWith(QLatin1String(".JPG")) ? "JPG" : nullptr));
    }

    QTemporaryDir m_home;
};

QTEST_MAIN(TestDisplayProperties)
#include "tst_displayproperties.moc"
