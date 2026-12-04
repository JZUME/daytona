# Third-party applications

Daytona makes other applications look like NT 4.0 where their toolkit allows
it, without changing anything outside the Daytona session.

## Qt 6

The `daytona` style is a Qt style plugin (`libdaytonastyle.so`), installed in
Qt 6's `plugins/styles` directory. The Daytona session sets

```bash
export QT_STYLE_OVERRIDE=daytona
```

so every Qt 6 Widgets application started in the session uses it. To try it
elsewhere, set the variable for one application:

```bash
QT_STYLE_OVERRIDE=daytona featherpad
```

With another install prefix, add `<prefix>/lib/<arch>/qt6/plugins` to
`QT_PLUGIN_PATH`. qt6ct also lists `daytona` among its styles.

What applications get:

- **Look:** the NT look for every common control. This covers buttons, check
  boxes and radio buttons, line edits, spin boxes, combo boxes, menus and menu
  bars, tool bars, tabs, scroll bars, sliders (NT trackbar), progress bars (NT's
  segmented blocks), tree views, list views, table views, headers, dock widgets,
  status bars and size grips, MDI windows, splitters, group boxes, dials and the
  calendar.
- **Colours:** the current Daytona colour scheme (`colors.ini`), followed live
  while the application runs (see `docs/colour-schemes.md`).
- **No animation:** menus, combo box lists, tooltips and tool boxes appear
  at once.
- **Icons:** Daytona's icon theme (Chicago95's system icons) when the
  application has no icon theme of its own (no platform theme set one).

`tests/style-preview` renders all of these controls:

```bash
daytona-style-preview --save-controls controls.png --scale 2
```

### Tested applications

Tested in the Debian 13 dev session with `QT_STYLE_OVERRIDE=daytona`:

| Application | Result |
| --- | --- |
| FeatherPad 1.6 (text editor) | NT menus, tool bar, tabs, search bar and status bar. No problems found. |
| PCManFM-Qt 2.1 (file manager) | NT menus, tool bar, side pane, scroll bars and status bar. File icons appear once the Daytona icon theme is used (set by the style when the app has none). |
| qt6ct 0.10 (settings tool) | Dialog, tabs, group boxes, combo boxes and buttons in NT style. Its preview pane deliberately shows the style chosen in qt6ct itself (Fusion by default), not Daytona. |

Known limits:

- **Application styling wins.** Applications that set their own style sheet
  or force a style (`QApplication::setStyle`) keep their look in those places.
- **No Qt Quick / QML.** Qt Quick Controls do not use widget styles, so QML
  applications keep their own look.

### LibreOffice

LibreOffice chooses its interface (VCL plugin) from the desktop name. It
knows KDE Plasma and LXQt; for any other desktop, Daytona included, it
prefers GTK 3, so with both `libreoffice-gtk3` and `libreoffice-qt6`
installed it would open with GTK 3. `daytona-session` sets

```bash
export SAL_USE_VCLPLUGIN=qt6
```

so LibreOffice uses its Qt 6 interface, which takes the Daytona style and
colours. Install `libreoffice-qt6` for this. Without it, LibreOffice cannot
load the Qt 6 interface and falls back to its usual choice (GTK 3, else its
own X11 one). A value already set before the session starts is kept, so
`SAL_USE_VCLPLUGIN=gtk3` (or `kf6`) in the login environment still wins.
For one run, `SAL_USE_VCLPLUGIN=gtk3 libreoffice` overrides it. Help >
About shows the interface in use ("VCL: qt6").

## Qt 5

Qt 5 cannot load Qt 6 plugins. A Qt 5 application in the session sees
`QT_STYLE_OVERRIDE=daytona`, reports that the style is unknown, and falls back
to its default style (usually Fusion). Qt 5's built-in `Windows` style is the
closest match. It can be chosen per application with
`QT_STYLE_OVERRIDE=windows` or for all Qt 5 applications with qt5ct, but Qt 5
applications do not follow Daytona's colour scheme.

## GTK 2

