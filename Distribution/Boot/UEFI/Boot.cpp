// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Boot.h"
#include "Deploy.h"

#include <fcntl.h>
#include <regex>
#include <sys/utsname.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
Artifact measure(const Path &path, uint64_t limit)
{
    const Handle file(path, O_RDONLY);
    const auto size = fs::file_size(path);
    require(size && size <= limit, "Unsupported boot file size");
    return {size, digest(file.fd, size)};
}

void bootDirectory(const Path &path)
{
    fs::create_directory(path);
    const Handle dir(path, O_RDONLY | O_DIRECTORY);
    flush(path.parent_path());
}

bool kernelVersion(const std::string &abi)
{
    return abi.size() <= 80 && std::regex_match(abi, std::regex("[0-9]+([.][0-9]+)+[+]deb13-amd64"));
}

Path entryName(const Path &esp, const std::string &abi)
{
    require(kernelVersion(abi), "Unsupported Debian kernel ABI");
    return esp / "loader/entries" / ("tilanux-" + abi + ".conf");
}

void kernelInstall(const Path &root, const Path &stage, const std::string &abi, bool add)
{
    // Debian has already run initramfs-tools, DKMS and depmod. Use the stock
    // Type 1 plugin alone, with an explicit boot root on the pinned mount.
    const auto esp = root / "boot/efi";
    std::vector<std::string> args{"/usr/bin/env", "-i", "PATH=/usr/sbin:/usr/bin", "LC_ALL=C",
        "BOOT_MNT=" + esp.string(), "BOOT_ROOT=" + stage.string(),
        "KERNEL_INSTALL_CONF_ROOT=" + (root / "etc/kernel").string(),
        "KERNEL_INSTALL_PLUGINS=/usr/lib/kernel/install.d/90-loaderentry.install",
        "/usr/bin/kernel-install", "--entry-token=literal:tilanux", add ? "add" : "remove", abi};
    if (add) {
        args.push_back(root / "boot" / ("vmlinuz-" + abi));
        args.push_back(root / "boot" / ("initrd.img-" + abi));
    }
    run(args);
}

std::string options(const ResolvedLayout &layout)
{
    return "root=UUID=" + layout[Role::System].uuid + " ro " + quietBoot;
}

void validateEntry(const std::string &entry, const std::string &abi, const std::string &prefix,
                   const ResolvedLayout &layout)
{
    require(entry.find("\nversion    " + abi + "\n") != entry.npos
            && entry.find("\noptions    " + options(layout) + "\n") != entry.npos
            && entry.ends_with("\nlinux      " + prefix + "linux\ninitrd     " + prefix + "initrd.img-" + abi + "\n"),
            "Unexpected kernel-install output");
}

void retire(const Path &root, const MountedRole &boot, const Path &stage, const std::string &abi)
{
    // A stage is private to a single pair. Do not pass a shared entries
    // directory to the stock remove plugin, which matches version prefixes.
    boot.verify(0);
    const auto files = stage / "tilanux" / abi;
    if (fs::exists(files))
        for (const auto &file : fs::directory_iterator(files))
            require(file.path().filename() == "linux" || file.path().filename() == "initrd.img-" + abi,
                "Unexpected file in kernel directory");
    if (fs::exists(stage / "loader/entries"))
        for (const auto &file : fs::directory_iterator(stage / "loader/entries"))
            require(file.path() == entryName(stage, abi), "Unexpected staged boot entry");
    kernelInstall(root, stage, abi, false);
    for (const auto &path : {stage / "loader/entries", stage / "loader", stage / "tilanux", stage / "owner", stage})
        fs::remove(path);
    require(!syncfs(boot.directory(0)), "Kernel removal sync failed");
}

void requireUnreferenced(const Path &esp, const std::string &prefix)
{
    for (const auto &file : fs::directory_iterator(esp / "loader/entries"))
        if (file.path().extension() == ".conf")
            require(readFile(file.path(), 65536).find(prefix) == std::string::npos, "Kernel pair still referenced");
}

