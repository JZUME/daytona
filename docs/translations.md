# Translations

The shell, the lock screen and the greeter wrap the text they show in
`tr()`. The translations are Qt Linguist catalogs in `translations/`, one per
language: `daytona_de.ts`, `daytona_pt_BR.ts`, and so on. The build turns each
into a `.qm` file and builds it into `daytona-shell`, `daytona-lock` and
`daytona-logon` (under `:/i18n`), so nothing is installed beside them.

At start-up each program calls `installTranslations()` (`style/translations.cpp`):

- Qt's own catalog (`qtbase_<language>.qm`, from the system's Qt translations,
  Debian's `qt6-translations-l10n`) for the standard buttons and dialogs: OK,
  Cancel, Apply, Yes, No.
- Daytona's catalog for the user's language, from `LANGUAGE`, `LC_ALL`,
  `LC_MESSAGES` or `LANG`. The greeter uses the system's language, as it runs
  before anyone logs on.
- Without a catalog for the language, `daytona_en.ts`, which holds only English
  plural forms ("1 object", "2 objects") for strings that take a number.

There are no translations other than English yet.

## Adding a language

1. Create an empty catalog for it (the language code is the file name's
   suffix):

   ```sh
   printf '<?xml version="1.0" encoding="utf-8"?>\n<!DOCTYPE TS>\n<TS version="2.1" language="de"/>\n' \
       > translations/daytona_de.ts
   ```

2. Fill it with the source strings, and update it whenever they change:

   ```sh
   cmake -B build            # picks up the new file
   cmake --build build --target update_translations
   ```

3. Translate it with Qt Linguist (`linguist6`, Debian's `qt6-tools-dev-tools`)
   or any editor of `.ts` files, and rebuild.
4. Try it: `LANGUAGE=de scripts/dev-session.sh` for a nested session, or log
   on with `LANG=de_DE.UTF-8`. Check that NT's fixed-size dialogs do not cut the
   longer text off.

Catalogs are kept without line numbers (`-locations none`) so that a code change
does not touch every `.ts` file, and `-no-obsolete` drops strings that are gone.

CI runs `update_translations` after the amd64 build and fails if any `.ts` file
changes, so a pull request that adds, changes or removes a `tr()` string must
also commit the updated catalogs. For English alone that only matters for
strings with `%n`, whose plural forms `daytona_en.ts` holds, but it keeps every
language's catalog in step with the source.

## Not translated yet

- The data files: the Start menu folder names (`xdg/desktop-directories/*.directory`,
  which take `Name[de]=` lines), `session/daytona.desktop` and the labwc window
  menu (`labwc/menu.xml`). Labels from programs' own `.desktop` files are
  already shown in the user's language.
- Right-to-left layout has not been checked. Qt turns it on from its own
  catalog for Arabic and Hebrew.
