# Testing Daytona

Daytona has four kinds of checks. This page says what each one covers, what it cannot see, and
what is left to a person to check before a release.

| Kind | Where | What it proves |
|---|---|---|
| Unit and widget tests (`tests/tst_*.cpp`) | `ctest -LE smoke`; run in every package build | A class or dialog behaves as specified, drawn offscreen, with stand-ins for system services on a private D-Bus bus |
| Smoke tests (`tests/smoke/`) | `ctest -L smoke`; run by CI on amd64 against the packages it has just built | The installed desktop works in a real headless labwc session: what is on screen, and what happens when keys are pressed and the mouse is clicked |
| Visual regression (`tests/tst_stylevisual.cpp`) | `ctest -LE smoke`; every package build | The Daytona style draws each control in each state exactly as in the reference images in `tests/data/visual/` |
| Manual QA (the checklist below) | A person, on real hardware, before a release | Everything that needs real hardware, real system services or a human eye |

A feature is **tested** only if an automated check would fail when it breaks. Anything else on
this page is **assumed**: it worked when it was written and checked by hand, and nothing notices
if it stops working.

## Running the tests

```bash
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build -LE smoke          # unit and widget tests
ctest --test-dir build -L smoke           # smoke tests (see README.md for the tools they need)
```

Smoke tests run one session at a time even under `ctest -j` (they share a `RESOURCE_LOCK`):
several software-rendered sessions at once made them fail for lack of CPU.

`smoke_lock_password` unlocks the lock screen with a real password through PAM. It is skipped
unless `DAYTONA_SMOKE_PASSWORD` holds the password of the user running the tests. CI gives root a
random password in its throwaway container. Do not set it for an account that matters.

### Visual regression

`tst_stylevisual` draws each control the Daytona style paints (buttons, check boxes, radio
buttons, frames, scroll bars, combo and spin boxes, sliders, progress bars, tabs, headers, arrows,
title bar buttons and more) in each state (normal, hover, pressed, on, disabled, focused) at 1×
and 2×, and compares every pixel with `tests/data/visual/`. It draws no text, so the images do not
depend on the installed fonts. That is what keeps it from being the brittle whole-image
comparison AGENT.md warns against. It runs offscreen in a fraction of a second.

When a change to the style is meant to change how something looks, regenerate the images and look
at the changed ones before committing them:

```bash
DAYTONA_UPDATE_VISUAL=1 ctest --test-dir build -R tst_stylevisual
git diff --stat tests/data/visual/
```

On a failure, the test names the image, how many pixels changed, where, and in which states. It
saves the drawn image and a diff (changed pixels in red) in `build/tests/visual-failures/`.

The shell's own windows (taskbar, Start menu, dialogs) are not compared as whole images, because
they contain text. The smoke tests check chosen pixels of them instead.

### Helpers for smoke tests

| Helper | What it does |
|---|---|
| `wait_for_pixels` (`lib.sh`) | Screenshots until the given logical pixels have the given colours |
| `click X Y` (`lib.sh`) | Clicks at a logical position with `daytona-smoke-pointer` |
| `daytona-smoke-keys` | A virtual keyboard: `ctrl+alt+Delete`, `alt+F4`, `super+l`, `text:...`, `Return` |
| `window_exists` / `window_focused` / `window_minimized` (`lib.sh`) | What the compositor reports about a window, by exact title (`wlrctl toplevel`) |
| `session_shell`, `shell_children NAME` (`lib.sh`) | This session's `daytona-shell` and the programs it started, never another session's or a zombie |
| `daytona-smoke-window --title NAME` | A window with a known title and a magenta client area; `--drag` starts a drag of text when pressed, `--drop FILE` writes text dropped on it to FILE |
| `daytona-smoke-pointer W H` | A pointer kept for a whole script: `move`, `click`, `press`/`release` (for drags) and `sleep` lines on its standard input |

Prefer checking an outcome another program can see (the compositor's window state, a file that a
command created, a process that exited) over checking the shell's own idea of it.

## Audit of the tests (November 2026)

What was found when the existing tests were reviewed, and what was done about it.

### False confidence (a test that passes when the feature is broken)

* **Enter in the Run dialog.** The unit tests called `RunDialog::accept()` directly, so nothing
  pressed Enter. Qt's inline completer took the first Enter on the offered last command, so Enter
  had to be pressed twice. The new smoke test found it. The completer is gone (NT had none), and
  `tst_rundialog` now presses Enter.
* **`shell_requires_layer_shell`** used `WILL_FAIL`, which also passes a crash. It now needs exit
  status 1 and the message.