std::string ownerRecord(const std::string &abi, const std::string &key)
{
    return Json{{"abi", abi}, {"key", key}}.dump() + "\n";
}

const Path pendingOwner = "var/lib/tilanux/kernel-stage.json";

void recoverOwner(const Path &root, const ResolvedLayout &layout, const MountedRole &boot)
{
    const auto pending = root / pendingOwner;
    if (!fs::exists(pending))
        return;
    MountedRole system(layout, Role::System, root);
    const auto intent = parse(readFile(pending, 1024));
    const std::string key = intent.at("key");
    const std::string abi = intent.at("abi");
    const auto &part = layout[Role::Esp];
    require(intent.size() == 5 && intent.at("schema") == 1 && intent.at("partition") == part.guid
            && intent.at("filesystem") == part.uuid && kernelVersion(abi)
            && std::regex_match(key, std::regex("[0-9a-f-]{36}-[0-9a-f]{64}"))
            && key.starts_with(layout[Role::System].uuid + "-"), "Wrong pending kernel stage");

    // Until the intent is durably retired no kernel-install process can
    // have started. Only a prefix of the exact owner packet may exist.
    const auto esp = root / "boot/efi";
    const auto stage = esp / "kernels" / key;
    if (fs::exists(stage)) {
        requireUnreferenced(esp, "/kernels/" + key + "/");
        const auto owner = stage / "owner";
        for (const auto &item : fs::directory_iterator(stage))
            require(item.path() == owner, "Unexpected files in pending kernel stage");
        boot.verify(0);
        if (fs::exists(owner)) {
            require(ownerRecord(abi, key).starts_with(readFile(owner, 1024)), "Conflicting kernel ownership");
            require(fs::remove(owner), "Cannot retire incomplete kernel owner");
        }
        require(fs::remove(stage) && !syncfs(boot.directory(0)), "Cannot retire incomplete kernel stage");
    }
    system.verify(0);
    require(fs::remove(pending), "Cannot close pending kernel stage");
    flush(pending.parent_path());
}

void reserveStage(const Path &root, const ResolvedLayout &layout, const MountedRole &boot,
                  const std::string &key, const std::string &abi)
{
    const auto esp = root / "boot/efi";
    const auto stage = esp / "kernels" / key;
    const auto pending = root / pendingOwner;
    const auto &part = layout[Role::Esp];
    MountedRole system(layout, Role::System, root);
    require(!fs::exists(stage) && !fs::exists(pending), "Kernel stage already exists");
    requireUnreferenced(esp, "/kernels/" + key + "/");
    const Json intent{{"schema", 1}, {"partition", part.guid}, {"filesystem", part.uuid}, {"key", key}, {"abi", abi}};
    publish(pending, intent.dump() + "\n");
    boot.verify(256 * MiB);
    require(fs::create_directory(stage), "Cannot reserve kernel stage");
    const auto bytes = ownerRecord(abi, key);
    const auto path = stage / "owner";
    {
        const Handle file(path, O_WRONLY | O_CREAT | O_EXCL, 0600);
        require(write(file.fd, bytes.data(), bytes.size()) == static_cast<ssize_t>(bytes.size())
                && !fsync(file.fd), "Cannot write kernel ownership");
    }
    flush(stage);
    flush(stage.parent_path());
    require(!syncfs(boot.directory(256 * MiB)) && readFile(path, 1024) == bytes, "Kernel ownership sync failed");
    system.verify(0);
    require(fs::remove(pending), "Cannot commit kernel ownership");
    flush(pending.parent_path());
}

