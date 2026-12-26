// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Stands in for the clients of the Installation shell in the installation
// utilities test. Each mode prints one line per reply on its output and
// keeps its window mapped until it is ended.
//
//   installer ID...  owns org.tilanux.InstallerWindow, as tilanux-installer
//                    does, maps its window, then asks the shell to launch
//                    each ID through launchUtility
//   utility          maps a window and activates it with the activation
//                    token of its environment, if any, as a toolkit
//                    application does at startup; prints "activated" once
//                    the compositor handled that, "mapped" without a token
//   caller           asks the shell to launch Disk Utility without owning
//                    the installer's name, then exits
//
// A reply line is "ID started", "ID not-started" or "ID <D-Bus error name>".

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <sys/mman.h>
#include <unistd.h>

#include <wayland-client.h>
#include <xdg-activation-v1-client-protocol.h>
#include <xdg-shell-client-protocol.h>

#include "base/DBus.h"
#include "base/EventLoop.h"
#include "base/InstallationShell.h"

namespace dbus = tilanux::base::dbus;
namespace contract = tilanux::base::installation_shell;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 240;

struct Client {
    wl_display *display = nullptr;
    wl_compositor *compositor = nullptr;
    wl_shm *shm = nullptr;
    xdg_wm_base *wmBase = nullptr;
    xdg_activation_v1 *activation = nullptr;
    wl_surface *surface = nullptr;
    xdg_surface *xdgSurface = nullptr;
    xdg_toplevel *toplevel = nullptr;
    bool configured = false;
};

void global(void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t version)
{
    auto *client = static_cast<Client *>(data);
    const std::string_view id(interface);
    if (id == wl_compositor_interface.name)
        client->compositor = static_cast<wl_compositor *>(
                wl_registry_bind(registry, name, &wl_compositor_interface, std::min(version, 4u)));
    else if (id == wl_shm_interface.name)
        client->shm = static_cast<wl_shm *>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
    else if (id == xdg_wm_base_interface.name)
        client->wmBase = static_cast<xdg_wm_base *>(wl_registry_bind(registry, name, &xdg_wm_base_interface, 1));
    else if (id == xdg_activation_v1_interface.name)
        client->activation =
                static_cast<xdg_activation_v1 *>(wl_registry_bind(registry, name, &xdg_activation_v1_interface, 1));
}

void globalRemoved(void *, wl_registry *, uint32_t) {}

const wl_registry_listener kRegistry {global, globalRemoved};

void ping(void *, xdg_wm_base *base, uint32_t serial)
{
    xdg_wm_base_pong(base, serial);
}

const xdg_wm_base_listener kWmBase {ping};

void surfaceConfigure(void *data, xdg_surface *surface, uint32_t serial)
{
    xdg_surface_ack_configure(surface, serial);
    static_cast<Client *>(data)->configured = true;
}

const xdg_surface_listener kXdgSurface {surfaceConfigure};

void toplevelConfigure(void *, xdg_toplevel *, int32_t, int32_t, wl_array *) {}
void toplevelClose(void *, xdg_toplevel *) {}

const xdg_toplevel_listener kToplevel {toplevelConfigure, toplevelClose};