* **`smoke_screen_layout`** checked that the shell survived with `pgrep -x daytona-shell`, which
  also matches another session's shell or an exited shell nobody reaped (CI's container never
  reaps them). **`smoke_screensaver`** read any `swayidle` on the machine. Both now look only at
  this session's processes.
* **Lock screen.** `smoke_screensaver` checked that the lock screen covers the taskbar, but never
  unlocked. The password check (PAM) and the crash takeover described in AGENT.md were not tested
  at all.

### Gaps that now have tests

| Test | Covers |
|---|---|
| `smoke_taskbar_click` | Clicking the active window's button minimises it, a second click restores it, and another button activates its window. Alt+F4 closes a window and its button goes. Window states come from the compositor. |
| `smoke_keybindings` | labwc's bindings in `labwc/rc.xml`, pressed on a keyboard: Ctrl+Esc, Esc, the Windows key alone, Win+Pause, Print Screen, Win+L. Other tests run `daytona-shell --option` directly and skip the binding. |
| `smoke_rundialog` | Start > Run... runs a command line; a missing program gives the warning and keeps the dialog; Enter alone runs the last command again; the program gets an activation token (`XDG_ACTIVATION_TOKEN`, `DESKTOP_STARTUP_ID`). |
| `smoke_input_options` | Mouse and Keyboard Properties' options in `daytona.ini` become a block in labwc's `rc.xml` (`daytona-shell --labwc-rc`); labwc starts and reconfigures with it without errors. |
| `smoke_lock_crash` | A second lock request starts no second locker. If `daytona-lock` is killed, the taskbar never shows and a new locker takes over. If the shell exits, the lock holds. |
| `smoke_shell_restart` | A crashed shell (SIGSEGV) is started again: the taskbar comes back, one shell owns `io.soupbowl.Daytona.Shell`, the notification, tray and screen saver names again, and the crash and the shell's own messages are in its log file. |
| `smoke_shell_give_up` | After 5 crashes within a minute the shell is not started again; a message names the log file, and Retry starts the shell. Takes about 30 seconds. |
| `smoke_lock_password` | Keys typed at Workstation Locked do nothing, even the right password. A wrong password keeps the session locked. The right one unlocks it, and the session can be locked again. Real PAM, real password. |

### Redundancy

* `tst_sanity` only checked that the version string was not empty; removed.
* `smoke_window` overlaps `smoke_taskbar` and `smoke_title_gradient`, but it is the only check of
  the title bar with an unpatched labwc, and costs about a second. Kept.
* Every `daytona_add_smoke_test` runs twice (1× and 2×). That doubles the time, but scale bugs
  have been common (the pointer size, desktop icon flicker), so it is kept.

### Known limits of the smoke tests

* They check chosen pixels, not whole images. That is deliberate: whole screenshots change with
  fonts and the clock. A wrong colour elsewhere on screen goes unnoticed, unless it comes from the
  style, which `tst_stylevisual` compares in full.
* They run on `WLR_BACKENDS=headless` with the pixman renderer: no GPU, no DRM, no real input
  devices, no hotplug.
* Only amd64 runs them. arm64 builds and runs the unit tests only.
* Text is never read from the screen, so labels, translations and truncation are not tested.

## What is tested, and what is assumed

**E2E** means a smoke test in a real session. **Unit** means a widget or class test, offscreen, with
stand-ins. **Assumed** means nothing automated: see the manual checklist.

