// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deploy.h"
#include "Boot.h"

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
            const auto pending = package / ".runtime-link";
            if (fs::exists(pending)) {
                require(fs::equivalent(pending, boot), "Unknown Recovery link");
                fs::remove(pending);
            }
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

void ensureBootFile(const MountedRole &boot, const Artifact &artifact, const Path &source, const Path &path,
                    const Path &intent)
{
    boot.verify(256 * MiB);
    // FAT cannot journal an interrupted copy. Persist the exact private
    // temporary name on ext4 before allocating the first cluster.
    std::string reservation;
    if (fs::exists(intent)) {
        const auto write = parse(readFile(intent, 1024));
        if (write.at("sha256") == artifact.hash) {
            reservation = write.at("temporary");
            require(reservation.size() == 36 && reservation.find_first_not_of("0123456789abcdef-") == std::string::npos
                    && write.at("file") == path.filename().string() && write.at("release") == path.parent_path().filename().string(),
                    "Invalid pending Recovery boot artifact");
            const auto temporary = path.parent_path() / (".new-" + reservation);
            if (fs::exists(temporary)) {
                const Handle partial(temporary, O_RDONLY);
                struct stat st{};
                require(!fstat(partial.fd, &st) && S_ISREG(st.st_mode) && st.st_nlink == 1
                        && st.st_size >= 0 && uint64_t(st.st_size) <= artifact.size, "Invalid partial boot artifact");
                fs::remove(temporary);
                flush(path.parent_path());
            }
        }
    }
    if (fs::exists(path)) {
        artifact.check(path);
    } else {
        if (reservation.empty()) {
            require(!fs::exists(intent), "Another Recovery file is incomplete");
            reservation = uuid();
            const Json write{{"file", path.filename().string()}, {"release", path.parent_path().filename().string()},
                             {"sha256", artifact.hash}, {"temporary", reservation}};
            publish(intent, write.dump() + "\n");
        }
        boot.verify(256 * MiB + artifact.size);
        artifact.copy(source, path, reservation);
    }
    require(!syncfs(boot.directory(256 * MiB)), "Boot file sync failed");
    if (!reservation.empty()) {
        fs::remove(intent);
        flush(intent.parent_path());
    }
}

void checkSlots(const Path &volume, const std::string &id, const std::string &active)
{
    for (const auto name : {"images", "packages"}) {
        const auto directory = volume / name;
        if (!fs::exists(directory))
            continue;
        const Handle parent(directory, O_RDONLY | O_DIRECTORY);
        for (const auto &item : fs::directory_iterator(directory)) {
            const auto token = item.path().filename();
            require(item.is_directory() && !item.is_symlink() && (token == id || token == active),
                    "Boot and retire the previous Recovery before installing another image");
        }
    }
}
} // namespace

void checkRetention(const Path &volume, const Path &esp, const Partition &part, const std::string &id)
{
    const auto metadata = volume / "metadata";
    const auto selected = metadata / "prepared.json";
    if (fs::exists(metadata / "pending.json"))
        require(parse(readFile(metadata / "pending.json", 8192)).at("release") == id, "Another Recovery is pending");
    if (!fs::exists(selected)) {
        checkSlots(volume, id, {});
        return;
    }
    const Image current(parse(readFile(selected, 8192)));
    const auto prior = metadata / "previous.json";
    if (fs::exists(metadata / "retiring.json")) {
        require(id == current.id, "Finish the interrupted retirement before installing another Recovery");
        current.checkBoot(volume, esp, part);
        return;
    }
    if (fs::exists(prior)) {
        const Image previous(parse(readFile(prior, 8192)));
        require(current.id == id || current.id == previous.id,
                "Complete pending Recovery maintenance before replacing System");
        previous.checkBoot(volume, esp, part);
        checkSlots(volume, id, previous.id);
    } else {
        checkSlots(volume, id, current.id);
    }
    if (current.id != id)
        current.checkBoot(volume, esp, part);
    else
        current.checkRuntime(volume);
}