wl_buffer *makeBuffer(wl_shm *shm)
{
    const int stride = kWidth * 4;
    const size_t size = size_t(stride) * kHeight;
    const int fd = memfd_create("installation-client-stand-in", MFD_CLOEXEC);
    if (fd < 0 || ftruncate(fd, off_t(size)) != 0)
        return nullptr;
    void *pixels = mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (pixels == MAP_FAILED) {
        close(fd);
        return nullptr;
    }
    std::memset(pixels, 0xff, size);
    munmap(pixels, size);
    wl_shm_pool *pool = wl_shm_create_pool(shm, fd, int32_t(size));
    close(fd);
    wl_buffer *buffer = wl_shm_pool_create_buffer(pool, 0, kWidth, kHeight, stride, WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    return buffer;
}

// Maps one top-level window with `appId`; false when it cannot.
bool mapWindow(Client &client, const char *appId)
{
    client.display = wl_display_connect(nullptr);
    if (!client.display)
        return false;
    wl_registry *registry = wl_display_get_registry(client.display);
    wl_registry_add_listener(registry, &kRegistry, &client);
    if (wl_display_roundtrip(client.display) < 0 || !client.compositor || !client.shm || !client.wmBase)
        return false;
    xdg_wm_base_add_listener(client.wmBase, &kWmBase, &client);
    client.surface = wl_compositor_create_surface(client.compositor);
    client.xdgSurface = xdg_wm_base_get_xdg_surface(client.wmBase, client.surface);
    xdg_surface_add_listener(client.xdgSurface, &kXdgSurface, &client);
    client.toplevel = xdg_surface_get_toplevel(client.xdgSurface);
    xdg_toplevel_add_listener(client.toplevel, &kToplevel, &client);
    xdg_toplevel_set_app_id(client.toplevel, appId);
    wl_surface_commit(client.surface);
    while (!client.configured) {
        if (wl_display_dispatch(client.display) < 0)
            return false;
    }
    wl_buffer *buffer = makeBuffer(client.shm);
    if (!buffer)
        return false;
    wl_surface_attach(client.surface, buffer, 0, 0);
    wl_surface_damage(client.surface, 0, 0, kWidth, kHeight);
    wl_surface_commit(client.surface);
    return wl_display_roundtrip(client.display) >= 0;
}

// Answers the compositor until it goes or this process is ended.
int stayMapped(Client &client)
{
    while (wl_display_dispatch(client.display) >= 0) {
    }
    return 0;
}

void printReply(const std::string &id, const dbus::Reply &reply)
{
    const std::string result = reply.error().isSet() ? reply.error().name
                                                     : (reply.value<bool>().value_or(false) ? "started" : "not-started");
    std::printf("%s %s\n", id.c_str(), result.c_str());
    std::fflush(stdout);
}

dbus::Reply launch(dbus::Connection &bus, const std::string &id)
{
    dbus::Proxy shell(&bus, contract::kService, contract::kPath, contract::kInterface);
    shell.setTimeout(std::chrono::seconds(20));
    return shell.call(contract::kLaunchUtility, id);
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2)
        return 2;
    const std::string_view mode(argv[1]);
    tilanux::base::EventLoop loop;

    if (mode == "caller") {
        const std::unique_ptr<dbus::Connection> bus = dbus::Connection::open(dbus::Connection::Bus::Session, &loop);
        if (!bus)
            return 1;
        printReply(contract::kDiskUtility, launch(*bus, contract::kDiskUtility));
        return 0;
    }

    Client client;
    if (mode == "utility") {
        if (!mapWindow(client, "installation-utility-stand-in"))
            return 1;
        const char *token = std::getenv("XDG_ACTIVATION_TOKEN");
        if (token && *token) {
            if (!client.activation)
                return 1;
            xdg_activation_v1_activate(client.activation, token, client.surface);
            unsetenv("XDG_ACTIVATION_TOKEN");
            // Once the roundtrip returns, the compositor has handled the
            // activation.
            if (wl_display_roundtrip(client.display) < 0)
                return 1;
            std::printf("activated\n");
        } else {
            std::printf("mapped\n");
        }
        std::fflush(stdout);
        return stayMapped(client);
    }

    if (mode == "installer") {
        const std::unique_ptr<dbus::Connection> bus = dbus::Connection::open(dbus::Connection::Bus::Session, &loop);
        if (!bus || !bus->requestName("org.tilanux.InstallerWindow"))
            return 1;
        if (!mapWindow(client, "tilanux-installer"))
            return 1;
        for (int index = 2; index < argc; ++index)
            printReply(argv[index], launch(*bus, argv[index]));
        return stayMapped(client);
    }
    return 2;
}
