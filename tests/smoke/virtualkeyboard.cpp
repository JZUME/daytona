// SPDX-License-Identifier: GPL-3.0-or-later

// A keyboard for smoke tests: presses keys through the compositor, as a real
// keyboard does, so key bindings (labwc's rc.xml) and focused windows get
// them. wlrctl's keyboard has no Alt, so it cannot press Alt+F4 or
// Ctrl+Alt+Delete. Each argument is one of:
//     KEY               an xkb key name: Return, Escape, F4, l, Super_L...
//     MOD+...+KEY       KEY with modifiers held: ctrl, alt, shift, super
//     text:STRING       types STRING, character by character (US layout)
//     sleep:MS          waits MS milliseconds
//
//     daytona-smoke-keys ctrl+alt+Delete text:secret Return

#include "wayland-virtual-keyboard-unstable-v1-client-protocol.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <vector>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

namespace {

zwp_virtual_keyboard_manager_v1 *manager = nullptr;
wl_seat *seat = nullptr;

void global(void *, wl_registry *registry, uint32_t name, const char *interface, uint32_t)
{
    if (std::strcmp(interface, zwp_virtual_keyboard_manager_v1_interface.name) == 0)
        manager = static_cast<zwp_virtual_keyboard_manager_v1 *>(
            wl_registry_bind(registry, name, &zwp_virtual_keyboard_manager_v1_interface, 1));
    else if (std::strcmp(interface, wl_seat_interface.name) == 0 && !seat)
        seat = static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
}

void globalRemove(void *, wl_registry *, uint32_t) { }

const wl_registry_listener registryListener = { global, globalRemove };

uint32_t now()
{
    timespec ts {};
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return uint32_t(ts.tv_sec * 1000 + ts.tv_nsec / 1000000);
}

void pause(unsigned ms)
{
    timespec ts { time_t(ms / 1000), long(ms % 1000) * 1000000 };
    nanosleep(&ts, nullptr);
}

struct Key
{
    xkb_keycode_t code = 0;
    bool shift = false;
};

class Keyboard
{
public:
    Keyboard(wl_display *display, zwp_virtual_keyboard_v1 *keyboard, xkb_keymap *keymap)
        : m_display(display)
        , m_keyboard(keyboard)
        , m_keymap(keymap)
        , m_state(xkb_state_new(keymap))
    {
    }
    ~Keyboard() { xkb_state_unref(m_state); }

    // The key (and whether Shift is needed) that gives keysym on the
    // first layout, or a code of 0.
    Key find(xkb_keysym_t keysym) const
    {
        for (xkb_keycode_t code = xkb_keymap_min_keycode(m_keymap);
            code <= xkb_keymap_max_keycode(m_keymap); ++code) {
            for (xkb_level_index_t level = 0; level < 2; ++level) {
                const xkb_keysym_t *syms = nullptr;
                const int count = xkb_keymap_key_get_syms_by_level(m_keymap, code, 0, level, &syms);
                for (int i = 0; i < count; ++i) {
                    if (syms[i] == keysym)
                        return { code, level == 1 };
                }
            }
        }
        return {};
    }

    void press(xkb_keycode_t code) { send(code, true); }
    void release(xkb_keycode_t code) { send(code, false); }

private:
    void send(xkb_keycode_t code, bool down)
    {
        // Wayland key codes are evdev codes: xkb's less 8.
        zwp_virtual_keyboard_v1_key(m_keyboard, now(), code - 8,
            down ? WL_KEYBOARD_KEY_STATE_PRESSED : WL_KEYBOARD_KEY_STATE_RELEASED);
        xkb_state_update_key(m_state, code, down ? XKB_KEY_DOWN : XKB_KEY_UP);
        zwp_virtual_keyboard_v1_modifiers(m_keyboard,
            xkb_state_serialize_mods(m_state, XKB_STATE_MODS_DEPRESSED),
            xkb_state_serialize_mods(m_state, XKB_STATE_MODS_LATCHED),
            xkb_state_serialize_mods(m_state, XKB_STATE_MODS_LOCKED),
            xkb_state_serialize_layout(m_state, XKB_STATE_LAYOUT_EFFECTIVE));
        wl_display_roundtrip(m_display);
        // Time for clients to see one key before the next, as when typed.
        pause(15);
    }

