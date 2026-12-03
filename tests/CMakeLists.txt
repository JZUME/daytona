# SPDX-License-Identifier: GPL-3.0-or-later
function(daytona_add_test name)
    add_executable(${name} ${name}.cpp)
    target_link_libraries(${name} PRIVATE Qt6::Test ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

daytona_add_test(tst_settings daytona-shell-core)
daytona_add_test(tst_inputoptions daytona-shell-core)
daytona_add_test(tst_toplevellist daytona-shell-core)
daytona_add_test(tst_printscreen daytona-shell-core)
daytona_add_test(tst_tasklayout daytona-shell-core)
daytona_add_test(tst_windowmenu daytona-shell-core)
daytona_add_test(tst_windowarranger daytona-shell-core)
daytona_add_test(tst_desktopentry daytona-shell-core)
daytona_add_test(tst_startmenu daytona-shell-core)
daytona_add_test(tst_xdgmenu daytona-shell-core)
daytona_add_test(tst_themefile daytona-theme-core)
daytona_add_test(tst_settingsmigration daytona-theme-core)
daytona_add_test(tst_recentdocuments daytona-shell-core)
daytona_add_test(tst_rundialog daytona-shell-core)
daytona_add_test(tst_screenchooser daytona-shell-core)
set_tests_properties(tst_screenchooser PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_shutdowndialog daytona-shell-core)
set_tests_properties(tst_shutdowndialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_endsession daytona-shell-core)
set_tests_properties(tst_endsession PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
set_tests_properties(tst_rundialog PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
set_tests_properties(tst_recentdocuments PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The inspect command on the sample theme.
add_test(NAME themetool_inspect
    COMMAND daytona-themetool inspect ${CMAKE_CURRENT_SOURCE_DIR}/data/themes/Sample.theme)
set_tests_properties(themetool_inspect PROPERTIES
    PASS_REGULAR_EXPRESSION "ActiveTitle +128   0   0.*Wallpaper: [^\n]*Sample Wallpaper.bmp \\(tile\\)")
set_tests_properties(tst_startmenu PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_bevel daytona-style)
set_tests_properties(tst_bevel PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_clock daytona-shell-core)
set_tests_properties(tst_clock PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_volume daytona-shell-core)
daytona_add_test(tst_systeminfo daytona-shell-core)
set_tests_properties(tst_systeminfo PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_sounds daytona-shell-core)
set_tests_properties(tst_sounds PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_keyboard daytona-shell-core)
target_compile_definitions(tst_keyboard PRIVATE
    DAYTONA_TEST_XKB="${CMAKE_CURRENT_SOURCE_DIR}/data/xkb")
set_tests_properties(tst_keyboard PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_battery daytona-shell-core)
set_tests_properties(tst_battery PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
set_tests_properties(tst_volume PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_startbutton daytona-shell-core)
daytona_add_test(tst_systemlogo daytona-shell-core)
set_tests_properties(tst_startbutton tst_systemlogo PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_styleplugin Qt6::Widgets)
add_dependencies(tst_styleplugin daytona-style-plugin)
set_tests_properties(tst_styleplugin PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_PLUGIN_PATH=${CMAKE_BINARY_DIR}/plugins;QT_STYLE_OVERRIDE=daytona;XDG_CONFIG_HOME=${CMAKE_CURRENT_SOURCE_DIR}/data/config")
daytona_add_test(tst_lockscreen daytona-lock-core)
set_tests_properties(tst_lockscreen PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_colours daytona-style)
set_tests_properties(tst_colours PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Outside a Wayland session with layer-shell, the shell must refuse to start
# rather than show the taskbar as an ordinary window.
# It must exit with status 1 and say why: WILL_FAIL alone also passed a
# crash (and PASS_REGULAR_EXPRESSION ignores the exit status).
add_test(NAME shell_requires_layer_shell
    COMMAND sh -c "out=$(\"$0\" 2>&1); status=$?; echo \"$out\"; test $status -eq 1 && echo \"$out\" | grep -q 'does not support wlr-layer-shell'"
        $<TARGET_FILE:daytona-shell>)
set_tests_properties(shell_requires_layer_shell PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;DBUS_SESSION_BUS_ADDRESS=disabled:")

add_subdirectory(style-preview)
add_subdirectory(smoke)

# The apply command writes colors.ini and records the scheme name.
add_test(NAME themetool_apply
    COMMAND daytona-themetool apply --scheme "High Contrast Black")
set_tests_properties(themetool_apply PROPERTIES
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/themetool-apply;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/themetool-apply/data;LABWC_PID="
    PASS_REGULAR_EXPRESSION "Applied colour scheme 'High Contrast Black' to [^\n]*/themetool-apply/daytona/colors.ini")
daytona_add_test(tst_labwctheme daytona-theme-core)
daytona_add_test(tst_gtktheme daytona-theme-core)
daytona_add_test(tst_xcursor daytona-theme-core)

# Applying a .theme file: the wallpaper is copied and recorded, and what
# Daytona does not support is listed.
add_test(NAME themetool_apply_theme
    COMMAND daytona-themetool apply ${CMAKE_CURRENT_SOURCE_DIR}/data/themes/Sample.theme)
set_tests_properties(themetool_apply_theme PROPERTIES
    ENVIRONMENT "XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/themetool-apply-theme;XDG_DATA_HOME=${CMAKE_CURRENT_BINARY_DIR}/themetool-apply-theme/data;LABWC_PID="
    PASS_REGULAR_EXPRESSION "Wallpaper: [^\n]*/themetool-apply-theme/data/daytona/wallpaper/Sample Wallpaper.bmp \\(tile\\).*Warning: ")
daytona_add_test(tst_desktop daytona-shell-core)
set_tests_properties(tst_desktop PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_desktopicons daytona-shell-core)
set_tests_properties(tst_desktopicons PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Tray icons: a host and test items talking over a private session bus.
add_subdirectory(sni)
add_executable(tst_statusnotifier tst_statusnotifier.cpp sni/testitem.h sni/testmenu.h)
target_include_directories(tst_statusnotifier PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(tst_statusnotifier PRIVATE Qt6::Test daytona-shell-core)
add_test(NAME tst_statusnotifier COMMAND dbus-run-session -- $<TARGET_FILE:tst_statusnotifier>)
set_tests_properties(tst_statusnotifier PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Notification balloons: queue logic, balloon layout and the D-Bus service.
add_executable(tst_notifications tst_notifications.cpp)
target_link_libraries(tst_notifications PRIVATE Qt6::Test daytona-shell-core)
add_test(NAME tst_notifications COMMAND dbus-run-session -- $<TARGET_FILE:tst_notifications>)
set_tests_properties(tst_notifications PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_taskbarplacement daytona-shell-core)
daytona_add_test(tst_quicklaunch daytona-shell-core)
set_tests_properties(tst_taskbarplacement tst_quicklaunch PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_displayproperties daytona-shell-core)
daytona_add_test(tst_screenmode daytona-shell-core)
daytona_add_test(tst_mouseproperties daytona-shell-core)
add_dependencies(tst_mouseproperties daytona-cursor-theme)
target_compile_definitions(tst_mouseproperties PRIVATE
    DAYTONA_CURSOR_ICONS="${CMAKE_BINARY_DIR}/icons")
set_tests_properties(tst_mouseproperties PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
target_compile_definitions(tst_displayproperties PRIVATE
    DAYTONA_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data"
    DAYTONA_THEMETOOL="$<TARGET_FILE:daytona-themetool>")
add_dependencies(tst_displayproperties daytona-themetool)
set_tests_properties(tst_displayproperties PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
daytona_add_test(tst_controlpanel daytona-shell-core)
set_tests_properties(tst_controlpanel PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# Screen lock, screen saver and org.freedesktop.ScreenSaver, on a private bus.
add_executable(tst_screenlock tst_screenlock.cpp)
target_link_libraries(tst_screenlock PRIVATE Qt6::Test daytona-shell-core)
add_test(NAME tst_screenlock COMMAND dbus-run-session -- $<TARGET_FILE:tst_screenlock>)
set_tests_properties(tst_screenlock PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The staged Chicago95 theme and icons: no Windows logo or application icons.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME check_chicago95
    COMMAND Python3::Interpreter -I "${CMAKE_CURRENT_SOURCE_DIR}/check_chicago95.py"
        "${CMAKE_BINARY_DIR}/chicago95")

# Date/Time Properties and the timedated client, against a fake timedated on
# a private bus.
add_executable(tst_datetime tst_datetime.cpp)
target_link_libraries(tst_datetime PRIVATE Qt6::Test daytona-shell-core)
add_test(NAME tst_datetime COMMAND dbus-run-session -- $<TARGET_FILE:tst_datetime>)
set_tests_properties(tst_datetime PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The greeter, against a scripted greetd.
daytona_add_test(tst_greeter daytona-greeter-core)
target_compile_definitions(tst_greeter PRIVATE DAYTONA_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data")
set_tests_properties(tst_greeter PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# The style's controls in every state at 1x and 2x, pixel for pixel against
# data/visual/ (no text, so independent of fonts). See the test for how to
# regenerate the images after an intended change.
daytona_add_test(tst_stylevisual daytona-style)
target_compile_definitions(tst_stylevisual PRIVATE
    DAYTONA_VISUAL_DATA="${CMAKE_CURRENT_SOURCE_DIR}/data/visual")
set_tests_properties(tst_stylevisual PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen;XDG_CONFIG_HOME=${CMAKE_CURRENT_BINARY_DIR}/stylevisual-config;QT_STYLE_OVERRIDE=")

# Loading translations: a small German test catalog and the shipped English
# plurals, built into the test under :/test-i18n.
daytona_add_test(tst_translations daytona-colours)
qt_add_lrelease(tst_translations
    TS_FILES ${PROJECT_SOURCE_DIR}/translations/daytona_en.ts data/i18n/daytona_de.ts
    QM_FILES_OUTPUT_VARIABLE tst_translations_qm)
qt_add_resources(tst_translations test_i18n
    PREFIX /test-i18n BASE ${CMAKE_CURRENT_BINARY_DIR} FILES ${tst_translations_qm})
set_tests_properties(tst_translations PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)
