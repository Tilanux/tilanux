// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Transaction.h"
#include "Boot.h"
#include "Deploy.h"

#include <algorithm>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <libfdisk/libfdisk.h>

namespace tilanux::installation {
std::string name(Policy policy)
{
    switch (policy) {
    case Policy::Fresh: return "Fresh";
    case Policy::PreserveUserData: return "PreserveUserData";
    case Policy::CleanInstallation: return "CleanInstallation";
    }
    throw std::invalid_argument("Invalid installation policy");
}

Policy policyFor(const std::string &text)
{
    for (auto policy : {Policy::Fresh, Policy::PreserveUserData, Policy::CleanInstallation})
        if (name(policy) == text)
            return policy;
    throw std::invalid_argument("Explicit installation policy required");
}

Json association(const Disk &disk, const Parts &parts, const std::string &installation)
{
    require(installation.size() == 36 && installation.find_first_not_of("0123456789abcdef-") == std::string::npos,
            "Invalid installation ID");
    Json volumes = Json::array();
    for (const auto &part : parts)
        volumes.push_back({{"partition", part.guid}, {"filesystem", part.uuid},
                           {"start", part.range.start}, {"bytes", part.range.bytes}});
    return {{"schema", 1}, {"architecture", "amd64"}, {"installation", installation}, {"disk", disk.guid},
            {"roles", volumes}};
}

bool Target::dataFormatted() const
{
    return !interrupted.is_null() && interrupted.at("policy") == "CleanInstallation"
        && !parts[2].uuid.empty()
        && interrupted.at("before").at("roles")[2].at("filesystem") != parts[2].uuid
        && interrupted.at("after").at("roles")[2].at("filesystem") == parts[2].uuid;
}

Json Target::description() const
{
    return {{"drive", disk.node.string()}, {"model", disk.model}, {"identifier", disk.wwn.empty() ? disk.serial : disk.wwn},
            {"bytes", disk.geometry.bytes}, {"start", gap.start}, {"available", gap.bytes},
            {"existing", !fresh()}, {"dataFormatted", dataFormatted()}, {"installation", fresh() ? "" : association.at("installation").get<std::string>()},
            {"retry", interrupted.is_null() ? "" : interrupted.at("policy").get<std::string>()},
            {"stage", interrupted.is_null() ? "" : interrupted.at("stage").get<std::string>()}};
}

namespace {
void maintenance(const Path &dir)
{
    const Handle parent(dir, O_RDONLY | O_DIRECTORY);
    struct stat info{};
    require(!fstat(parent.fd, &info) && info.st_uid == 0 && (info.st_mode & 07777) == 0700,
            "Unprotected installation metadata");
}

void supported(const Disk &disk)
{
    require(line(disk.topology / "ro") == "0", "Read-only disk");
    for (const auto &part : disk.parts)
        require(!part.format.starts_with("crypto") && !part.format.ends_with("_member")
                && part.format != "BitLocker" && part.type != "ca7d7ccb-63ed-4c53-861c-1742536059cc"
                && part.type != "5808c8aa-7e8f-42e0-85d2-e1e90434cfb3"
                && part.type != "e6d6d379-f507-44c2-a23c-238f2a3df928"
                && part.type != "a19d880f-05fc-4d3b-a006-743f0f84911e", "Unsupported storage stack or encryption");
}

constexpr Footprint floors{1, 1, 1, 1, 1, 1, 1, 1, 1};

void discover(Inspection &inspection, const Disk &disk)
{
    const auto &source = inspection.source;
    supported(disk);
    auto ordered = disk.parts;
    std::sort(ordered.begin(), ordered.end(), [](const auto &a, const auto &b) { return a.range.start < b.range.start; });
    for (size_t i = 3; i < ordered.size(); ++i) {
        const auto &candidate = ordered[i];
        if (candidate.type != linuxType || candidate.format != "ext4" || ordered[i - 3].type != espType
            || (!source.external && candidate.guid != source.partition))
            continue;
        Target target{disk, {}, {}, {}, {}};
        std::copy_n(ordered.begin() + static_cast<ptrdiff_t>(i - 3), 4, target.parts.begin());
        const auto &p = target.parts;
        if (p[1].type != linuxType || p[2].type != linuxType)
            continue;
        const auto volume = source.external ? rescue : medium;
        Mounts mounts;
        if (source.external)
            mounts.attach(disk, candidate, volume, true);
        else
            checkVolume(disk, candidate, volume);
        const auto metadata = volume / "metadata";
        if (!fs::exists(metadata))
            continue;
        maintenance(metadata);
        if (fs::exists(metadata / "transaction.json")) {
            auto journal = parse(readFile(metadata / "transaction.json", 16384));
            if (journal.at("stage") != "complete")
                target.interrupted = std::move(journal);
        }
        if (!target.interrupted.is_null()) {
            target.association = target.interrupted.at("before");
        } else {
            target.association = parse(readFile(metadata / associationFile, 8192));
        }
        mounts.close();
        checkRoles(target, source, floors);
        inspection.targets.push_back(target);
        return;
    }
    if (!source.external)
        return;
    const Handle exclusive(disk.node, O_RDONLY | O_EXCL);
    uint64_t start = MiB;
    const auto gap = [&](uint64_t end) {
        if (end > start && end - start >= 45 * GiB)
            inspection.targets.push_back({disk, {start, end - start}, {}, {}, {}});
    };
    for (const auto &part : ordered) {
        gap(part.range.start);
        start = part.range.start + part.range.bytes;
    }
    gap(disk.geometry.bytes - MiB);
}
} // namespace

void checkRoles(const Target &target, const Source &source, const Footprint &input)
{
    const auto &disk = target.disk;
    const auto &p = target.parts;
    const auto &before = target.association;
    const auto &retry = target.interrupted;
    validateLayout(disk.geometry, {p[0].range, p[1].range, p[2].range, p[3].range}, input);
    const bool initial = !retry.is_null() && policyFor(retry.at("policy")) == Policy::Fresh;
    auto current = association(disk, p, before.at("installation"));
    auto expected = before;
    if (!retry.is_null()) {
        const auto &after = retry.at("after");
        require(after.at("disk") == disk.guid && after.at("roles").size() == p.size(), "Foreign interrupted layout");
        for (size_t i = 0; i < p.size(); ++i) {
            const auto &role = after.at("roles").at(i);
            require(role.at("partition") == p[i].guid && role.at("start") == p[i].range.start
                    && role.at("bytes") == p[i].range.bytes, "Interrupted role changed");
            if (initial && i < 3)
                require(before.at("roles").at(i).at("filesystem") == "", "Fresh retry requires newly allocated roles");
            if (i == 3 || (i == 2 && retry.at("policy") == "PreserveUserData"))
                require(role.at("filesystem") == p[i].uuid, "Protected role changed");
        }
        for (size_t i : {0U, 1U, 2U}) {
            if (i == 0 && !initial)
                continue;
            if (after.at("roles").at(i).at("filesystem") == p[i].uuid)
                expected["roles"][i]["filesystem"] = p[i].uuid;
        }
    }
    // The System superblock may be lost. All independent witnesses and
    // the exact partition extent must still agree before reuse.
    if (p[1].format.empty() && p[1].uuid.empty())
        expected["roles"][1]["filesystem"] = "";
    require(current == expected && p[3].format == "ext4" && p[3].type == linuxType
            && p[0].type == espType && p[1].type == linuxType && p[2].type == linuxType
            && (p[1].format.empty() || p[1].format == "ext4")
            && (initial || (p[2].format == "ext4" && p[0].format == "vfat" && p[0].version == "FAT32")),
            "Conflicting installation or unsupported role");
    for (size_t i = 0; i < p.size(); ++i) {
        if (i == 3 && !source.external) {
            require(p[i].guid == source.partition && p[i].uuid == source.filesystem
                    && node(disk, p[i].number) == source.device, "Wrong running Recovery");
        } else {
            const Handle guard(node(disk, p[i].number), O_RDONLY | O_EXCL);
            samePartition(disk, p[i], guard);
        }
    }
    Mounts mounts;
    if (source.external)
        mounts.attach(disk, p[3], rescue, true);
    const auto volume = source.external ? rescue : medium;
    const auto metadata = volume / "metadata";
    maintenance(metadata);
    if (!retry.is_null())
        require(parse(readFile(metadata / "transaction.json", 16384)) == retry, "Interrupted transaction changed");
    else
        require(parse(readFile(metadata / associationFile, 8192)) == before, "Recovery association changed");
    if (initial) {
        require(source.external && (!fs::exists(metadata / associationFile) || parse(readFile(metadata / associationFile, 8192)) == retry.at("after")), "Existing installation needs reinstall consent");
        if (!p[0].uuid.empty()) {
            mounts.attach(disk, p[0], esp, true);
            require(!fs::exists(esp / "EFI/Microsoft"), "Foreign EFI partition");
            if (fs::exists(esp / "EFI"))
                for (const auto &item : fs::directory_iterator(esp / "EFI"))
                    require(item.path().filename() == "Tilanux" || item.path().filename() == "BOOT", "Unexpected EFI owner");
        }
        if (!p[2].uuid.empty()) {
            mounts.attach(disk, p[2], home, true);
            for (const auto &item : fs::directory_iterator(home))
                require(item.path().filename() == "lost+found" || item.path().filename() == ".tilanux",
                        "Data is not empty. No fresh retry allowed.");
        }
    } else {
        mounts.attach(disk, p[0], esp, true);
        const auto witness = parse(readFile(esp / "EFI/Tilanux" / associationFile, 8192));
        require(witness == before || (!retry.is_null() && witness == retry.at("after")), "Wrong dedicated ESP");
        require(!fs::exists(esp / "EFI/Microsoft") && fs::exists(esp / "EFI/Tilanux/shimx64.efi"),
                "Foreign or incomplete EFI partition");
        mounts.attach(disk, p[2], home, true);
        if (target.dataFormatted()) {
            for (const auto &item : fs::directory_iterator(home))
                require(item.path().filename() == "lost+found" || item.path().filename() == ".tilanux",
                        "Unexpected files on the reformatted Data volume");
        } else {
            maintenance(home / ".tilanux");
            const auto data = parse(readFile(home / ".tilanux" / associationFile, 8192));
            require(data == before || (!retry.is_null() && data == retry.at("after")), "Data association mismatch");
        }
    }
    mounts.close();
}

void Inspection::verify() const
{
    require(runningSource() == source && disks == inventory(), "Storage topology or source changed. Inspect again.");
}

Inspection inspect()
{
    Inspection result{runningSource(), inventory(), {}, {}};
    for (const auto &disk : result.disks) {
        try {
            discover(result, disk);
        } catch (const std::exception &e) {
            result.diagnostic += disk.node.string() + " " + e.what() + "\n";
        }
    }
    result.verify();
    return result;
}

Plan prepare(const Inspection &inspection, size_t index, Policy policy, std::stop_token cancel)
{
    inspection.verify();
    const auto &selected = inspection.targets.at(index);
    const auto &source = inspection.source;
    const auto &retry = selected.interrupted;
    const bool fresh = selected.fresh() || (!retry.is_null() && policyFor(retry.at("policy")) == Policy::Fresh);
    require((policy == Policy::Fresh) == fresh && (retry.is_null() || retry.at("policy") == name(policy)),
            "Explicit policy does not match the target or interrupted transaction");
    Plan plan{inspection, index, policy, selectRelease(source.external, cancel), selected.description(), uuid(), {}, {}};
    plan.release["tilanux.der"].check(Path("/") / bootSource / "tilanux.der");
    const auto &f = plan.release.measurements;
    const auto &disk = selected.disk;
    auto &p = plan.target().parts;
    if (selected.fresh()) {
        require(source.external && source.device != disk.node, "Protected boot medium");
        const Handle file(disk.node, O_RDONLY | O_EXCL);
        sameDisk(disk, file);
        std::unique_ptr<fdisk_context, decltype(&fdisk_unref_context)> ctx(fdisk_new_context(), fdisk_unref_context);
        require(ctx && !fdisk_disable_dialogs(ctx.get(), 1)
                && !fdisk_assign_device_by_fd(ctx.get(), file.fd, disk.node.c_str(), 1), "Cannot inspect target");
        p = stageTable(ctx.get(), disk.geometry, selected.gap, f, overhead);
    } else {
        checkRoles(selected, source, f);
        if (!retry.is_null())
            require(retry.at("release") == plan.release.id && retry.at("system") == plan.release["system.tar.zst"].hash
                    && retry.at("package") == plan.release["recovery.deb"].hash,
                    "Retry requires the same verified release");
        if (!fresh) {
            Mounts mounts;
            mounts.attach(disk, p[0], esp, true);
            mounts.attach(disk, p[2], home, true);
            if (source.external)
                mounts.attach(disk, p[3], rescue, true);
            const auto volume = source.external ? rescue : medium;
            plan.summary["free"] = {fs::space(esp).available, fs::space(home).available, fs::space(volume).available};
            checkVolume(disk, p[0], esp, f.normalPairs / 2 + f.recoveryPairs / 2 + f.loaderAndTrust + 256 * MiB);
            checkVolume(disk, p[3], volume, plan.release["recovery.deb"].size + 2 * MiB + GiB);
            checkRetention(volume, esp, p[3], plan.release.id);
            if (!source.external)
                checkVolume(disk, p[2], home, f.onlinePayload + 2 * GiB);
            mounts.close();
        }
    }
    inspection.verify();
    auto &summary = plan.summary;
    summary["policy"] = name(policy);
    summary["release"] = plan.release.id;
    summary["online"] = !source.external;
    summary["payload"] = f.onlinePayload;
    for (const auto &part : p)
        summary["roles"].push_back({{"start", part.range.start}, {"bytes", part.range.bytes}, {"id", part.guid}});
    return plan;
}
} // namespace tilanux::installation
