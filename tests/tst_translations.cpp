// SPDX-License-Identifier: GPL-3.0-or-later

#include "translations.h"

#include <QCoreApplication>
#include <QFileInfo>
#include <QLibraryInfo>
#include <QTest>
#include <QTranslator>

using namespace Daytona;

// Loading translations (style/translations.cpp). The catalogs here are
// tests/data/i18n/daytona_de.ts, a few German strings, and the shipped
// translations/daytona_en.ts, built into the test under :/test-i18n.
class TestTranslations : public QObject
{
    Q_OBJECT

private:
    static const QString Directory;

    static QString objects(int n)
    {
        return QCoreApplication::translate("Daytona::ControlPanel", "%n object(s)", nullptr, n);
    }

private Q_SLOTS:
    void cleanup()
    {
        const auto translators = QCoreApplication::instance()->findChildren<QTranslator *>();
        for (QTranslator *translator : translators) {
            QCoreApplication::removeTranslator(translator);
            delete translator;
        }
    }

    void untranslated() { QCOMPARE(objects(1), QStringLiteral("1 object(s)")); }

    void german()
    {
        QVERIFY(installTranslations(QLocale(QStringLiteral("de_DE")), Directory));
        QCOMPARE(QCoreApplication::translate("Daytona::Taskbar", "&Lock the Taskbar"),
            QStringLiteral("Taskleiste &fixieren"));
        QCOMPARE(objects(1), QStringLiteral("1 Objekt"));
        QCOMPARE(objects(3), QStringLiteral("3 Objekte"));
        // Strings the catalog lacks stay English.
        QCOMPARE(QCoreApplication::translate("Daytona::Taskbar", "P&roperties"),
            QStringLiteral("P&roperties"));
    }

    void englishPlurals()
    {
        // No catalog for the language: English, with proper plurals.
        QVERIFY(!installTranslations(QLocale(QStringLiteral("fr_FR")), Directory));
        QCOMPARE(QCoreApplication::translate("Daytona::Taskbar", "&Lock the Taskbar"),
            QStringLiteral("&Lock the Taskbar"));
        QCOMPARE(objects(1), QStringLiteral("1 object"));
        QCOMPARE(objects(2), QStringLiteral("2 objects"));
        QVERIFY(!installTranslations(QLocale(QStringLiteral("en_GB")), Directory));
        QCOMPARE(objects(1), QStringLiteral("1 object"));
        QVERIFY(!installTranslations(QLocale::c(), Directory));
        QCOMPARE(objects(5), QStringLiteral("5 objects"));
    }

    void qtStandardButtons()
    {
        // Qt's own catalog, where the system has it (qt6-translations-l10n).
        const QString qtbase
            = QLibraryInfo::path(QLibraryInfo::TranslationsPath) + QStringLiteral("/qtbase_de.qm");
        if (!QFileInfo::exists(qtbase))
            QSKIP("Qt's German translation is not installed");
        installTranslations(QLocale(QStringLiteral("de_DE")), Directory);
        QCOMPARE(
            QCoreApplication::translate("QPlatformTheme", "Cancel"), QStringLiteral("Abbrechen"));
    }
};

const QString TestTranslations::Directory = QStringLiteral(":/test-i18n");

QTEST_MAIN(TestTranslations)
#include "tst_translations.moc"