| Area | Status | Notes |
|---|---|---|
| Taskbar along the bottom, maximised windows stop above it | E2E | `smoke_taskbar` |
| Taskbar buttons: one per window, pressed when active, dialogs share the owner's | E2E | `smoke_taskbuttons`, `smoke_taskdialog` |
| Taskbar buttons: click to minimise, restore, activate | E2E | `smoke_taskbar_click` |
| Drag held over a taskbar button brings its window forward; the drop lands in that window; a short hover or a release on the button does nothing; an auto-hidden taskbar shows for a drag | E2E + unit | `smoke_taskbar_drag` (drags from a Wayland Qt window), `tst_taskbarplacement`; drags from X11 programs through Xwayland and from file managers are **assumed** |
| Taskbar button right-click menu (Restore, Minimize, Maximize, Close) | Unit | `tst_windowmenu`; never clicked in a session |
| Taskbar menu: Cascade, Tile, Minimize All and Undo (patched labwc) | E2E + unit | `smoke_arrange`, `tst_windowarranger` |
| Moving and resizing the taskbar (unlocked) | Unit | `tst_taskbarplacement`; dragging is **assumed** |
| Quick Launch: on/off from the menu and Taskbar Properties, seeding from `mimeapps.list`, order, adding (drop, Add Program..., the Start menu), moving, deleting, Properties, the » overflow, vertical layout | Unit | `tst_quicklaunch`, `tst_startmenu`; real drags from the Start menu and file managers, launching, the Add Program... dialog and right clicks in the » menu are **assumed** |
| Start menu: open/close by button, key, Ctrl+Esc, Esc, Windows key | E2E | `smoke_startmenu`, `smoke_keybindings` |
| Start menu: submenus on hover | E2E | `smoke_startmenu_hover` |
| Start menu: a right click on a program opens its menu (and does not start it); its Open starts it | E2E + unit | `smoke_startmenu_context`, `tst_startmenu` (items, Add to Quick Launch, Delete's `NoDisplay` copy, Add to Desktop's copy); Delete, Add to Desktop and Properties chosen in a session are **assumed** |
| Start menu Programs from the menu spec, flat list | Unit | `tst_xdgmenu`, `tst_startmenu`; launching a program from it is **assumed** |
| Launching: Exec, D-Bus activation (`DBusActivatable`), activation tokens | Unit + E2E | `tst_desktopentry` (message, fallback to Exec, environment), `smoke_rundialog` (token from labwc); a running single-instance app raising its window is **assumed** |
| Documents (recent files) | Unit | `tst_recentdocuments` |
| Run dialog | E2E + unit | `smoke_rundialog`, `tst_rundialog`; Browse... is **assumed** |
| Shut Down dialog choices | Unit | `tst_shutdowndialog`; actually logging off, shutting down or restarting is **assumed** |
| Close programs before Log off / Shut down | Unit | `tst_endsession` with a stand-in program list |
| Desktop colour, wallpaper modes | E2E (colour), unit (modes) | `smoke_taskbar`, `tst_desktop` |
| Desktop icons appear and go with files | E2E | `smoke_desktop_icons`, `smoke_desktop_rescale` |
| Effects: Use large icons (48 pixels on a 91-pixel grid, back again) | E2E + unit | `smoke_large_icons`, `tst_desktopicons` |
| Desktop icons: arrange, rename, cut/copy/paste, shortcuts, Recycle Bin | Unit | `tst_desktopicons`; dragging, double-click and the menus in a session are **assumed** |
| Window frames, pressed caption buttons, gradient title bars (patched labwc) | E2E | `smoke_frame`, `smoke_caption_pressed`, `smoke_title_gradient` |
| Alt+F4 | E2E | `smoke_taskbar_click` |
| Alt+Tab, Alt+Space window menu | Assumed | labwc features, configured in `rc.xml` |
| Mouse pointer size at each scale | E2E | `smoke_pointer` |
| Notification area icons (StatusNotifierItem) | E2E + unit | `smoke_autostart`, `tst_statusnotifier` |
| XEmbed tray icons and clicks | E2E | `smoke_xembed` (skipped without Xwayland) |
| Notification balloons | Unit | `tst_notifications` (real D-Bus service, private bus); placement on screen **assumed** |
| Clock | Unit | `tst_clock` |
| Volume icon and pop-up | Unit | `tst_volume`; real PipeWire, keys and mixer **assumed** |
| Battery icon, low battery balloons | Unit | `tst_battery`; real UPower **assumed** |
| Input locale icon and layout switching | Unit | `tst_keyboard`; real typing in another layout **assumed** |
| Network icon (nm-applet) | E2E (stand-in) | `smoke_autostart` checks one `nm-applet --indicator` starts; real NetworkManager **assumed** |
| XDG autostart, keyring daemon start | E2E | `smoke_autostart` |
| Theme variables for D-Bus-activated programs | E2E | `smoke_activation_env` |
| Screen saver start and end | E2E | `smoke_screensaver` |
| Screen saver after real idle, lock before sleep, logind Lock | Unit | `tst_screenlock` with stand-ins; **assumed** in a session |
| Lock Workstation, unlock with password, wrong password | E2E | `smoke_lock_password`, `smoke_keybindings` (Win+L) |
| Lock survives locker crash and shell exit | E2E | `smoke_lock_crash` |
| Shell restarted after a crash, D-Bus names taken again, output in the log file | E2E | `smoke_shell_restart` |
| Shell not restarted after 5 crashes in a minute, message names the log, Retry | E2E | `smoke_shell_give_up`; Log Off and the journal (`systemd-cat`) are **assumed** |
| Lock screen dialogs and Ctrl+Alt+Delete logic | Unit | `tst_lockscreen` with a stand-in password check |
| Lock with several monitors, monitor added while locked | Unit | `tst_lockscreen`; **assumed** in a session |
| Print Screen and Alt+Print Screen | E2E | `smoke_printscreen`, `smoke_keybindings` |
| Display Properties: saved scale, arrangement, primary monitor at login | E2E | `smoke_screen_scale`, `smoke_screen_layout` |
| Display Properties dialog, Apply/keep-changes countdown | Unit | `tst_displayproperties` with a stand-in compositor |
| Appearance item editor: Item list, Color, Color 2, Text Color, clicking the preview, 3D shades | Unit | `tst_displayproperties`; the colour list pop-up and Other... (colour dialog) are **assumed** |
| Appearance item fonts: Font, Size, Bold, Italic; saved in schemes and `colors.ini`; the style setting menu, message box and tooltip fonts; labwc's rc.xml block | Unit | `tst_displayproperties`, `tst_themefile`, `tst_colours`; labwc drawing the fonts and the desktop icon font in a session are **assumed** |
| Schemes: Save As..., Delete, applying an unsaved edited scheme | Unit | `tst_displayproperties` (runs the real theme tool), `tst_themefile` |
| Menus drawn in the scheme's Menu and MenuText colours | Unit | `tst_colours` |
| Effects: Show window contents while dragging | Unit | `tst_displayproperties` (labwc's `rc.xml` is rewritten), `labwcRc`; labwc actually resizing as an outline, and `daytona-session --labwc-rc` at log on, are **assumed** |
| Effects: Smooth edges of screen fonts | Unit | `tst_displayproperties` (the fontconfig file); `FONTCONFIG_FILE` at the next log on and how text looks are **assumed** |
| Colour schemes, `.theme` files, labwc/GTK/cursor themes | Unit + E2E | `tst_themefile`, `tst_labwctheme`, `tst_gtktheme`, `tst_xcursor`, `themetool_*`; the look of GTK and third-party Qt apps is **assumed** |
| Daytona Qt style: every control in every state, 1× and 2× | Visual + unit | `tst_stylevisual` (reference images), `tst_bevel`, `tst_colours`, `tst_styleplugin`; text and fonts are **assumed** |
| Control Panel listing | Unit | `tst_controlpanel`; opening each applet is **assumed** |
| Date/Time Properties | Unit | `tst_datetime` with a stand-in timedated; real timedated and polkit **assumed** |
| Keyboard, Mouse, Sounds, Taskbar, System Properties | Unit | `tst_keyboard`, `tst_mouseproperties`, `tst_sounds`, `tst_systeminfo`, `tst_systemlogo`; changes reaching the sound server **assumed** |
| Mouse Buttons, Motion and Touchpad, Keyboard Speed | Unit + E2E | `tst_inputoptions` (rc.xml block, settings, touchpad detection), `tst_mouseproperties`, `tst_keyboard`, `smoke_input_options`; their effect on real devices (no input devices in the headless session) is **assumed** |
| Event sounds playing | Assumed | Needs a sound server |
| Login greeter | Unit | `tst_greeter` with a scripted greetd; a real greetd login is **assumed** |
| Translations: loading a catalog for the language, English plurals without one, Qt's own buttons | Unit | `tst_translations` with a test German catalog (Qt's part skipped without `qt6-translations-l10n`); the programs showing translated text is **assumed** (no translation ships yet) |
| polkit agent (lxqt-policykit) prompts | Assumed | Third-party; started by autostart |
| File manager, Find, My Computer, Recycle Bin | Assumed | PCManFM-Qt; Daytona only starts it |

