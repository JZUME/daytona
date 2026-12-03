// SPDX-License-Identifier: GPL-3.0-or-later

#include "translations.h"

#include <QCoreApplication>
#include <QLibraryInfo>
#include <QTranslator>

namespace Daytona {

namespace {

    bool install(const QLocale &locale, const QString &name, const QString &directory)
    {
        auto *translator = new QTranslator(QCoreApplication::instance());
        if (!translator->load(locale, name, QStringLiteral("_"), directory)) {
            delete translator;
            return false;
        }
        QCoreApplication::installTranslator(translator);
        return true;
    }

} // namespace

bool installTranslations(const QLocale &locale, const QString &directory)
{
    install(locale, QStringLiteral("qtbase"), QLibraryInfo::path(QLibraryInfo::TranslationsPath));

    // QTranslator::load() tries each of the locale's UI languages and falls
    // back to the bare name; English is what the source is written in.
    auto *translator = new QTranslator(QCoreApplication::instance());
    if (translator->load(locale, QStringLiteral("daytona"), QStringLiteral("_"), directory)
        && translator->language() != QLatin1String("en")
        && !translator->language().startsWith(QLatin1String("en_"))) {
        QCoreApplication::installTranslator(translator);
        return true;
    }
    delete translator;
    install(QLocale(QLocale::English), QStringLiteral("daytona"), directory);
    return false;
}

} // namespace Daytona
