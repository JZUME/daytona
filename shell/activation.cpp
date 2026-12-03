// SPDX-License-Identifier: GPL-3.0-or-later

#include "activation.h"

#include "wayland-xdg-activation-v1-client-protocol.h"

#include <QGuiApplication>
#include <QLoggingCategory>
#include <cstring>
#include <wayland-client.h>

Q_LOGGING_CATEGORY(lcActivation, "daytona.activation", QtInfoMsg)

namespace Daytona {

namespace {

    // The xdg_activation_v1 global, bound once, on an event queue of its own
    // so a token can be waited for here without dispatching Qt's events.
    struct Activation
    {
        wl_display *display = nullptr;
        wl_event_queue *queue = nullptr;
        xdg_activation_v1 *manager = nullptr;
        bool tried = false;

        static void global(
            void *data, wl_registry *registry, uint32_t id, const char *interface, uint32_t)
        {
            auto *self = static_cast<Activation *>(data);
            if (!self->manager && std::strcmp(interface, xdg_activation_v1_interface.name) == 0)
                self->manager = static_cast<xdg_activation_v1 *>(
                    wl_registry_bind(registry, id, &xdg_activation_v1_interface, 1));
        }
        static void globalRemove(void *, wl_registry *, uint32_t) { }
        static constexpr wl_registry_listener RegistryListener = { global, globalRemove };

        bool bind(wl_display *qtDisplay)
        {
            if (tried)
                return manager;
            tried = true;
            display = qtDisplay;
            queue = wl_display_create_queue(display);
            // A wrapper puts the registry, and the global bound from it, on
            // this queue rather than Qt's.
            auto *wrapper = static_cast<wl_display *>(wl_proxy_create_wrapper(display));
            wl_proxy_set_queue(reinterpret_cast<wl_proxy *>(wrapper), queue);
            wl_registry *registry = wl_display_get_registry(wrapper);
            wl_proxy_wrapper_destroy(wrapper);
            wl_registry_add_listener(registry, &RegistryListener, this);
            wl_display_roundtrip_queue(display, queue);
            wl_registry_destroy(registry);
            if (!manager)
                qCInfo(lcActivation) << "the compositor has no xdg-activation-v1";
            return manager;
        }
    };

    struct TokenRequest
    {
        QString token;
        bool done = false;

        static void onDone(void *data, xdg_activation_token_v1 *, const char *token)
        {
            auto *self = static_cast<TokenRequest *>(data);
            self->token = QString::fromUtf8(token);
            self->done = true;
        }
        static constexpr xdg_activation_token_v1_listener Listener = { onDone };
    };

} // namespace

QString requestActivationToken(const QString &appId)
{
    // Not qGuiApp: tests run with a QCoreApplication.
    auto *app = qobject_cast<QGuiApplication *>(QCoreApplication::instance());
    auto *waylandApp
        = app ? app->nativeInterface<QNativeInterface::QWaylandApplication>() : nullptr;
    if (!waylandApp || !waylandApp->display())
        return {};
    static Activation activation;
    if (!activation.bind(waylandApp->display()))
        return {};

    xdg_activation_token_v1 *token = xdg_activation_v1_get_activation_token(activation.manager);
    TokenRequest request;
    xdg_activation_token_v1_add_listener(token, &TokenRequest::Listener, &request);
    // The click or key press that asked for the program. labwc gives focus
    // only for a token with a seat, which wlroots keeps only when this
    // serial is one of that seat's recent input events. No surface is set:
    // the menu or dialog it came from is usually gone by now, and labwc
    // does not ask for one.
    if (wl_seat *seat = waylandApp->lastInputSeat())
        xdg_activation_token_v1_set_serial(token, waylandApp->lastInputSerial(), seat);
    if (!appId.isEmpty())
        xdg_activation_token_v1_set_app_id(token, appId.toUtf8().constData());
    xdg_activation_token_v1_commit(token);
    // wlroots answers the commit at once; a second round trip is only a
    // safety margin.
    for (int i = 0; i < 2 && !request.done; ++i) {
        if (wl_display_roundtrip_queue(activation.display, activation.queue) < 0)
            break;
    }
    xdg_activation_token_v1_destroy(token);
    if (!request.done)
        qCWarning(lcActivation) << "no activation token from the compositor";
    return request.token;
}

QProcessEnvironment launchEnvironment(QProcessEnvironment base, const QString &token)
{
    base.remove(QStringLiteral("XDG_ACTIVATION_TOKEN"));
    base.remove(QStringLiteral("DESKTOP_STARTUP_ID"));
    if (!token.isEmpty()) {
        base.insert(QStringLiteral("XDG_ACTIVATION_TOKEN"), token);
        base.insert(QStringLiteral("DESKTOP_STARTUP_ID"), token);
    }
    return base;
}

} // namespace Daytona
