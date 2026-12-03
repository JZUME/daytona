# SPDX-License-Identifier: GPL-3.0-or-later

# Translations of the shell, the lock screen and the greeter: one catalog,
# daytona_<language>.ts, per language (see docs/translations.md). lrelease
# builds them into each program as resources under :/i18n, where
# installTranslations() (style/translations.h) finds them.
#
# daytona_en.ts holds only English plural forms ("1 object", "2 objects")
# for the strings that take a number (%n).
#
#   cmake --build build --target update_translations
#
# brings every .ts file up to date with the source.
file(GLOB DAYTONA_TS_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/daytona_*.ts)
list(REMOVE_ITEM DAYTONA_TS_FILES ${CMAKE_CURRENT_SOURCE_DIR}/daytona_en.ts)

qt_add_translations(
    TARGETS daytona-shell daytona-lock daytona-logon
    SOURCE_TARGETS
        daytona-shell-core daytona-shell
        daytona-lock-core daytona-lock
        daytona-greeter-core daytona-logon
    TS_FILES ${DAYTONA_TS_FILES}
    PLURALS_TS_FILE ${CMAKE_CURRENT_SOURCE_DIR}/daytona_en.ts
    RESOURCE_PREFIX /i18n
    LUPDATE_OPTIONS -no-obsolete -locations none
)