GTK 2 applications run under Xwayland and use Chicago95's GTK 2 theme as it
ships, with Chicago95 icons and Daytona's cursors. They keep Chicago95's own
colours (Daytona Classic's) whatever the colour scheme. `daytona-session`
sets `GTK2_RC_FILES` to Daytona's own gtkrc (`share/daytona/gtk-2.0/gtkrc`)
for the session only, so nothing is written to `~/.gtkrc-2.0` and GTK 2
applications in other desktops are unchanged. In turn, `~/.gtkrc-2.0` is not
read in the Daytona session. Chicago95's GTK 2 theme needs GTK 2's pixmap
engine, `gtk2-engines-pixbuf`, which `daytona-chicago95` recommends.

Daytona's copies of Chicago95's GTK 2 theme and icons are modified (no
Windows logo, no icons that replace an application's own), so they are
installed under Daytona's own name: `/usr/share/themes/Daytona/gtk-2.0` and
the `Daytona` icon theme in `/usr/share/icons/Daytona`. Upstream Chicago95
(a distribution package or its own installer) can be installed beside them
without a file conflict, and choosing "Chicago95" in another desktop gets
upstream's full theme, not Daytona's cut-down copy.

`GTK2_RC_FILES` is not added to the D-Bus and systemd activation
environments (below): D-Bus can only set a variable empty when the session
ends, and an empty `GTK2_RC_FILES` would stop GTK 2 from reading
`~/.gtkrc-2.0` in a later session of another desktop. GTK 2 programs are
started from the session, not by D-Bus.

## GTK 3 and GTK 4

Daytona's look is aimed at Qt applications. GTK 3 and GTK 4 moved away from
the model NT used (header bars, client-side decorations, CSS theming),
Chicago95 does not handle those applications well, and GNOME discourages
restyling them. So Daytona leaves their widget theme alone: they draw in
Adwaita, or in whatever the user chose (`gsettings set
org.gnome.desktop.interface gtk-theme`, or `gtk-theme-name` in
`~/.config/gtk-3.0/settings.ini`). A dark preference set in GNOME
(`color-scheme`) applies in the Daytona session too. They still get
Chicago95's icons and Daytona's cursors, from Daytona's own `settings.ini`
(see `docs/colour-schemes.md`), and server-side window frames where they
ask for them.

Daytona never sets `GTK_THEME` or writes `gtk-theme-name`. Daytona 0.3 and
earlier gave GTK 3 Chicago95 in the current colour scheme (`GTK_THEME=Daytona`
and a generated theme in `~/.local/share/themes/Daytona/gtk-3.0`); the first
start of a newer Daytona removes that generated theme (settings version 4,
see [settings.md](settings.md)).

## File manager

Daytona has no file manager of its own. PCManFM-Qt is recommended by the
package: it is Qt 6, so it takes the `daytona` style (see Tested
applications above), and the session uses it for folders and searching.

- **Folders:** Daytona installs `share/applications/daytona-mimeapps.list`,
  which makes `pcmanfm-qt.desktop` the default for `inode/directory` in the
  Daytona session only (the freedesktop default-applications lists are read
  per desktop, `daytona-mimeapps.list` for `XDG_CURRENT_DESKTOP=Daytona`).
  `xdg-open`, GLib and Qt applications read it, so a folder typed in Run, a
  folder in Documents and other programs' "open containing folder" open in
  PCManFM-Qt. Choices of the user's own (`~/.config/mimeapps.list`, for
  example from `xdg-mime default`) or the administrator's
  (`/etc/xdg/mimeapps.list`) win. Without PCManFM-Qt, the entry is skipped
  and the system's default file manager opens folders.
- **Find:** Start > Find > Files or Folders runs the command in
  `Commands/Find` in `daytona.ini`, as a command line without a shell. When
  that is not set and PCManFM-Qt is installed, it opens PCManFM-Qt's Find
  Files window, looking in the home folder. With neither, the item is greyed
  out. To use another search tool:

  ```ini
  [Commands]
  Find=catfish --path /home/me
  ```

- **Desktop:** PCManFM-Qt can also draw a desktop with icons
  (`pcmanfm-qt --desktop`). Daytona's desktop is its own, so this must not
  run: LXQt's autostart entry for it (`lxqt-desktop.desktop`) is
  `OnlyShowIn=LXQt` and does not start in the Daytona session, and Daytona
  never starts it. Its Desktop preferences (`pcmanfm-qt-desktop-pref.desktop`)
  only change that desktop, so Daytona leaves them out of the Start menu and
  the Control Panel.

## Autostart applications

At log on, after the shell has started, Daytona starts the applications in
the XDG autostart directories, as other desktops do: `~/.config/autostart`
(`$XDG_CONFIG_HOME/autostart`) and `/etc/xdg/autostart` (each directory in
`$XDG_CONFIG_DIRS`). This is how tray helpers such as `blueman-applet`
and programs such as `xdg-user-dirs-update` start. A few helpers whose own
entries leave Daytona out are started by the labwc `autostart` file
instead: the polkit agent, the keyring and the network icon (see below).

The rules are those of the freedesktop Desktop Application Autostart
specification:

- A user entry replaces the system entry with the same file name. To stop a
  system entry starting, copy it to `~/.config/autostart` and add
  `Hidden=true`.
- Entries with `Hidden=true` do not start.
- `OnlyShowIn` and `NotShowIn` are checked against the desktop name
  `Daytona` (the session's `XDG_CURRENT_DESKTOP`), so an entry with
  `OnlyShowIn=GNOME;` or `NotShowIn=Daytona;` does not start.
- An entry whose `TryExec` program is not installed does not start.

Daytona's labwc `autostart` file starts the shell, waits for the shell's
notification area to appear on the session bus (up to 30 seconds), so that
tray icons register with it, and then runs
[`dex`](https://github.com/jceb/dex) `--autostart --environment Daytona`.
dex starts every entry without waiting for it, and all of this runs in the
background, so an entry that is slow or fails to start cannot hold up the
shell. dex and `gdbus` (`libglib2.0-bin`) are recommended by the Daytona
package; without dex, no autostart entries start.

There is no Startup folder in the Start menu and no editor for these
entries.

To see what would start, and why other entries are skipped:

```bash
dex --autostart --environment Daytona --dry-run --verbose
```

## Starting programs (activation tokens and D-Bus activation)

Everything the shell starts for the user (the Start menu, Run, desktop icons,
Control Panel applets, `xdg-open` for files and folders) gets an
xdg-activation token: the shell asks labwc for one (`xdg-activation-v1`) for
the click or key press that asked for the program, and passes it as
`XDG_ACTIVATION_TOKEN` (and, for X11 programs under Xwayland, as
`DESKTOP_STARTUP_ID`). When the program shows its window it hands the token
back, and labwc brings that window to the front. It matters most for
single-instance programs (a second launch of a text editor or a terminal with
its own server raises the running window) and for programs `xdg-open` starts.
labwc 0.8.3 honours any token made for a recent input event of its seat; a
window rule with `ignoreFocusRequest` turns this off for a program.

Entries with `DBusActivatable=true` (most GNOME applications) are started as
the Desktop Entry specification says: the shell calls
`org.freedesktop.Application.Activate`, or `Open` with the files as URIs, on
the application's D-Bus name (the desktop file ID without `.desktop`), with the
token in its platform data. If the name is neither running nor activatable on
the session bus, or the call fails, the `Exec` line is used instead.

## Programs started by D-Bus and systemd

Some programs are not started from the session but by D-Bus activation or
as systemd user services: portal dialogs such as the file chooser (see
below), `gnome-terminal`'s server, applications with `DBusActivatable=true`
and `systemd --user` services. They get the environment of the D-Bus and
systemd user managers, not the session's, so without help they would open
without the Daytona theme.

labwc adds `WAYLAND_DISPLAY`, `XDG_CURRENT_DESKTOP`, `DISPLAY`, the cursor
variables, `XDG_SESSION_TYPE`, `LABWC_PID` and `LABWC_VER` to both
activation environments when it starts. Daytona's labwc `autostart` file adds
`QT_STYLE_OVERRIDE`, `SAL_USE_VCLPLUGIN`, `XDG_SESSION_DESKTOP` and `XDG_CONFIG_DIRS` (which starts
with Daytona's own GTK `settings.ini` directory), so these programs take
Daytona's icons, cursors and Qt style like the rest of the session.

When the session ends (Log off, or labwc exiting for any other reason, even
if the shell crashed), labwc runs Daytona's labwc `shutdown` file, which
takes them out again (`systemctl --user unset-environment`; D-Bus can only
set them empty), as labwc does for its own. Otherwise a later GNOME or KDE
session for the same user on the same systemd user manager would start
programs in the Daytona theme. If labwc itself crashes, neither labwc nor
Daytona can clean up, and the variables stay until the user's systemd
manager stops (all of the user's sessions end) or the next Daytona log off.

Both follow labwc's own rule for when to touch the activation environments:
only when labwc runs the screens itself (its DRM backend), not when it runs
in a window inside another desktop, whose environment that is.
`daytona-session` makes that decision for both and passes it on as
`LABWC_UPDATE_ACTIVATION_ENV`; set that variable yourself to override it.

To check, in a Daytona session:

```bash
systemctl --user show-environment | grep -E 'QT_STYLE_OVERRIDE|XDG_CONFIG_DIRS'
```

## File dialogs and screen sharing (portals)

Sandboxed applications (Flatpak, Snap) and many others (Firefox and
Chromium for screen sharing, and for their file dialogs when configured to,
GTK applications run with `GTK_USE_PORTAL=1`) ask
[xdg-desktop-portal](https://flatpak.github.io/xdg-desktop-portal/) for file
dialogs, screen sharing and screenshots. The portal hands each request to a
backend chosen for the desktop. Daytona's choice is
`share/xdg-desktop-portal/daytona-portals.conf`:

| Request | Backend | Why |
| --- | --- | --- |
| File Open and Save dialogs | `xdg-desktop-portal-lxqt`, else `-gtk` | LXQt's dialog is Qt, takes the `daytona` style and Chicago95 icons, and has NT's layout (the folder list, File name and Files of type, Open and Cancel). GTK's has a sidebar and path bar of its own. |
| Screen sharing (ScreenCast), screenshots | `xdg-desktop-portal-wlr` | Captures labwc's screens through wlroots' protocols. |
| Everything else (Open With, printing, appearance settings) | `xdg-desktop-portal-gtk` | GTK 3 dialogs, in GTK's own theme with Daytona's icons. |

The Daytona package recommends all three backends. Each is started by D-Bus
when first needed, with the theme variables described above.

When a program asks to share the screen, Daytona asks which screen (or
window, with an xdg-desktop-portal-wlr and labwc new enough to share single
windows) it may share, in its own Share Screen dialog
(`daytona-shell --choose-screen`). With one screen the list holds "Entire
screen"; Cancel refuses the request. xdg-desktop-portal-wlr runs the dialog
as its chooser, set in `/etc/xdg/xdg-desktop-portal-wlr/Daytona`;
xdg-desktop-portal-wlr reads that file only from `/etc/xdg`, so an install
with another prefix needs it copied there. Without a chooser,
xdg-desktop-portal-wlr refuses every request.

To see the portals running in the session:

```bash
busctl --user list | grep portal
```

## Administrator password prompts (polkit)

When an application needs administrator rights through polkit (`pkexec`,
mounting a drive in a file manager, changing the time zone, joining a system
Wi-Fi network, or Shut Down when logind asks for authentication), a polkit
authentication agent asks for the password. Daytona uses LXQt's agent,
`lxqt-policykit-agent` from the `lxqt-policykit` package, which the Daytona
package recommends. It is a Qt 6 application, so its dialog takes the
`daytona` style.

Its own autostart entry is limited to LXQt (`OnlyShowIn=LXQt;`), so
Daytona's labwc `autostart` file starts it directly, alongside the shell,
whenever it is installed. Without it, actions that need a password fail or
do nothing.

To check it works:

```bash
pkexec true
```

## Saved passwords (keyring)

Applications keep saved passwords (Wi-Fi and VPN keys, mail accounts,
browser passwords, sign-ins of Electron applications) in the keyring, through
the freedesktop Secret Service (`org.freedesktop.secrets`). Daytona uses
GNOME's keyring, `gnome-keyring-daemon` from the `gnome-keyring` package,
which the Daytona package recommends. LXQt has no keyring of its own, and
gnome-keyring is the one libsecret applications expect. It has no window of
its own in Daytona; there is no keyring manager in the Control Panel.

Its own autostart entry is limited to GNOME, Unity and MATE, so Daytona's
labwc `autostart` file starts it
(`gnome-keyring-daemon --start --components=secrets`), before the autostart
applications.

**Unlocked at log on.** The keyring is unlocked with the log-on password
when `libpam-gnome-keyring` (also recommended) is installed. The login
managers in Debian 13, GDM, LightDM, SDDM and greetd, already have
`pam_gnome_keyring` in their PAM settings; it starts the daemon while
logging on and unlocks the "Login" keyring with the password typed there.
The `autostart` line then finishes starting that daemon instead of starting
a second one. The first time, the Login keyring is created with the log-on
password. Without the PAM module, or after an automatic log on (no password
is typed), the keyring is locked, and the first application to use it asks
for the keyring's password (or, the first time, for a password for a new
keyring) in a GTK 3 dialog. Changing the log-on password with `passwd`
changes the keyring's too.

**Chromium and Electron applications** choose where to keep passwords from
the desktop's name (`XDG_CURRENT_DESKTOP`). They know GNOME, KDE, Xfce,
Cinnamon and a few others; for any other desktop, Daytona and LXQt included,
they use their "basic" store, which encrypts with a key that is the same on
every computer, and VS Code warns that it could not identify the keyring.
Daytona does not pretend to be another desktop to change this: a desktop
name such as `Daytona:GNOME` would also start GNOME's autostart entries, make
Qt load its GTK platform theme and make Chromium read GNOME's proxy settings,
and the older `GNOME_DESKTOP_SESSION_ID` makes `xdg-open` and
`xdg-screensaver` treat the session as GNOME. Instead, they are told to use
the keyring with `--password-store=gnome-libsecret`:

- **Chromium** (Debian's package): Daytona installs
  `/etc/chromium.d/daytona`, which Debian's `chromium` wrapper reads, and
  which adds the option in the Daytona session only.
- **VS Code**: add `"password-store": "gnome-libsecret"` to
  `~/.vscode/argv.json` (Command Palette, Preferences: Configure Runtime
  Arguments).
- **Google Chrome and other Electron applications** have no file for
  options: add `--password-store=gnome-libsecret` to the `Exec` line of a
  copy of the application's `.desktop` file in
  `~/.local/share/applications`.

Passwords an application already saved in its basic store stay readable
after the switch. Firefox and Thunderbird keep passwords in their own
profile and do not use the keyring.

To check the keyring works (`secret-tool` is in `libsecret-tools`):

```bash
echo hello | secret-tool store --label=Test daytona test
secret-tool lookup daytona test
```

## Input methods (IBus)

Input methods for Chinese, Japanese, Korean and other languages come from
IBus. Daytona has no settings of its own for them: they are chosen in IBus
Preferences (`ibus-setup`), and keyboard layouts stay in Keyboard Properties.

IBus must be started differently in a Wayland session. Older versions of
Debian's `im-config` start it for every session in which it is installed,
the X11 way: when the login manager runs the X session scripts for Wayland
sessions too, they set `GTK_IM_MODULE=ibus` and `QT_IM_MODULE=ibus`, and
im-config's autostart entry (`im-launch`) starts `ibus-daemon`, which then
only shows an "IBus Notification" balloon at log on asking to be started by
the desktop. Newer im-config leaves Wayland sessions to the desktop. So when
IBus is installed, and the session was not set up for another input method
(`GTK_IM_MODULE`, `QT_IM_MODULE` or `XMODIFIERS` naming Fcitx, say), Daytona
looks after it:

- `daytona-session` unsets `IM_CONFIG_PHASE`, so `im-launch` does nothing,
  and unsets `GTK_IM_MODULE`, `QT_IM_MODULE` and `CLUTTER_IM_MODULE`, as
  IBus asks: GTK and Qt 6 applications use labwc's text
  input protocol instead. They are taken out of the D-Bus and systemd
  activation environments too.
- The labwc `autostart` file starts IBus the Wayland way, with the `Exec`
  line of IBus's own "IBus Wayland" entry
  (`org.freedesktop.IBus.Panel.Wayland.Gtk3.desktop`), which uses labwc's
  input method protocol, gives X11 programs XIM (`XMODIFIERS=@im=ibus`) and
  puts IBus's icon in the notification area. That needs IBus 1.5.32 or
  later; older versions cannot talk to labwc and are not started.
- IBus is only started when an input method other than a keyboard layout is
  set up in IBus Preferences (Input Method), or, until something is chosen
  there, when the language is Chinese, Japanese or Korean. Otherwise it would
  only repeat the keyboard layouts and add a second keyboard icon. After
  adding an input method in IBus Preferences, log off and on again.

Qt 5 applications only know an older text input protocol that labwc does not
offer, so they get no input method. Fcitx 5 and other input methods are
left to their own autostart entries and im-config.

## Network

NetworkManager's applet, `nm-applet` from the `network-manager-applet`
package (which the Daytona package recommends), is the network icon in the
notification area. Clicking it shows its menu, drawn by Daytona as an NT
menu: the Wi-Fi networks in range, VPN connections, Enable Networking and
Edit Connections. It asks for Wi-Fi and VPN passwords itself, in GTK 3
dialogs that take the Daytona colour scheme. Joining a network for all users
asks for an administrator password through the polkit agent.

The applet's own icon for the X11 tray would not show on Wayland, so Daytona
replaces its system autostart entry with one that runs
`nm-applet --indicator` (a StatusNotifierItem). Daytona's entries are in
`share/daytona/xdg/autostart`, which the labwc `autostart` file puts first
in `XDG_CONFIG_DIRS` for dex when `nm-applet` is installed; users' own
entries in `~/.config/autostart` still win. While `nm-applet` is installed,
LXQt's `nm-tray` (installed with LXQt) does not start in Daytona, so there is
only one network icon.

Edit Connections opens NetworkManager's Network Connections
(`nm-connection-editor`). The same program is in the Control Panel as
"Advanced Network Configuration", as its own `.desktop` entry is a Settings
application.

## Notification area (tray icons)

The notification area shows icons that applications register over D-Bus
(StatusNotifierItem): Daytona runs the `org.kde.StatusNotifierWatcher`
service and draws each icon, tooltip and menu itself. Qt's
`QSystemTrayIcon`, KDE applications, Electron applications, Chromium,
Firefox and GTK applications using libayatana-appindicator all use it.

A left click activates an icon and a right click shows its menu, beside the
taskbar at the icon. Icons that are only a menu (`ItemIsMenu`), and
libayatana-appindicator icons, which have no activate action, show their
menu on a left click too.

Applications that only know the older X11 tray (XEmbed), which embeds the
application's own small window in the tray, run through Xwayland: GTK 2 and
GTK 3's `GtkStatusIcon` (removed in GTK 4), Wine programs, older Java and
plain X11 utilities. Wayland does not let one program embed another's
window, so Daytona runs `daytona-xembed-proxy` (in `libexec/daytona`), which
is the X11 tray (`_NET_SYSTEM_TRAY_S0`) on the Xwayland display and shows
each such icon in the notification area beside the others:

- **Started** by the session when Xwayland is installed (labwc's autostart,
  once the notification area is on the session bus and before the XDG
  autostart applications). Without Xwayland nothing extra runs. It connects
  to the X display, so Xwayland keeps running for the whole session instead
  of starting with the first X11 program; it ends with the X display, at log
  off.
- **Icons** are 16x16, NT's size, as the program draws them (with their
  transparency), and enlarged pixel for pixel on high-density screens, as
  Xwayland enlarges X11 programs' windows. The tooltip is the program's
  window title or, without one, its name; X11 tray tooltips are drawn by the
  programs themselves, so their own text is not available.
- **Clicks:** left click, right click (the program's own menu, opened above
  the taskbar at the icon), middle click, double click and the mouse wheel
  are passed to the program. Clicking elsewhere closes the program's menu,
  as it would on X11.

KDE's `xembedsniproxy` does the same job, but Debian and Ubuntu ship it only
inside `plasma-workspace`, which brings most of the Plasma desktop (about 680
packages); `snixembed` works the other way round (StatusNotifierItems for an
X11 tray). `daytona-xembed-proxy` is small: Qt Core and D-Bus, and XCB with
its Composite and Damage extensions.

How clicks get there: Xwayland passes input to an X11 window only while the
compositor's pointer is over one, and over the taskbar it is not, so fake
input (XTEST) cannot reach the icon. The proxy moves the icon's hidden
window under the click, moves the X11 pointer there and sends the program
the pointer entering, the press and release, and the pointer leaving. GTK 3,
which otherwise reads only XInput 2 events, takes core events that are sent
to it, and GTK only takes a click on a window it has seen the pointer enter.
Clicks on Wayland windows never reach X11 programs, so while a program's
menu is open the proxy puts a transparent X11 window under it, over the
screen: a click beside the menu then lands in X11 and the menu's pointer
grab closes it.

Tested with `yad --notification` (GTK 3), a Python `Gtk.StatusIcon` and
Wine 10's Task Manager (its CPU meter): icons show, left click activates,
right click opens the menu above the taskbar, double click restores Task
Manager, and clicking elsewhere closes the menus.

Notifications sent through `org.freedesktop.Notifications` (`notify-send`,
libnotify) are shown as Windows 2000 balloons pointing at the notification
area.

To try both in the dev session, with the desktop running:

```bash
scripts/widget-gallery.sh widgets/desktop/systray
```

```bash
source /tmp/daytona-dev-$(id -u)/session.env
notify-send "Hello" "A test notification"
```