## Manual QA checklist

Run before a release, on a real Debian 13 machine (or VM with a GPU), logged in through the
greeter or a display manager. Tick each item; anything that fails gets an issue. Items are grouped
by what they need.

### Session start and end

- [ ] Log on (greeter or display manager): the desktop appears with taskbar, icons and tray; the log on sound plays.
- [ ] The keyring is unlocked at log on (an app that saves a password does not ask for the keyring password).
- [ ] Start > Shut Down > Log off with an unsaved document open in an app: the app asks to save; Cancel keeps the session.
- [ ] Log off, Shut down and Restart each do what they say.
- [ ] Greeter: wrong password shows the error; Session... lists Daytona and other sessions; Shut Down... works.
- [ ] Greeter: an expired password asks for a new one.

### Hardware and system services

- [ ] Two real monitors: arrange them in Display Properties, Apply, keep; log off and on, and the arrangement stays.
- [ ] Unplug and replug a monitor: windows and the taskbar move to a screen that is still there.
- [ ] Change resolution and Font Size (scale); the "keep these settings" countdown reverts if not confirmed.
- [ ] Volume keys change the volume and the tray icon follows; mute shows the muted icon; the pop-up slider works; double-click opens the mixer.
- [ ] Laptop: battery icon and tooltip follow the charge; unplugging the charger updates it; the low battery balloon appears.
- [ ] Brightness keys change the screen brightness.
- [ ] Stand by (suspend) and resume: the session is locked on resume, and unlocks with the password.
- [ ] Hibernate, where the system supports it.
- [ ] Network icon: connect to a Wi-Fi network, the password prompt appears, and the icon shows the connection.
- [ ] Date/Time Properties: changing the time zone asks for the administrator password (polkit) and the clock follows.
- [ ] An administrator action (for example in Synaptic) shows the polkit password prompt.

