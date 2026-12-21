// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deploy.h"
#include "Boot.h"

#include <fcntl.h>
#include <regex>
#include <sys/stat.h>

namespace tilanux::installation {
namespace {
Artifact artifact(const Json &item, uint64_t max)
{
    require(item.size() == 2 && item.at("size").is_number_unsigned() && item.at("sha256").is_string(),
            "Invalid Recovery artifact");
    Artifact file{item.at("size"), item.at("sha256")};
    require(file.size && file.size <= max && file.hash.size() == 64
            && file.hash.find_first_not_of("0123456789abcdef") == std::string::npos, "Invalid Recovery digest or size");
    return file;
}

Json evidence(const Image &image, const Path &volume, const Partition &part, const std::string &boot)
{
    const auto association = parse(readFile(volume / "metadata/installation-association.json", 8192));
    const auto &role = association.at("roles").at(3);
    const Handle runtime(volume / "images" / image.id / "recovery.squashfs", O_RDONLY);
    struct stat st{};
    require(role.at("partition") == part.guid && role.at("filesystem") == part.uuid && !fstat(runtime.fd, &st)
            && boot.size() == 36 && boot.find_first_not_of("0123456789abcdef-") == std::string::npos,
            "Wrong Recovery boot or association");
    return Json{{"schema", 1}, {"installation", association.at("installation")}, {"partition", part.guid},
                {"filesystem", part.uuid}, {"image", image.metadata}, {"inode", st.st_ino}, {"boot", boot}};
}
} // namespace

Image::Image(const Json &manifest)
    : metadata(manifest), id(metadata.at("release")), abi(metadata.at("abi")), package(metadata.at("package")),
      version(metadata.at("version")), runtime(artifact(metadata.at("runtime"), 8 * GiB)),
      kernel(artifact(metadata.at("kernel"), 128 * MiB)), initramfs(artifact(metadata.at("initramfs"), GiB))
{
    require(metadata.size() == 8 && metadata.at("schema") == 1 && id.size() <= 128
            && std::regex_match(id, std::regex("tilanux-[0-9]+[.][0-9]+[.][0-9]+-candidate[.][0-9]+-amd64"))
            && version.size() <= 16 && std::regex_match(version, std::regex("[1-9][0-9]*"))
            && id.ends_with("." + version + "-amd64") && package == "tilanux-recovery-image-" + id
            && abi.size() <= 80 && std::regex_match(abi, std::regex("[0-9]+([.][0-9]+)+[+]deb13-amd64")),
            "Incompatible Recovery version, package or ABI");
}

uint64_t Image::unpackBytes() const { return runtime.size + kernel.size + initramfs.size + 2 * MiB; }

Path Image::entry(const Path &esp) const { return esp / "loader/entries" / ("tilanux-recovery-" + id + ".conf"); }

void Image::checkRuntime(const Path &volume) const
{
    const auto path = volume / "images" / id;
    require(parse(readFile(path / "image-manifest.json", 8192)) == metadata, "Recovery metadata changed");
    runtime.check(path / "recovery.squashfs");
}

void Image::checkBoot(const Path &volume, const Path &esp, const Partition &part) const
{
    checkRuntime(volume);
    const auto files = esp / "EFI/Tilanux" / id;
    kernel.check(files / "recovery-linux");
    initramfs.check(files / "recovery-initrd");
    const auto text = readFile(entry(esp), 8192);
    require(text == recoveryEntry(id, part) || (text == recoveryEntry(id, part, true)
            && (fs::exists(volume / "metadata/pending.json") || fs::exists(volume / "metadata/previous.json"))),
            "Invalid Recovery boot entry");
}

void Image::checkPackage(const Path &root, bool configured) const
{
    const auto database = "--admindir=" + (root / "var/lib/dpkg").string();
    const auto status = run({"/usr/bin/dpkg-query", database, "-W", "-f=${db:Status-Status} ${Version} ${Architecture}", package});
    const auto tail = " " + version + " amd64";
    require(status == "installed" + tail || (!configured && (status == "unpacked" + tail
            || status == "half-configured" + tail)), "Recovery package version or state mismatch: " + status);
    const auto list = run({"/usr/bin/dpkg-query", database, "-L", package});
    const auto path = root / managementPath / "packages" / id;
    for (auto name : {"recovery.squashfs", "stock.kernel", "recovery.initramfs", "recovery.binding", "image-manifest.json"}) {
        const auto file = path / name;
        struct stat st{};
        require(list.find("\n/" + file.lexically_relative(root).string() + "\n") != std::string::npos
                && !lstat(file.c_str(), &st) && !st.st_uid && !(st.st_mode & 0022) && S_ISREG(st.st_mode)
                && (st.st_nlink == 1 || (st.st_nlink == 2 && file.filename() == "recovery.squashfs"
                    && fs::equivalent(file, root / managementPath / "images" / id / file.filename()))),
                "Invalid Recovery package ownership");
        flush(file);
    }
    require(parse(readFile(path / "image-manifest.json", 8192)) == metadata
            && readFile(path / "recovery.binding", 512) == id + " " + abi + " "
            + std::to_string(runtime.size) + " " + runtime.hash + "\n", "Recovery ABI or binding mismatch");
    runtime.check(path / "recovery.squashfs");
    kernel.check(path / "stock.kernel");
    initramfs.check(path / "recovery.initramfs");
}

void Image::recordReady(const Path &volume, const Partition &part) const
{
    const auto proof = evidence(*this, volume, part, line("/proc/sys/kernel/random/boot_id"));
    publish(volume / "images" / id / "ready.json", proof.dump() + "\n");
    require(parse(readFile(volume / "images" / id / "ready.json", 16384)) == proof, "Readiness write failed");
}

void Image::requireReady(const Path &volume, const Partition &part) const
{
    const auto proof = parse(readFile(volume / "images" / id / "ready.json", 16384));
    require(proof == evidence(*this, volume, part, proof.at("boot"))
            && proof.at("boot") != line("/proc/sys/kernel/random/boot_id"), "Missing independent Recovery boot evidence");
}
} // namespace tilanux::installation
