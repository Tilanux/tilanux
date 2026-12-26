// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "BootEntryCheck.h"

#include "FileDescriptor.h"

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <memory>
#include <sys/stat.h>

namespace tilanux::recovery {
namespace {

constexpr std::string_view kKernelPrefix = "vmlinuz-";
constexpr std::string_view kInitramfsPrefix = "initrd.img-";
constexpr std::string_view kRootFlags = "rootflags=";

std::vector<std::string_view> pathComponents(std::string_view path)
{
    std::vector<std::string_view> components;
    while (!path.empty()) {
        const auto end = path.find('/');
        const std::string_view component = path.substr(0, end);
        if (!component.empty())
            components.push_back(component);
        if (end == std::string_view::npos)
            break;
        path.remove_prefix(end + 1);
    }
    return components;
}

// Whether `path` is a file directly in `directory` (which ends with '/').
bool directlyIn(std::string_view path, std::string_view directory)
{
    return path.size() > directory.size() && path.starts_with(directory)
        && path.find('/', directory.size()) == std::string_view::npos;
}

std::string bootDirectory(std::string_view subvolume)
{
    return "/" + std::string(subvolume) + "/boot/";
}

// Why `file` (a kernel or an initramfs, named by `what`) is not a file of
// `boot` that exists; empty when it is.
std::string loadedFileProblem(const std::string& topLevel, const std::string& boot, const std::string& file,
                              const char* what)
{
    if (!directlyIn(file, boot))
        return std::string("the ") + what + " " + file + " is not in " + boot;
    if (const std::string problem = bootFileProblem(topLevel, file); !problem.empty())
        return std::string("the ") + what + " " + problem;
    return {};
}

bool hasOption(std::string_view options, std::string_view wanted)
{
    while (!options.empty()) {
        const auto end = options.find(',');
        if (options.substr(0, end) == wanted)
            return true;
        if (end == std::string_view::npos)
            break;
        options.remove_prefix(end + 1);
    }
    return false;
}

} // namespace

std::optional<BootEntry> bootEntryOf(const GrubMenuEntry& entry)
{
    std::optional<BootEntry> boot;
    std::vector<std::string> initramfs;
    std::vector<std::string> searched;
    for (const GrubCommand& command : entry.commands) {
        if (command.front() == "linux" && command.size() >= 2) {
            boot.emplace();
            boot->kernel = command[1];
            boot->kernelArguments.assign(command.begin() + 2, command.end());
        } else if (command.front() == "initrd") {
            initramfs.assign(command.begin() + 1, command.end());
        } else if (command.front() == "search" && command.size() >= 2
                   && std::any_of(command.begin(), command.end(),
                                  [](const std::string& word) { return word == "--fs-uuid" || word == "-u"; })
                   && !command.back().starts_with("-")) {
            searched.push_back(command.back());
        }
    }
    if (boot) {
        boot->initramfs = std::move(initramfs);
        boot->searchedUuids = std::move(searched);
    }
    return boot;
}

std::string bootFileProblem(const std::string& topLevel, std::string_view grubPath)
{
    const std::string path(grubPath);
    if (grubPath.empty() || grubPath.front() != '/')
        return path + " is not a path from the top of the file system";
    const std::vector<std::string_view> components = pathComponents(grubPath);
    if (components.empty())
        return path + " names no file";
    for (const std::string_view component : components) {
        if (component == "." || component == "..")
            return path + " contains . or ..";
    }

    std::optional<FileDescriptor> directory;
    directory.emplace(::open(topLevel.c_str(), O_PATH | O_DIRECTORY | O_CLOEXEC));
    if (!directory->isValid())
        return "cannot open " + topLevel + " to look for " + path + ": " + std::strerror(errno);
    for (std::size_t i = 0; i + 1 < components.size(); ++i) {
        const std::string name(components[i]);
        const int next = ::openat(directory->get(), name.c_str(), O_PATH | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (next < 0) {
            const int error = errno;
            if (error == ENOENT)
                return path + " does not exist";
            if (error == ENOTDIR || error == ELOOP)
                return path + " is not reached through directories alone: a part of it is a file or a symbolic link";
            return "cannot look for " + path + ": " + std::strerror(error);
        }
        directory.emplace(next);
    }

    const std::string name(components.back());
    struct stat status{};
    if (::fstatat(directory->get(), name.c_str(), &status, AT_SYMLINK_NOFOLLOW) != 0) {
        const int error = errno;
        if (error == ENOENT)
            return path + " does not exist";
        return "cannot look for " + path + ": " + std::strerror(error);
    }
    if (S_ISLNK(status.st_mode))
        return path + " is a symbolic link";
    if (!S_ISREG(status.st_mode))
        return path + " is not a regular file";
    if (status.st_size == 0)
        return path + " is empty";
    return {};
}

Outcome<std::vector<std::string>> bootableKernels(const std::string& topLevel, std::string_view subvolume)
{
    const std::string boot = bootDirectory(subvolume);
    const std::string directoryPath = topLevel + boot;
    const std::unique_ptr<DIR, int (*)(DIR*)> directory(::opendir(directoryPath.c_str()), &::closedir);
    if (!directory)
        return Failure{"cannot read " + boot + ": " + std::strerror(errno)};

    std::vector<std::string> versions;
    errno = 0;
    while (const dirent* entry = ::readdir(directory.get())) {
        const std::string_view name = entry->d_name;
        if (!name.starts_with(kKernelPrefix) || name.size() == kKernelPrefix.size())
            continue;
        const std::string version(name.substr(kKernelPrefix.size()));
        if (bootFileProblem(topLevel, boot + std::string(name)).empty()
            && bootFileProblem(topLevel, boot + std::string(kInitramfsPrefix) + version).empty())
            versions.push_back(version);
        errno = 0;
    }
    if (errno != 0)
        return Failure{"cannot read " + boot + ": " + std::strerror(errno)};
    std::sort(versions.begin(), versions.end());
    return versions;
}

std::string bootEntryProblem(const BootEntry& entry, const std::string& topLevel, std::string_view fileSystemUuid,
                             std::string_view subvolume)
{
    const std::string uuid(fileSystemUuid);
    if (entry.searchedUuids.empty())
        return "it does not select the file system by its UUID";
    for (const std::string& searched : entry.searchedUuids) {
        if (searched != uuid)
            return "it selects the file system " + searched + ", not " + uuid;
    }

    const std::string boot = bootDirectory(subvolume);
    if (std::string problem = loadedFileProblem(topLevel, boot, entry.kernel, "kernel"); !problem.empty())
        return problem;
    if (entry.initramfs.empty())
        return "it loads no initramfs";
    for (const std::string& initramfs : entry.initramfs) {
        if (std::string problem = loadedFileProblem(topLevel, boot, initramfs, "initramfs"); !problem.empty())
            return problem;
    }

    const std::string root = "root=UUID=" + uuid;
    if (std::find(entry.kernelArguments.begin(), entry.kernelArguments.end(), root) == entry.kernelArguments.end())
        return "its kernel command line does not name the file system as the root (" + root + ")";
    // The initramfs mounts the root with the last rootflags.
    const auto flags = std::find_if(entry.kernelArguments.rbegin(), entry.kernelArguments.rend(),
                                    [](const std::string& argument) { return argument.starts_with(kRootFlags); });
    const std::string wanted = "subvol=" + std::string(subvolume);
    const std::string_view options =
        flags == entry.kernelArguments.rend() ? std::string_view{} : std::string_view(*flags).substr(kRootFlags.size());
    if (!hasOption(options, wanted) && !hasOption(options, "subvol=/" + std::string(subvolume)))
        return "its kernel command line does not mount the subvolume " + std::string(subvolume) + " as the root ("
            + std::string(kRootFlags) + wanted + ")";
    return {};
}

std::vector<std::string> restoredMenuProblems(const GrubMenu& menu, const std::string& topLevel,
                                              std::string_view fileSystemUuid)
{
    if (menu.entries.empty())
        return {"the GRUB menu has no entries"};

    std::vector<std::string> problems;
    const GrubMenuEntry& first = menu.entries.front();
    const std::string which = "the first entry, \"" + first.title + "\", which GRUB starts by default,";
    if (!first.submenus.empty()) {
        problems.push_back(which + " is inside the submenu \"" + first.submenus.front() + "\"");
    } else if (const std::optional<BootEntry> boot = bootEntryOf(first); !boot) {
        problems.push_back(which + " loads no Linux kernel");
    } else if (const std::string problem = bootEntryProblem(*boot, topLevel, fileSystemUuid, "@"); !problem.empty()) {
        problems.push_back(which + " does not start the restored system: " + problem);
    }

    // No entry may point at a file of @ that is not there.
    for (std::size_t i = 1; i < menu.entries.size(); ++i) {
        const std::optional<BootEntry> entry = bootEntryOf(menu.entries[i]);
        if (!entry || !entry->kernel.starts_with("/@/"))
            continue;
        std::string problem = bootFileProblem(topLevel, entry->kernel);
        for (auto initramfs = entry->initramfs.begin(); problem.empty() && initramfs != entry->initramfs.end();
             ++initramfs)
            problem = bootFileProblem(topLevel, *initramfs);
        if (!problem.empty())
            problems.push_back("the entry \"" + menu.entries[i].title + "\" loads a file that is not there: " + problem);
    }
    return problems;
}

} // namespace tilanux::recovery
