// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deploy.h"

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
std::string device(const Path &path)
{
    struct stat info{};
    require(!stat(path.c_str(), &info), "Cannot identify deploy mount");
    return std::to_string(info.st_dev) + "\n";
}

void directory(const Path &path)
{
    fs::create_directory(path);
    const Handle dir(path, O_RDONLY | O_DIRECTORY);
    struct stat info{};
    require(!fstat(dir.fd, &info) && !info.st_uid && !(info.st_mode & 0022), "Unsafe deployment directory");
    flush(path.parent_path());
}

void linkRuntime(const Path &package, const Path &image, const Artifact &artifact)
{
    const auto owned = package / "recovery.squashfs";
    const auto boot = image / "recovery.squashfs";
    if (fs::exists(boot)) {
        // Reinstating the package after replacing System must never switch
        // the inode under the active loop. Relink the identical dpkg file.
        artifact.check(boot);
        if (!fs::equivalent(boot, owned)) {
            const auto pending = package / (".link-" + uuid());
            fs::create_hard_link(boot, pending);
            fs::rename(pending, owned);
            flush(package);
        }
    } else {
        fs::create_hard_link(owned, boot);
        flush(image);
    }
    const Handle file(boot, O_RDONLY);
    struct stat info{};
    require(!fstat(file.fd, &info) && !info.st_uid && !(info.st_mode & 0022)
            && info.st_nlink == 2 && fs::equivalent(boot, owned), "Invalid runtime ownership or inode");
    artifact.check(boot);
}
} // namespace

void ensureBootFile(const MountedRole &boot, const Artifact &artifact, const Path &source, const Path &path)
{
    // A retry must not free or replace the FAT chain an active entry
    // already references. Versioned inputs are immutable once published.
    boot.verify(256 * MiB);
    if (fs::exists(path))
        artifact.check(path);
    else
        artifact.copy(source, path);
    require(!syncfs(boot.directory(256 * MiB)), "Boot file sync failed");
}

void publishEntry(const MountedRole &boot, const Path &path, const std::string &contents)
{
    boot.verify(256 * MiB);
    if (!fs::exists(path) || readFile(path) != contents)
        publish(path, contents);
    require(!syncfs(boot.directory(256 * MiB)) && readFile(path) == contents, "Boot entry sync failed");
}

void deploy(const Release &release, const ResolvedLayout &layout, const Path &root, const Path &package,
            const Progress &progress)
{
    const auto volume = root / "var/lib/tilanux-recovery";
    const auto esp = root / "boot/efi";
    MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    recovery.verify(release["recovery.deb"].size + GiB);
    boot.verify(256 * MiB);
    const auto images = volume / "images";
    directory(images);
    size_t retained = 0;
    for (const auto &item : fs::directory_iterator(images)) {
        require(item.is_directory() && !item.is_symlink(), "Invalid retained image");
        if (item.path().filename() != release.id)
            ++retained;
    }
    require(retained <= 1, "Previous Recovery still requires readiness verification");
    const auto payload = volume / "packages" / release.id;
    directory(payload.parent_path());
    directory(payload);
    const auto image = images / release.id;
    directory(image);
    const auto &runtime = release["recovery.squashfs"];
    if (fs::exists(image / "recovery.squashfs"))
        runtime.check(image / "recovery.squashfs");
    release["recovery.deb"].check(package);
    progress("Installing " + release.package);
    const auto lease = root / "run/tilanux-deploy";
    publish(lease, device(volume) + device(esp));
    recovery.verify(release["recovery.deb"].size + GiB);
    boot.verify(256 * MiB);
    run({"/usr/bin/dpkg", "--root=" + root.string(), "--install", package});
    require(fs::remove(lease), "Cannot close deploy lease");
    const std::string database = "--admindir=" + (root / "var/lib/dpkg").string();
    require(run({"/usr/bin/dpkg-query", database, "-W", "-f=" "${Status} ${Version} ${Architecture}", release.package})
            == "install ok installed " + release.version + " amd64", "Image package did not configure");
    const auto files = run({"/usr/bin/dpkg-query", database, "-L", release.package});
    recovery.verify(GiB);
    for (auto name : {"recovery.squashfs", "stock.kernel", "recovery.initramfs", "recovery.binding"}) {
        const auto path = payload / name;
        require(files.find("\n/" + path.lexically_relative(root).string() + "\n") != std::string::npos,
                "Missing package file ownership");
        release[name].check(path);
        flush(path);
    }
    require(line(payload / "recovery.binding") == release.id + " " + release.abi + " "
            + std::to_string(runtime.size) + " " + runtime.hash, "Recovery ABI or binding mismatch");
    linkRuntime(payload, image, runtime);
    const auto signedFiles = parse(release.manifest).at("artifacts");
    const Json manifest{{"release", release.id}, {"abi", release.abi}, {"package", release.package},
                        {"runtime", signedFiles.at("recovery.squashfs")}, {"kernel", signedFiles.at("stock.kernel")},
                        {"initramfs", signedFiles.at("recovery.initramfs")}};
    publish(image / "image-manifest.json", manifest.dump() + "\n");
    progress("Preparing dedicated EFI and Recovery entries");
    boot.verify(256 * MiB);
    const auto efi = esp / "EFI/Tilanux";
    const auto entries = esp / "loader/entries";
    for (const auto &path : {esp / "EFI", efi, esp / "loader", entries, efi / release.id})
        directory(path);
    const auto path = efi / release.id;
    ensureBootFile(boot, release["stock.kernel"], payload / "stock.kernel", path / "recovery-linux");
    ensureBootFile(boot, release["recovery.initramfs"], payload / "recovery.initramfs", path / "recovery-initrd");
    const std::string prefix = "/EFI/Tilanux/" + release.id + "/";
    const auto &part = layout[Role::Recovery];
    boot.verify(256 * MiB);
    publishEntry(boot, entries / ("tilanux-recovery-" + release.id + ".conf"),
            "title Tilanux Recovery\nlinux " + prefix + "recovery-linux\ninitrd " + prefix
            + "recovery-initrd\noptions boot=tilanux ro noresume panic=15 systemd.gpt_auto=0 tilanux.release="
            + release.id + " tilanux.kind=internal tilanux.part=" + part.guid + " tilanux.uuid=" + part.uuid + "\n");
    recovery.verify(GiB);
    publish(volume / "metadata/prepared.json", manifest.dump() + "\n");
}
} // namespace tilanux::installation