### Input

- [ ] Keyboard Properties: add a second layout, switch with the tray indicator and with the key combination; typing follows.
- [ ] Mouse Properties: pointer speed, double-click speed and left-handed buttons take effect at once, in labwc's title bars and in Qt and GTK apps started afterwards; on a laptop, the Touchpad tab's tap to click and reverse scrolling too. Log off and on: they are kept.
- [ ] Keyboard Properties, Speed: a short repeat delay and fast rate show in the test box after Apply; the cursor blink rate (None too) applies to Qt and GTK apps started afterwards.
- [ ] Alt+Tab switches windows; Alt+Space opens the window menu.
- [ ] Taskbar button right-click: Restore, Minimize, Maximize and Close work.
- [ ] Untick Lock the Taskbar (right-click the taskbar), drag it to each edge and resize it; lock it again.
- [ ] Right-click a program in Start > Programs: Add to Desktop puts its icon on the desktop, Add to Quick Launch adds it to the toolbar, Delete (Yes) removes it from the menu, Properties shows its command.
- [ ] Right-click empty Quick Launch space: Add Program... adds the chosen program, Open Folder opens the folder. Right-click a shortcut in the » menu: its menu opens, and nothing starts.

### Lock and screen saver

- [ ] Leave the machine idle past the screen saver wait: the screen saver starts; moving the mouse ends it (and asks for the password if the screen saver is password protected).
- [ ] Playing a video in a browser or player prevents the screen saver (idle inhibit).
- [ ] Lock with two monitors: both are covered, and the dialog is on one of them.
- [ ] With `DisableCtrlAltDelete=true`: locking opens straight on Unlock Workstation.

### Desktop and apps

- [ ] Double-click My Computer, Network Neighborhood and Recycle Bin: each opens in the file manager.
- [ ] Drag desktop icons to new places; they stay after logging off and on.
- [ ] Drag a file from the file manager and hold it over a minimised window's taskbar button: the window comes forward and the file can be dropped into it. Try the same from an X11 app (for example under Wine) and with Auto hide on.
- [ ] Right-click the desktop: Arrange Icons, Line up Icons, Paste, New > Folder and Properties work.
- [ ] Start > Programs: launch an app from a program group; it appears with its own icon.
- [ ] Launch a single-instance app (gnome-text-editor) twice from the Start menu, with another window focused in between: the second launch brings its window to the front.
- [ ] Start > Find: opens the file manager's search.
- [ ] Start > Documents: lists files recently opened.
- [ ] Run > Browse...: the file dialog opens and the chosen file fills the box.
- [ ] Control Panel: every applet opens.
- [ ] `notify-send` and a real app (for example a download finishing) show a balloon above the tray; clicking it or waiting closes it.
- [ ] A GTK 2 app has the Chicago95 look; a GTK 3 app is readable; a third-party Qt app uses the Daytona style.
- [ ] An XEmbed tray icon (Wine, an old GtkStatusIcon app) shows and responds to left and right clicks.
- [ ] Event sounds play for message boxes and balloons; Sounds Properties can change them.
- [ ] Apply a Windows `.theme` file in Display Properties: colours, wallpaper and title bars change everywhere, including window frames.
- [ ] Appearance: click the Menu in the preview, change its Color, Apply: the Start menu, taskbar menus and the window menu (labwc) all change. Save As... a name, open Display Properties again and the scheme is listed and selected.
- [ ] Effects: untick Show window contents while dragging, Apply: resizing a window shows an outline (moving stays live, a labwc limit). Log off and on: still an outline.
- [ ] Effects: untick Smooth edges of screen fonts, Apply, log off and on: text in the shell, Qt and GTK apps and window titles is not antialiased.

### HiDPI

- [ ] At 150% and 200%, the taskbar, Start menu, dialogs, frames and pointer are sharp and the right size.