void reconcile(const Path &root, const MountedRole &boot, const std::string &abi, bool reinstall)
{
    const auto esp = root / "boot/efi";
    for (const auto &item : fs::directory_iterator(esp / "kernels")) {
        const auto key = item.path().filename().string();
        if (!std::regex_match(key, std::regex("[0-9a-f-]{36}-[0-9a-f]{64}")))
            continue;
        const auto owner = parse(readFile(item.path() / "owner", 1024));
        const std::string version = owner.at("abi");
        require(kernelVersion(version) && owner.at("key") == key, "Kernel stage ownership changed");
        const auto current = entryName(esp, version);
        const auto prefix = "/kernels/" + key + "/";
        if (fs::exists(current) && readFile(current, 8192).find(prefix) != std::string::npos) {
            if (!reinstall || version == abi)
                continue;
            require(readFile(current, 8192) == readFile(entryName(item.path(), version), 8192),
                    "Unexpected retained kernel entry");
            boot.verify(0);
            fs::remove(current);
            flush(current.parent_path());
        }
        requireUnreferenced(esp, prefix);
        retire(root, boot, item.path(), version);
    }
}
} // namespace

void publishEntry(const MountedRole &boot, const Path &path, const std::string &contents)
{
    boot.verify(256 * MiB);
    if (!fs::exists(path) || readFile(path) != contents)
        publish(path, contents);
    require(!syncfs(boot.directory(256 * MiB)) && readFile(path) == contents, "Boot entry sync failed");
}

void installKernel(const Path &root, const ResolvedLayout &layout, const std::string &abi)
{
    const auto esp = root / "boot/efi";
    MountedRole boot(layout, Role::Esp, esp);
    const auto entry = entryName(esp, abi);
    const auto kernel = root / "boot" / ("vmlinuz-" + abi);
    const auto initrd = root / "boot" / ("initrd.img-" + abi);
    require(fs::is_regular_file(root / "usr/lib/modules" / abi / "modules.dep"), "Missing kernel modules");
    const auto image = measure(kernel, 128 * MiB);
    const auto ramdisk = measure(initrd, GiB);
    run({"/usr/bin/sbverify", "--cert", root / bootSource / "debian.pem", kernel});
    const auto config = root / "etc/kernel";
    if (root != "/") {
        publish(config / "install.conf", "layout=bls\n", 0644);
        publish(config / "cmdline", options(layout) + "\n", 0644);
        publish(config / "entry-token", "tilanux\n", 0644);
    }
    require(readFile(config / "cmdline", 4096) == options(layout) + "\n", "Unexpected installed kernel options");
    boot.verify(256 * MiB);
    bootDirectory(esp / "kernels");
    recoverOwner(root, layout, boot);
    reconcile(root, boot, abi, false);
    // Reinstallation can have identical files but a new root UUID.
    // The combined digest identifies both files. Never truncate a referenced
    // initrd, including during same-ABI regeneration by initramfs-tools.
    const auto key = layout[Role::System].uuid + "-" + image.hash.substr(0, 32) + ramdisk.hash.substr(0, 32);
    const auto stage = esp / "kernels" / key;
    const auto files = stage / "tilanux" / abi;
    const auto staged = entryName(stage, abi);
    const auto prefix = "/kernels/" + key + "/tilanux/" + abi + "/";
    const bool referenced = fs::exists(entry) && readFile(entry, 8192).find(prefix) != std::string::npos;
    if (!referenced) {
        boot.verify(256 * MiB + image.size + ramdisk.size + MiB);
        reserveStage(root, layout, boot, key, abi);
        kernelInstall(root, stage, abi, true);
        require(!syncfs(boot.directory(256 * MiB)), "Kernel staging sync failed");
    }
    image.check(files / "linux");
    ramdisk.check(files / ("initrd.img-" + abi));
    const auto bls = readFile(staged, 8192);
    validateEntry(bls, abi, prefix, layout);
    publishEntry(boot, entry, bls);
    publishEntry(boot, esp / "loader/loader.conf",
                 "default tilanux-[0-9]*.conf\ntimeout 0\neditor no\nauto-entries no\nconsole-mode keep\n");
    reconcile(root, boot, abi, root != "/");
}

