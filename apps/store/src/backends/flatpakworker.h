// SPDX-FileCopyrightText: 2026 Asaad Khan <developer.asaad@gmail.com>
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "base/event_loop.h"
#include "base/signal.h"
#include "catalog/apprecord.h"

namespace store {

// One installed Flatpak application, or one a remote carries, as plain data.
struct FlatpakRefData
{
    // The full ref: app/org.example.App/x86_64/stable.
    std::string ref;
    std::string name;
    std::string branch;
    std::string arch;
    // The remote the ref belongs to.
    std::string origin;
    // The system's installation, or the user's own.
    bool system = true;
};

// The state of a Flatpak operation while it runs, as the transaction
// reports it.
struct FlatpakProgress
{
    std::string status;
    // 0 to 100, or -1 while it is still estimating.
    int percent = -1;
};

// What a local Flatpak file carries, read from the file itself without
// installing anything from it.
struct FlatpakFileData
{
    // The application or runtime the file holds or names: app/name/arch/branch.
    std::string ref;
    // The repository address a .flatpakref file names.
    std::string url;
    // True when the file describes a runtime rather than an application.
    bool runtime = false;
};

// Every Flatpak operation of the store, on one dedicated thread: Flatpak
// is a GLib library, so the thread runs its own GLib main context for the
// transactions' signals and the progress they report. The operations
// serialize there; their answers and progress arrive on the UI loop as
// plain data, never a GLib type.
class FlatpakWorker
{
public:
    explicit FlatpakWorker(tilanux::base::EventLoop* loop);
    ~FlatpakWorker();

    using Error = std::string; // Empty: success.

    // The installed applications of both installations, user's first.
    void listInstalled(std::function<void(std::vector<FlatpakRefData>, Error)> done);
    // The configured remotes of both installations, user's first, with the
    // disabled ones listed but marked.
    void listRemotes(std::function<void(std::vector<SoftwareSource>, Error)> done);
    // Whether Flathub is configured in either installation, by url.
    void hasFlathub(std::function<void(bool present)> done);

    // The installed applications whose remote carries a newer commit than
    // the installed one, compared by asking each remote; a network answer.
    void listUpdates(std::function<void(std::vector<FlatpakRefData>, Error)> done);

    // One ref's metadata, for the permissions of an installed application:
    // the sections [Context] and [Environment] as "key=value" lines and the
    // finish arguments, or empty when it cannot be read.
    void loadMetadata(const std::string& ref, bool system,
                      std::function<void(std::vector<std::string> permissions, Error)> done);

    // Reads a .flatpakref file's own description of what it carries -- its
    // ref, its repository's address, whether it is a runtime -- from the
    // file alone.
    void inspectRefFile(const std::string& path,
                        std::function<void(FlatpakFileData data, Error)> done);
    // Reads the ref a .flatpak bundle file holds, from the bundle's own
    // header, through the transaction that would install it resolved but
    // never run.
    void inspectBundle(const std::string& path,
                       std::function<void(FlatpakFileData data, Error)> done);

    // Installs a ref from its remote into that installation. Authorization
    // for a system installation goes through the session's polkit agent.
    void install(const std::string& remote, const std::string& ref, bool system,
                 std::function<void(FlatpakProgress)> onProgress,
                 std::function<void(Error)> done);
    // Installs from a .flatpakref file: the file names the remote and the
    // ref; the remote is added if the system does not have it.
    void installRefFile(const std::string& path,
                        std::function<void(FlatpakProgress)> onProgress,
                        std::function<void(Error, std::string installedRef)> done);
    // Installs a .flatpak bundle file.
    void installBundle(const std::string& path,
                       std::function<void(FlatpakProgress)> onProgress,
                       std::function<void(Error)> done);
    // Adds the remote a .flatpakrepo file describes, without installing
    // from it. Idempotent: a remote that exists is left as it is.
    void addRepoFile(const std::string& path, std::function<void(Error)> done);
    // Updates one installed ref.
    void update(const std::string& ref, bool system,
                std::function<void(FlatpakProgress)> onProgress,
                std::function<void(Error)> done);
    // Removes an installed ref. Runtime dependencies nothing else uses go
    // with it only through uninstallUnused(), which asks first.
    void uninstall(const std::string& ref, bool system, std::function<void(Error)> done);
    // Removes the runtimes and extensions no installed application needs.
    void uninstallUnused(bool system, std::function<void(Error)> done);
    // Enables or disables a remote. Idempotent.
    void setRemoteEnabled(const std::string& remote, bool system, bool enabled,
                          std::function<void(Error)> done);
    // Downloads the remotes' application metadata, so the catalog and the
    // launcher see what a remote carries.
    void refreshAppstream(bool system, std::function<void(Error)> done);

    // Stops the running operation where it is safe to stop; the operation
    // reports its failure as a cancellation.
    void cancel();

private:
    class Thread;
    Thread* m_thread;
};

} // namespace store
