# The settings file and its migrations

Daytona keeps its settings in `$XDG_CONFIG_HOME/daytona/daytona.ini`
(`~/.config/daytona/daytona.ini`). The file records the layout it was written
in:

```ini
[General]
SettingsVersion=5
```

A file without it is version 0: every file written by 0.3.0 and earlier.

## At start-up

Before anything reads the file, `daytona-shell` (including its
`--labwc-environment` and `--labwc-rc` steps at log on) and `daytona-themetool`
run `migrateSettingsFile()` (`themetool/settingsmigration.cpp`):

- An older file is copied to `daytona.ini.bak-v<old version>`, then each step
  from its version up to the current one runs in order, and the new version is
  written. This happens once.
- A file from a newer Daytona (`SettingsVersion` higher than this one knows) is
  left as it is, and a warning is logged, so going back to an older package does
  not wreck the settings. `daytona-themetool` does not write to such a file.
- A new file gets the current version when it is first written.

## Changing a setting's name or place

When a release renames a key, moves a value to another file or changes how a
value is written, add a step instead of checking for the old form wherever the
setting is read:

1. Write a small function in `themetool/settingsmigration.cpp` that takes a
   file from the last version to the next.
2. Add it at the end of `Steps` and raise `CurrentSettingsVersion` in
   `settingsmigration.h` by one. Never change a step that has shipped.
3. Add a case to `tests/tst_settingsmigration.cpp` with a sample file of the old
   version.

| Version | Step |
| --- | --- |
| 1 | `Appearance/ColourScheme`: "Windows Standard" becomes "Daytona Classic" |
| 2 | GTK's icon, cursor and sound theme keys move from `~/.config/gtk-3.0/settings.ini` to Daytona's own `~/.config/daytona/xdg/gtk-3.0/settings.ini` (see below) |
| 3 | `[Run] History` moves out of `daytona.ini` to `$XDG_STATE_HOME/daytona/run-history` (`~/.local/state/daytona/run-history`, one command per line), unless that file already exists |
| 4 | The `Daytona` GTK 3 theme older versions generated in `$XDG_DATA_HOME/themes/Daytona/gtk-3.0` is removed, if it still has Daytona's `.daytona-generated` mark: GTK 3 and 4 applications keep their own theme now |
| 5 | `gtk-icon-theme-name=Chicago95` becomes `Daytona` in Daytona's own `settings.ini`: Daytona's filtered copy of Chicago95's icons is installed as the `Daytona` icon theme, so upstream Chicago95 can be installed beside it. The user's own `settings.ini` is not changed |

A step may also move settings Daytona keeps outside `daytona.ini`. Step 2 takes
a key from the user's `settings.ini` only while it still holds what Daytona
wrote: `gtk-icon-theme-name=Chicago95`, `gtk-cursor-theme-name=Daytona
Cursors` (with its `gtk-cursor-theme-size`), and the sound theme keys, and
never a value the user had before Daytona first changed the file (kept as
`settings.ini.daytona-backup`). A `settings.ini` Daytona created, left with
nothing else in it, is removed. GSettings' `org.gnome.desktop.sound`, which
older versions also wrote, is left as it is: Daytona cannot tell its value from
one chosen in GNOME.

## State outside the settings file

The Run dialog's command history is state, not a setting, so it is kept in
`$XDG_STATE_HOME/daytona/run-history` (`~/.local/state/daytona/run-history`),
one command per line, most recent first. Using Run never rewrites
`daytona.ini`, and copying or versioning `~/.config` leaves the history out.
