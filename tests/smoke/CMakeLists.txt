# SPDX-License-Identifier: GPL-3.0-or-later

# Smoke tests start a real headless labwc session against an install of this
# build. They need labwc, grim and wlr-randr at run time.
find_program(LABWC_EXECUTABLE labwc)
find_program(GRIM_EXECUTABLE grim)
find_program(WLR_RANDR_EXECUTABLE wlr-randr)
if(NOT LABWC_EXECUTABLE OR NOT GRIM_EXECUTABLE OR NOT WLR_RANDR_EXECUTABLE)
    message(STATUS "labwc, grim or wlr-randr not found: smoke tests disabled")
    return()
endif()

add_executable(daytona-pixelcheck pixelcheck.cpp)
target_link_libraries(daytona-pixelcheck PRIVATE Qt6::Gui)

add_executable(daytona-smoke-window testwindow.cpp)
target_link_libraries(daytona-smoke-window PRIVATE Qt6::Widgets)

# Holds the left mouse button down (wlrctl can only click).
find_package(Qt6 6.8 REQUIRED COMPONENTS WaylandClient)
pkg_check_modules(SmokeWaylandClient REQUIRED IMPORTED_TARGET wayland-client)
add_library(daytona-smoke-virtual-pointer STATIC)
target_link_libraries(daytona-smoke-virtual-pointer PUBLIC Qt6::WaylandClient PkgConfig::SmokeWaylandClient)
qt_generate_wayland_protocol_client_sources(daytona-smoke-virtual-pointer
    FILES ${PROJECT_SOURCE_DIR}/protocols/wlr-virtual-pointer-unstable-v1.xml)
target_include_directories(daytona-smoke-virtual-pointer PUBLIC ${CMAKE_CURRENT_BINARY_DIR})
add_executable(daytona-smoke-button pointerbutton.cpp)
target_link_libraries(daytona-smoke-button PRIVATE daytona-smoke-virtual-pointer)

# A keyboard with Alt (wlrctl's has none), for key bindings and typing.
pkg_check_modules(SmokeXkbcommon REQUIRED IMPORTED_TARGET xkbcommon)
add_executable(daytona-smoke-keys virtualkeyboard.cpp)
target_link_libraries(daytona-smoke-keys PRIVATE
    Qt6::WaylandClient PkgConfig::SmokeWaylandClient PkgConfig::SmokeXkbcommon)
qt_generate_wayland_protocol_client_sources(daytona-smoke-keys
    FILES ${PROJECT_SOURCE_DIR}/protocols/virtual-keyboard-unstable-v1.xml)
target_include_directories(daytona-smoke-keys PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

# A mouse that stays plugged in between clicks.
add_executable(daytona-smoke-pointer virtualpointer.cpp)
target_link_libraries(daytona-smoke-pointer PRIVATE daytona-smoke-virtual-pointer)

# An X11 program with an XEmbed tray icon, for daytona-xembed-proxy.
pkg_check_modules(SmokeXcb REQUIRED IMPORTED_TARGET xcb)
add_executable(daytona-smoke-xembed-icon xembedicon.cpp)
target_link_libraries(daytona-smoke-xembed-icon PRIVATE PkgConfig::SmokeXcb)

# By default the smoke tests install this build into a private prefix once,
# before any smoke test. With DAYTONA_SMOKE_PREFIX set (CI sets /usr after
# installing the packages it built), they run against that install instead.
set(DAYTONA_SMOKE_PREFIX "" CACHE PATH
    "Run the smoke tests against Daytona installed in this prefix instead of installing the build")
if(DAYTONA_SMOKE_PREFIX)
    set(SMOKE_PREFIX "${DAYTONA_SMOKE_PREFIX}")
    add_test(NAME smoke_install COMMAND ${CMAKE_COMMAND} -E true)
else()
    set(SMOKE_PREFIX "${CMAKE_BINARY_DIR}/smoke-root")
    add_test(NAME smoke_install
        COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR} --prefix ${SMOKE_PREFIX})
