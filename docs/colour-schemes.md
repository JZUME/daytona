# Colour schemes

Daytona uses Windows colour schemes: the same 29 named colours as NT 4.0's
Display Properties, with values from a built-in scheme or a Windows 95, NT or
Plus! `.theme` file.

## Applying a scheme

```bash
daytona-themetool apply --scheme "High Contrast Black"
```

```bash
daytona-themetool apply "/path/to/Dangerous Creatures.theme"
```

`apply` writes the scheme to `colors.ini` and records its name as
`Appearance/ColourScheme` in `daytona.ini`. The shell, and every Qt
application using the Daytona style, follows changes to `colors.ini` and
recolours at once, without a restart.

Built-in schemes:

- **Daytona Classic** (the default): NT 4.0's grey, teal and navy, with solid
  title bars.
- **Daytona Standard**: the same colours with the two-tone title bars of
  Windows 98 to XP Classic, navy fading to light blue (inactive: grey to
  light grey).
- **High Contrast Black** and **High Contrast White**.

Daytona Classic was called "Windows Standard" before. A `daytona.ini` that
still names it is changed to Daytona Classic once, by the settings migration
(see [settings.md](settings.md)), and
`daytona-themetool apply --scheme "Windows Standard"` still applies it.

`apply` also:

- **Window frames:** writes a labwc theme named `Daytona` to
  `$XDG_DATA_HOME/themes/Daytona/openbox-3`, which labwc finds before the
  shipped one, and runs `labwc --reconfigure`. Title bars are solid
  `ActiveTitle` / `InactiveTitle`, as in NT, unless the scheme's
  `GradientActiveTitle` / `GradientInactiveTitle` differ from them: then they
  blend from left to right, as in Windows 98 and 2000 (`Gradient Horizontal`
  in the labwc theme, drawn by Daytona's labwc patch). A `.theme` file without
  the Gradient keys (Windows 95 and NT) keeps solid title bars in its own
  colours. Display Properties' preview and the lock screen draw title bars
  the same way.
- **GTK applications** do not take the colour scheme. GTK 2 applications use
  Chicago95's GTK 2 theme in its own colours, and GTK 3 and 4 applications
  keep their own theme (see [third-party-apps.md](third-party-apps.md)).
- **GTK icons and cursors:** sets `gtk-icon-theme-name=Daytona`,
  `gtk-cursor-theme-name=Daytona Cursors` and `gtk-cursor-theme-size` (the
  pointer scheme's size) in `$XDG_CONFIG_HOME/daytona/xdg/gtk-3.0/settings.ini`,
  keeping the rest of the file. daytona-session puts `$XDG_CONFIG_HOME/daytona/xdg`
  first in `XDG_CONFIG_DIRS`, so GTK reads that file in Daytona sessions only;
  other desktops are not affected, and the user's own
  `$XDG_CONFIG_HOME/gtk-3.0/settings.ini` still wins over it. Daytona never
  writes the user's own file. Once Daytona's file names a cursor theme, the
  shell keeps its cursor size in step with Mouse Properties at each log on.
  Daytona 0.3 and earlier wrote these keys to the user's own file; the first
  start of a newer Daytona moves the ones that still hold Daytona's values to
  its own file (settings version 2, see [settings.md](settings.md)). On systems with GNOME's
  `org.gnome.desktop.interface` settings schema installed, GTK on Wayland can read those
  instead; Daytona does not change them.
- **Wallpaper:** copies a `.theme` file's wallpaper to
  `$XDG_DATA_HOME/daytona/wallpaper/` and records it, with its tile, centre, stretch, fit or fill mode, in
  `daytona.ini`.

For Daytona Classic, the generated labwc theme is removed, so the shipped one
applies. Only directories Daytona generated (marked with a
`.daytona-generated` file) are ever replaced or removed.

`apply` lists the parts of a `.theme` file Daytona does not support: Windows
cursors (`.cur`/`.ani`; the Chicago95 cursors stay in use), sounds, screen
savers, desktop icons, and Windows' fonts and window metrics (binary
`LOGFONT` and size values in `[Control Panel\Desktop\WindowMetrics]`).

## Changing single colours and saving schemes

Display Properties' Appearance tab changes one colour at a time, as NT 4.0's
did: pick an **Item** (or click it in the preview), then its **Color**,
**Color 2** (the right-hand end of a title bar, Windows 98's gradient) or
**Text Color**. Only items whose colours Daytona applies are listed:

| Item | Color | Color 2 | Text Color |
|---|---|---|---|
| 3D Objects | ButtonFace (and ButtonLight, ButtonHilight, ButtonShadow, worked out from it) | | ButtonText |
| Active Title Bar | ActiveTitle | GradientActiveTitle | TitleText |
| Active Window Border | ActiveBorder | | |
| Desktop | Background | | |
| Inactive Title Bar | InactiveTitle | GradientInactiveTitle | InactiveTitleText |
| Inactive Window Border | InactiveBorder | | |
| Menu | Menu | | MenuText |
| Selected Items | Hilight | | HilightText |
| ToolTip | InfoWindow | | InfoText |
| Window | Window | | WindowText |

## Item fonts

Items with text also have NT's **Font**, **Size**, **Bold** and **Italic**
(issue #65). An item without a font of its own shows each program's usual one
(8 point sans, bold on title bars); choosing exactly that again removes the
item's font.

| Item | Font key | Applied to |
|---|---|---|
| Active and Inactive Title Bar | CaptionFont | labwc's title bars (`ActiveWindow`, `InactiveWindow` in rc.xml) |
| Icon | IconFont | Desktop icon labels |
| Menu, Selected Items | MenuFont | Qt menus and menu bars; labwc's window menu (`MenuItem`, `MenuHeader`) |
| Message Box | MessageFont | Qt message boxes |
| ToolTip | StatusFont | Qt tooltips |

The Qt fonts reach the shell and every Qt program using the Daytona style,
which reads them from `colors.ini` and follows changes. labwc's come from a
marked `<theme>` block at the end of its `rc.xml`, written with the Effects
and input blocks (`daytona-shell --labwc-rc` at log on, and after Apply).
GTK programs keep their own fonts. NT's Palette Title is not offered, and
neither are the items' sizes (issue #66): Daytona keeps its metrics fixed so
that HiDPI scaling stays predictable, and the Settings tab's Font Size makes
everything larger instead.

A solid title bar (Color and Color 2 the same, as in NT) stays solid when its
Color changes; changing Color 2 makes it a gradient. Menus everywhere (the
Start menu, application menus and labwc's window menu) use Menu and MenuText.

Once a colour changes, no scheme is selected. **Apply** applies the colours
as they are, under the name "Custom" (written to
`$XDG_CACHE_HOME/daytona/Custom.theme` and applied from there). **Save As...**
keeps them as a scheme of their own: a `.theme` file holding only the
`[Control Panel\Colors]` section and, when the scheme sets any, a
`[Daytona Fonts]` section (`MenuFont=Sans,9,bold`; Windows ignores it), in
`$XDG_DATA_HOME/daytona/schemes/<name>.theme`.
Saved schemes are listed after Daytona's own and can be removed with
**Delete**. Daytona's own schemes cannot be replaced or deleted.

## The colour file

`$XDG_CONFIG_HOME/daytona/colors.ini` (normally `~/.config/daytona/colors.ini`)
is a small INI file:

```ini
[Scheme]
Name="Daytona Classic"

[Colors]
Scrollbar=192 192 192
Background=0 128 128
ActiveTitle=0 0 128
; ... one line for each Windows colour key
```

- `[Scheme] Name` is the scheme's name, for display only. It is quoted so any
  text survives.
- `[Colors]` holds Windows colour keys with `R G B` values from 0 to 255, as in
  the `[Control Panel\Colors]` section of a `.theme` file.
- An optional `[Fonts]` section holds the item fonts the scheme sets
  (`MenuFont="Sans,9,bold"`, see Item fonts above). Fonts it does not list, or
  that are not a family and a size from 6 to 36, are left as each program has
  them.
- A missing key, or a value that is not three numbers from 0 to 255, uses the
  Daytona Classic colour. A missing or unreadable file means Daytona Classic.
- Files over 64 KiB are ignored.
- `daytona-themetool` writes every key, in Windows order, and replaces the file
  atomically (it writes a temporary file and renames it into place), so readers
  never see half a file.

The file can be edited by hand; changes are picked up when it is saved.

## Windows colours and Qt palette roles

| Windows key | Qt palette role | Notes |
|---|---|---|
| ButtonFace | Window, Button, AlternateBase; Disabled Base | Dialogs are drawn in the 3D face colour. |
| ButtonText | WindowText, ButtonText | Text on the face colour. |
| ButtonHilight | Light, BrightText | Outer highlight of raised edges. |
| ButtonLight | Midlight | Inner highlight. The same as ButtonFace in Daytona Classic. |
| ButtonShadow | Mid, Dark; Disabled Highlight | Inner shadow. |
| ButtonDkShadow | Shadow | Outer shadow. |
| Window | Base | Edit fields and lists. |
| WindowText | Text | Text in edit fields and lists. |
| Hilight | Highlight | Selected items. |
| HilightText | HighlightedText | |
| InfoWindow | ToolTipBase | |
| InfoText | ToolTipText | |
| HotTrackingColor | Link | |
| GrayText | PlaceholderText; Disabled WindowText, ButtonText, Text, HighlightedText | The style adds NT's embossed look. |

The Inactive colour group is the same as Active.

The other keys have no Qt palette role. Daytona reads them with
`Daytona::Style::schemeColour()`:

- **ActiveTitle, InactiveTitle, TitleText, InactiveTitleText,
  GradientActiveTitle, GradientInactiveTitle, ActiveBorder, InactiveBorder:**
  window decorations, which labwc draws from the generated labwc theme (see
  above). `Daytona::titleBarBrush()` gives Daytona's own title bars the same
  solid or gradient fill.
- **WindowFrame:** not used; Daytona's frames are drawn with the 3D button
  colours, as NT draws them.
- **Background:** the desktop colour.
- **Menu, MenuText:** menus. In NT's built-in schemes these equal ButtonFace and
  ButtonText, which menus currently use.
- **Scrollbar, AppWorkspace, ButtonAlternateFace:** kept for completeness.

## Third-party applications

A Qt 6 application run with `QT_STYLE_OVERRIDE=daytona` (with the Daytona style
plugin installed) loads `colors.ini` when it starts and follows changes to it,
the same as the shell.