    wl_display *m_display;
    zwp_virtual_keyboard_v1 *m_keyboard;
    xkb_keymap *m_keymap;
    xkb_state *m_state;
};

const char *modifierKey(const std::string &name)
{
    if (name == "ctrl")
        return "Control_L";
    if (name == "alt")
        return "Alt_L";
    if (name == "shift")
        return "Shift_L";
    if (name == "super")
        return "Super_L";
    return nullptr;
}

// Presses MOD+...+KEY. Returns false if a name is unknown.
bool chord(Keyboard &keyboard, const std::string &spec)
{
    std::vector<std::string> parts;
    size_t start = 0;
    for (size_t plus; (plus = spec.find('+', start)) != std::string::npos; start = plus + 1)
        parts.push_back(spec.substr(start, plus - start));
    parts.push_back(spec.substr(start));

    std::vector<xkb_keycode_t> held;
    for (size_t i = 0; i + 1 < parts.size(); ++i) {
        const char *name = modifierKey(parts[i]);
        const Key key
            = name ? keyboard.find(xkb_keysym_from_name(name, XKB_KEYSYM_NO_FLAGS)) : Key {};
        if (!key.code) {
            std::fprintf(stderr, "unknown modifier: %s\n", parts[i].c_str());
            return false;
        }
        held.push_back(key.code);
    }
    const xkb_keysym_t keysym = xkb_keysym_from_name(parts.back().c_str(), XKB_KEYSYM_NO_FLAGS);
    const Key key = keysym == XKB_KEY_NoSymbol ? Key {} : keyboard.find(keysym);
    if (!key.code) {
        std::fprintf(stderr, "unknown key: %s\n", parts.back().c_str());
        return false;
    }
    for (xkb_keycode_t code : held)
        keyboard.press(code);
    keyboard.press(key.code);
    keyboard.release(key.code);
    for (auto it = held.rbegin(); it != held.rend(); ++it)
        keyboard.release(*it);
    return true;
}

bool type(Keyboard &keyboard, const std::string &text)
{
    const Key shift = keyboard.find(XKB_KEY_Shift_L);
    for (unsigned char c : text) {
        const Key key = keyboard.find(xkb_utf32_to_keysym(c));
        if (!key.code || c > 0x7f) {
            std::fprintf(stderr, "cannot type '%c' on a US keyboard\n", c);
            return false;
        }
        if (key.shift)
            keyboard.press(shift.code);
        keyboard.press(key.code);
        keyboard.release(key.code);
        if (key.shift)
            keyboard.release(shift.code);
    }
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s KEY|MOD+KEY|text:STRING|sleep:MS...\n", argv[0]);
        return 2;
    }
    wl_display *display = wl_display_connect(nullptr);
    if (!display) {
        std::fprintf(stderr, "cannot connect to the Wayland display\n");
        return 1;
    }
    wl_registry *registry = wl_display_get_registry(display);
    wl_registry_add_listener(registry, &registryListener, nullptr);
    wl_display_roundtrip(display);
    if (!manager || !seat) {
        std::fprintf(stderr, "the compositor has no virtual keyboard support\n");
        return 1;
    }

    xkb_context *context = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
    const xkb_rule_names names { "evdev", "pc105", "us", "", "" };
    xkb_keymap *keymap = xkb_keymap_new_from_names(context, &names, XKB_KEYMAP_COMPILE_NO_FLAGS);
    if (!keymap) {
        std::fprintf(stderr, "cannot compile a US keymap\n");
        return 1;
    }
    char *text = xkb_keymap_get_as_string(keymap, XKB_KEYMAP_FORMAT_TEXT_V1);
    const size_t size = std::strlen(text) + 1;
    const int fd = memfd_create("daytona-smoke-keymap", MFD_CLOEXEC);
    if (fd < 0 || write(fd, text, size) != ssize_t(size)) {
        std::fprintf(stderr, "cannot write the keymap\n");
        return 1;
    }
    std::free(text);

    zwp_virtual_keyboard_v1 *virtualKeyboard
        = zwp_virtual_keyboard_manager_v1_create_virtual_keyboard(manager, seat);
    zwp_virtual_keyboard_v1_keymap(virtualKeyboard, WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1, fd, size);
    wl_display_roundtrip(display);
    close(fd);
    // Makes this the seat's keyboard before the first key: the compositor
    // then sends its keymap to the focused client, which would otherwise
    // get it with the first key and lose that key.
    zwp_virtual_keyboard_v1_modifiers(virtualKeyboard, 0, 0, 0, 0);
    wl_display_roundtrip(display);
    pause(100);

    int status = 0;
    {
        Keyboard keyboard(display, virtualKeyboard, keymap);
        for (int i = 1; i < argc && status == 0; ++i) {
            const std::string arg = argv[i];
            unsigned ms = 0;
            if (arg.rfind("text:", 0) == 0) {
                if (!type(keyboard, arg.substr(5)))
                    status = 2;
            } else if (std::sscanf(arg.c_str(), "sleep:%u", &ms) == 1) {
                pause(ms);
            } else if (!chord(keyboard, arg)) {
                status = 2;
            }
        }
    }

    zwp_virtual_keyboard_v1_destroy(virtualKeyboard);
    wl_display_roundtrip(display);
    xkb_keymap_unref(keymap);
    xkb_context_unref(context);
    wl_display_disconnect(display);
    return status;
}