void removeKernel(const Path &root, const ResolvedLayout &layout, const std::string &abi)
{
    const auto esp = root / "boot/efi";
    MountedRole boot(layout, Role::Esp, esp);
    const auto entry = entryName(esp, abi);
    recoverOwner(root, layout, boot);
    struct utsname info{};
    require(!uname(&info) && abi != info.release, "Cannot remove the running kernel");
    const auto running = std::string(info.release);
    require(fs::exists(entryName(esp, running)) && fs::exists(root / "boot" / ("vmlinuz-" + running)),
            "Cannot remove the last bootable kernel");
    if (fs::exists(entry)) {
        const auto text = readFile(entry, 8192);
        const auto index = text.find("\nlinux      /kernels/");
        require(index != text.npos, "Unknown kernel entry");
        const auto key = text.substr(index + std::string_view("\nlinux      /kernels/").size(), 101);
        require(std::regex_match(key, std::regex("[0-9a-f-]{36}-[0-9a-f]{64}"))
                && readFile(entryName(esp / "kernels" / key, abi), 8192) == text, "Unowned kernel entry");
        boot.verify(0);
        fs::remove(entry);
        flush(entry.parent_path());
    }
    reconcile(root, boot, abi, false);
}

void installLoader(const Path &root, const ResolvedLayout &layout)
{
    const auto esp = root / "boot/efi";
    MountedRole boot(layout, Role::Esp, esp);
    const auto source = root / bootSource;
    const auto cert = source / "tilanux.der";
    require(readFile(cert, 16384) == readFile(Path("/") / bootSource / "tilanux.der", 16384),
            "Recovery and installed EFI certificates differ");
    verifyTrust();
    const auto sums = readFile(source / "SHA256SUMS", 1024);
    std::map<std::string, Artifact> verified;
    for (const auto name : {"systemd-bootx64.efi", "mmx64.efi", "shimx64.efi", "tilanux.der", "debian.pem"}) {
        const auto artifact = measure(source / name, 2 * MiB);
        require(sums.find(artifact.hash + "  " + name + "\n") != sums.npos, "Invalid EFI package");
        verified.emplace(name, artifact);
    }
    run({"/usr/bin/sbverify", "--cert", source / "debian.pem", source / "mmx64.efi"});
    const auto pem = source / "tilanux.pem";
    run({"/usr/bin/sbverify", "--cert", pem, source / "systemd-bootx64.efi"});
    boot.verify(256 * MiB + 12 * MiB);
    for (const auto &dir : {esp / "EFI/Tilanux", esp / "EFI/BOOT"}) {
        bootDirectory(dir);
        // Debian shim's compiled-in second-stage filename. The PE is
        // exclusively the signed systemd-boot built by this package.
        for (const auto &[from, to] : std::array<std::pair<std::string, std::string>, 3>{{
                {"systemd-bootx64.efi", "grubx64.efi"}, {"mmx64.efi", "mmx64.efi"},
                {"shimx64.efi", dir.filename() == "BOOT" ? "BOOTX64.EFI" : "shimx64.efi"}}}) {
            const auto dest = dir / to;
            const auto &file = verified.at(from);
            boot.verify(256 * MiB + file.size);
            if (!fs::exists(dest) || measure(dest, 2 * MiB).hash != file.hash)
                file.copy(source / from, dest);
            file.check(dest);
            require(!syncfs(boot.directory(256 * MiB)), "Loader sync failed");
        }
    }
}

std::string recoveryEntry(const std::string &id, const Partition &part, bool candidate)
{
    const auto prefix = "/EFI/Tilanux/" + id + "/";
    const std::string title = candidate ? "Tilanux Recovery (candidate)" : "Tilanux Recovery";
    return "title " + title + "\nversion " + id + "\nlinux " + prefix + "recovery-linux\ninitrd " + prefix
        + "recovery-initrd\noptions boot=tilanux ro noresume panic=15 systemd.gpt_auto=0 " + quietBoot
        + " tilanux.release=" + id + " tilanux.kind=internal tilanux.part=" + part.guid
        + " tilanux.uuid=" + part.uuid + "\n";
}
} // namespace tilanux::installation
