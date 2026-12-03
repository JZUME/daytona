// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QLocale>
#include <QString>

namespace Daytona {

// Installs Qt's own translation (qtbase: OK, Cancel, Apply and the other
// standard buttons and dialogs) and Daytona's for locale, the user's
// language by default (LANGUAGE, LC_ALL, LC_MESSAGES, LANG). Daytona's
// catalog, daytona_<language>.qm, is built into each program under
// :/i18n (translations/CMakeLists.txt). Without one for the language, the
// English catalog still gives English plurals. Call after creating the
// application object. Returns true if a Daytona translation other than
// English was installed.
bool installTranslations(
    const QLocale &locale = QLocale(), const QString &directory = QStringLiteral(":/i18n"));

} // namespace Daytona