endif()
set_tests_properties(smoke_install PROPERTIES FIXTURES_SETUP smoke LABELS smoke)

# daytona_add_smoke_test(NAME SCRIPT): run SCRIPT inside a headless session.
# Each also runs at output scale 2 as NAME_2x.
function(daytona_add_smoke_test name script)
    foreach(scale 1 2)
        set(test ${name})
        if(scale GREATER 1)
            set(test ${name}_${scale}x)
        endif()
        add_test(NAME ${test}
            COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
                ${CMAKE_CURRENT_SOURCE_DIR}/${script})
        set_tests_properties(${test} PROPERTIES
            FIXTURES_REQUIRED smoke
            LABELS smoke
            TIMEOUT 90
            ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:$ENV{PATH};DAYTONA_SMOKE_SCALE=${scale}")
    endforeach()
endfunction()

daytona_add_smoke_test(smoke_window smoke_window.sh)
daytona_add_smoke_test(smoke_taskbar smoke_taskbar.sh)
daytona_add_smoke_test(smoke_taskbuttons smoke_taskbuttons.sh)
daytona_add_smoke_test(smoke_taskdialog smoke_taskdialog.sh)
daytona_add_smoke_test(smoke_taskbar_drag smoke_taskbar_drag.sh)
daytona_add_smoke_test(smoke_arrange smoke_arrange.sh)
daytona_add_smoke_test(smoke_taskbar_toolbars smoke_taskbar_toolbars.sh)
daytona_add_smoke_test(smoke_startmenu smoke_startmenu.sh)
daytona_add_smoke_test(smoke_desktop_icons smoke_desktop_icons.sh)
# the Effects tab's Use large icons, followed while the shell runs.
daytona_add_smoke_test(smoke_large_icons smoke_large_icons.sh)
# XEmbed tray icons through daytona-xembed-proxy; skipped without Xwayland.
daytona_add_smoke_test(smoke_xembed smoke_xembed.sh)
set_tests_properties(smoke_xembed smoke_xembed_2x PROPERTIES SKIP_RETURN_CODE 77)
# The bevelled frame comes from Daytona's labwc patch, so needs that build.
if(DAYTONA_BUILD_LABWC)
    daytona_add_smoke_test(smoke_frame smoke_frame.sh)
    # So do Windows 98 style gradient title bars.
    daytona_add_smoke_test(smoke_title_gradient smoke_title_gradient.sh)
endif()
# The desktop icons stay whole after the screen changes from 100% to 200% at
# the same size in pixels. Runs once: the test sets the scale itself.
add_test(NAME smoke_desktop_rescale
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
        ${CMAKE_CURRENT_SOURCE_DIR}/smoke_desktop_rescale.sh)
set_tests_properties(smoke_desktop_rescale PROPERTIES
    FIXTURES_REQUIRED smoke
    LABELS smoke
    TIMEOUT 90
    ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:$ENV{PATH}")

# A screen's saved font size is applied at login. Runs once: the test sets
# the scale itself, so the harness leaves the output alone.
add_test(NAME smoke_screen_scale
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
        ${CMAKE_CURRENT_SOURCE_DIR}/smoke_screen_scale.sh)
set_tests_properties(smoke_screen_scale PROPERTIES
    FIXTURES_REQUIRED smoke
    LABELS smoke
    TIMEOUT 90
    ENVIRONMENT "DAYTONA_SMOKE_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/screen-scale.ini")

# Daytona's GTK settings stay in the Daytona session (issue #47): an older
# Daytona's values move out of the user's settings.ini at start-up, and a
# colour scheme leaves that file and GSettings alone.
add_test(NAME smoke_gtk_settings
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
        ${CMAKE_CURRENT_SOURCE_DIR}/smoke_gtk_settings.sh)
set_tests_properties(smoke_gtk_settings PROPERTIES
    FIXTURES_REQUIRED smoke
    LABELS smoke
    TIMEOUT 90
    ENVIRONMENT "DAYTONA_SMOKE_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/gtk-settings/daytona.ini;DAYTONA_SMOKE_GTK=${CMAKE_CURRENT_SOURCE_DIR}/gtk-settings/gtk-3.0")

# A saved monitor arrangement, switched-off screen and primary monitor are
# restored at login, with three outputs.
add_test(NAME smoke_screen_layout
    COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
        ${CMAKE_CURRENT_SOURCE_DIR}/smoke_screen_layout.sh)
set_tests_properties(smoke_screen_layout PROPERTIES
    FIXTURES_REQUIRED smoke
    LABELS smoke
    TIMEOUT 90
    ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:$ENV{PATH};DAYTONA_SMOKE_OUTPUTS=3;DAYTONA_SMOKE_CONFIG=${CMAKE_CURRENT_SOURCE_DIR}/screen-layout.ini")

# XDG autostart: labwc's autostart runs dex once the shell's tray is up.
find_program(DEX_EXECUTABLE dex)
find_program(GDBUS_EXECUTABLE gdbus)
if(DEX_EXECUTABLE AND GDBUS_EXECUTABLE)
    add_test(NAME smoke_autostart
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
            ${CMAKE_CURRENT_SOURCE_DIR}/smoke_autostart.sh)
    set_tests_properties(smoke_autostart PROPERTIES
        FIXTURES_REQUIRED smoke
        LABELS smoke
        TIMEOUT 90
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:$<TARGET_FILE_DIR:daytona-sni-test-item>:${CMAKE_CURRENT_SOURCE_DIR}/autostart/bin:$ENV{PATH};DAYTONA_SMOKE_AUTOSTART=${CMAKE_CURRENT_SOURCE_DIR}/autostart")
else()
    message(STATUS "dex or gdbus not found: autostart smoke test disabled")
endif()

# D-Bus-activated programs get the theme variables (labwc autostart).
find_program(DBUS_UPDATE_ACTIVATION_ENVIRONMENT_EXECUTABLE dbus-update-activation-environment)
if(GDBUS_EXECUTABLE AND DBUS_UPDATE_ACTIVATION_ENVIRONMENT_EXECUTABLE)
    add_test(NAME smoke_activation_env
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
            ${CMAKE_CURRENT_SOURCE_DIR}/smoke_activation_env.sh)
    set_tests_properties(smoke_activation_env PROPERTIES
        FIXTURES_REQUIRED smoke
        LABELS smoke
        TIMEOUT 90
        ENVIRONMENT "DAYTONA_SMOKE_ACTIVATION=1;XDG_DATA_DIRS=${CMAKE_CURRENT_SOURCE_DIR}/activation:/usr/local/share:/usr/share")
else()
    message(STATUS "gdbus or dbus-update-activation-environment not found: activation smoke test disabled")
endif()

# Pointer tests drive a virtual pointer with wlrctl.
find_program(WLRCTL_EXECUTABLE wlrctl)
if(WLRCTL_EXECUTABLE)
    daytona_add_smoke_test(smoke_startmenu_hover smoke_startmenu_hover.sh)
    # A right click on a program gives its menu; Programs comes from the
    # test's own menu file, with one program in it.
    daytona_add_smoke_test(smoke_startmenu_context smoke_startmenu_context.sh)
    set_property(TEST smoke_startmenu_context smoke_startmenu_context_2x APPEND PROPERTY ENVIRONMENT
        "XDG_MENU_PREFIX=smoke-"
        "XDG_CONFIG_DIRS=${CMAKE_CURRENT_SOURCE_DIR}/programs/xdg:/etc/xdg"
        "XDG_DATA_DIRS=${CMAKE_CURRENT_SOURCE_DIR}/programs/share:/usr/local/share:/usr/share")
    daytona_add_smoke_test(smoke_pointer smoke_pointer.sh)
    # Clicks on taskbar buttons, checked against the compositor's window
    # states, and the Run dialog driven by mouse and keyboard.
    daytona_add_smoke_test(smoke_taskbar_click smoke_taskbar_click.sh)
    daytona_add_smoke_test(smoke_rundialog smoke_rundialog.sh)
# Mouse and Keyboard Properties' options in labwc's rc.xml.
daytona_add_smoke_test(smoke_input_options smoke_input_options.sh)
    # labwc's key bindings for the shell, pressed on a virtual keyboard.
    daytona_add_smoke_test(smoke_keybindings smoke_keybindings.sh)
    # Pressed caption buttons come from Daytona's labwc patch.
    if(DAYTONA_BUILD_LABWC)
        daytona_add_smoke_test(smoke_caption_pressed smoke_caption_pressed.sh)
    endif()
else()
    message(STATUS "wlrctl not found: pointer smoke tests disabled")
endif()

# The screen saver and Lock Workstation, through swayidle and daytona-lock.
find_program(SWAYIDLE_EXECUTABLE swayidle)
if(WLRCTL_EXECUTABLE AND SWAYIDLE_EXECUTABLE)
    daytona_add_smoke_test(smoke_screensaver smoke_screensaver.sh)
    # The lock holds when the locker is killed or the shell exits.
    daytona_add_smoke_test(smoke_lock_crash smoke_lock_crash.sh)
    # Unlocking with a real password through PAM; skipped unless
    # DAYTONA_SMOKE_PASSWORD holds the session user's password.
    daytona_add_smoke_test(smoke_lock_password smoke_lock_password.sh)
    set_tests_properties(smoke_lock_password smoke_lock_password_2x PROPERTIES
        SKIP_RETURN_CODE 77)
else()
    message(STATUS "wlrctl or swayidle not found: screen saver smoke test disabled")
endif()

# The shell is started again when it crashes, and its output is kept in
# the log file (nojournal/ stands in for a systemd-cat without a journal).
if(GDBUS_EXECUTABLE)
    add_test(NAME smoke_shell_restart
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 60
            ${CMAKE_CURRENT_SOURCE_DIR}/smoke_shell_restart.sh)
    set_tests_properties(smoke_shell_restart PROPERTIES
        FIXTURES_REQUIRED smoke
        LABELS smoke
        TIMEOUT 90
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:${CMAKE_CURRENT_SOURCE_DIR}/nojournal:$ENV{PATH}")
else()
    message(STATUS "gdbus not found: shell restart smoke test disabled")
endif()
# After 5 crashes in a minute it is not started again, and a message offers
# Retry. The restarts wait 18 seconds in all, so this one gets longer.
if(WLRCTL_EXECUTABLE)
    add_test(NAME smoke_shell_give_up
        COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run-session.sh ${SMOKE_PREFIX} 90
            ${CMAKE_CURRENT_SOURCE_DIR}/smoke_shell_give_up.sh)
    set_tests_properties(smoke_shell_give_up PROPERTIES
        FIXTURES_REQUIRED smoke
        LABELS smoke
        TIMEOUT 120
        ENVIRONMENT "PATH=$<TARGET_FILE_DIR:daytona-pixelcheck>:${CMAKE_CURRENT_SOURCE_DIR}/nojournal:$ENV{PATH}")
endif()

# Print Screen, through grim and wl-clipboard.
find_program(WL_PASTE_EXECUTABLE wl-paste)
if(WL_PASTE_EXECUTABLE)
    daytona_add_smoke_test(smoke_printscreen smoke_printscreen.sh)
else()
    message(STATUS "wl-paste not found: Print Screen smoke test disabled")
endif()

# One session at a time, even under ctest -j: the tests wait a fixed time for
# what they check, and several software-rendered sessions at once (at 2x
# especially) made them fail for lack of CPU, not because of a fault.
get_property(smoke_tests DIRECTORY PROPERTY TESTS)
set_tests_properties(${smoke_tests} PROPERTIES RESOURCE_LOCK daytona-smoke-session)