void prepareImage(const Image &image, const ResolvedLayout &layout, const Path &root)
{
    const auto volume = root / managementPath;
    const auto esp = root / "boot/efi";
    MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    recovery.verify(GiB);
    image.checkPackage(root, false);
    const auto runtime = volume / "images" / image.id;
    const auto payload = volume / "packages" / image.id;
    directory(runtime.parent_path());
    directory(runtime);
    recovery.verify(GiB);
    linkRuntime(payload, runtime, image.runtime);
    const auto manifest = runtime / "image-manifest.json";
    if (fs::exists(manifest))
        require(parse(readFile(manifest, 8192)) == image.metadata, "Cannot change a published Recovery version");
    else
        publish(manifest, image.metadata.dump() + "\n");
    const auto pending = volume / "metadata/pending.json";
    if (fs::exists(pending))
        require(parse(readFile(pending, 8192)) == image.metadata, "A different Recovery update is pending");
    publish(pending, image.metadata.dump() + "\n");
    require(!syncfs(recovery.directory(GiB)), "Recovery staging sync failed");
    const auto path = esp / "EFI/Tilanux" / image.id;
    boot.verify(256 * MiB);
    for (const auto &dir : {esp / "EFI", esp / "EFI/Tilanux", esp / "loader", esp / "loader/entries", path})
        directory(dir);
    const auto intent = volume / "metadata/recovery-write.json";
    ensureBootFile(boot, image.kernel, payload / "stock.kernel", path / "recovery-linux", intent);
    ensureBootFile(boot, image.initramfs, payload / "recovery.initramfs", path / "recovery-initrd", intent);
    require(!fs::exists(intent), "Recovery boot staging incomplete");
    const auto selected = volume / "metadata/prepared.json";
    const bool candidate = fs::exists(volume / "metadata/previous.json") ||
        (fs::exists(selected) && parse(readFile(selected, 8192)) != image.metadata);
    publishEntry(boot, image.entry(esp), recoveryEntry(image.id, layout[Role::Recovery], candidate));
}

void activateImage(const Image &image, const ResolvedLayout &layout, const Path &root)
{
    const auto volume = root / managementPath;
    const auto esp = root / "boot/efi";
    MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    const auto metadata = volume / "metadata";
    const auto current = metadata / "prepared.json";
    const auto pending = metadata / "pending.json";
    image.checkPackage(root, true);
    image.checkBoot(volume, esp, layout[Role::Recovery]);
    require(fs::equivalent(volume / "packages" / image.id / "recovery.squashfs",
                           volume / "images" / image.id / "recovery.squashfs"), "Unlinked Recovery image");
    const auto raw = image.metadata.dump() + "\n";
    if (fs::exists(pending))
        require(readFile(pending, 8192) == raw, "Wrong staged Recovery");
    else
        require(readFile(current, 8192) == raw, "Recovery has not been staged");
    recovery.verify(GiB);
    boot.verify(256 * MiB);
    if (fs::exists(current) && readFile(current, 8192) != raw) {
        const Image old(parse(readFile(current, 8192)));
        require(old.id != image.id, "Conflicting Recovery release");
        old.checkBoot(volume, esp, layout[Role::Recovery]);
        publish(metadata / "previous.json", old.metadata.dump() + "\n");
    }
    publish(current, raw);
    publish(root / selectionPath, raw);
    fs::remove(pending);
    flush(metadata);
    require(!syncfs(recovery.directory(GiB)), "Recovery activation sync failed");
}

void deploy(const Release &release, const ResolvedLayout &layout, const Path &root, const Path &package,
            const Progress &progress)
{
    const auto volume = root / managementPath;
    const auto esp = root / "boot/efi";
    MountedRole recovery(layout, Role::Recovery, volume), boot(layout, Role::Esp, esp);
    const auto artifacts = parse(release.manifest).at("artifacts");
    const Image image(Json{{"schema", 1}, {"release", release.id}, {"abi", release.abi}, {"package", release.package},
                           {"version", release.version}, {"runtime", artifacts.at("recovery.squashfs")},
                           {"kernel", artifacts.at("stock.kernel")}, {"initramfs", artifacts.at("recovery.initramfs")}});
    checkRetention(volume, esp, layout[Role::Recovery], image.id);
    const auto coordinator = package.parent_path() / "coordinator.deb";
    release["recovery.deb"].check(package);
    release["coordinator.deb"].check(coordinator);
    progress("Installing " + release.package);
    const auto lease = root / "run/tilanux-deploy";
    publish(lease, device(volume) + device(esp) + image.metadata.dump() + "\n");
    recovery.verify(image.unpackBytes() + GiB);
    boot.verify(256 * MiB);
    run({"/usr/bin/dpkg", "--root=" + root.string(), "--install", package, coordinator});
    require(fs::remove(lease), "Cannot close deploy lease");
    require(run({"/usr/bin/dpkg-query", "--admindir=" + (root / "var/lib/dpkg").string(), "-W",
                 "-f=${Status} ${Version}", "tilanux-recovery"}) == "install ok installed " + image.version,
            "Recovery coordinator did not configure");
    progress("Preparing dedicated EFI and Recovery entries");
    prepareImage(image, layout, root);
    activateImage(image, layout, root);
}
} // namespace tilanux::installation
