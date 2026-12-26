// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "BootloaderReinstallation.h"

#include "CommandRunner.h"
#include "RecoveryConfiguration.h"
#include "SnapshotMenu.h"
#include "TextFile.h"

#include <chrono>
#include <filesystem>
#include <optional>
#include <system_error>

namespace tilanux::recovery {
namespace {

constexpr char kChrootProgram[] = "/usr/sbin/chroot";
constexpr char kGrubInstallProgram[] = "/usr/sbin/grub-install";
// It writes a few megabytes to the disk or the EFI system partition; a run
// this long has hung.
constexpr std::chrono::seconds kGrubInstallDeadline{600};
// debconf's database holds every package's answers; a file this large is
// not one debconf wrote.
constexpr std::size_t kMaximumDebconfBytes = 64 * 1024 * 1024;

std::string_view trim(std::string_view text)
{
    const auto first = text.find_first_not_of(" \t");
    if (first == std::string_view::npos)
        return {};
    return text.substr(first, text.find_last_not_of(" \t") - first + 1);
}

// Whether `answer` is a debconf boolean, and which; `fallback` when unanswered.
Outcome<bool> booleanAnswer(const std::map<std::string, std::string>& questions, const std::string& name,
                            bool fallback)
{
    const auto found = questions.find(name);
    if (found == questions.end() || found->second.empty())
        return fallback;
    if (found->second == "true")
        return true;
    if (found->second == "false")
        return false;
    return Failure{"debconf answers " + name + " with '" + singleLine(found->second) + "', not true or false"};
}

// A device path debconf recorded, used as one argument: /dev/ followed by
// path components without "." or "..", and no blanks or control characters.
bool isPlainDevicePath(std::string_view path)
{
    if (!path.starts_with("/dev/") || path.size() == 5 || path.back() == '/')
        return false;
    for (const char c : path) {
        if (static_cast<unsigned char>(c) <= ' ' || c == 0x7f || c == ',')
            return false;
    }
    std::string_view rest = path.substr(1);
    while (!rest.empty()) {
        const auto end = rest.find('/');
        const std::string_view component = rest.substr(0, end);
        if (component.empty() || component == "." || component == "..")
            return false;
        rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
    }
    return true;
}

Status runChrooted(const std::string& systemRoot, const std::vector<std::string>& command,
                   std::chrono::seconds deadline)
{
    std::vector<std::string> arguments{systemRoot};
    arguments.insert(arguments.end(), command.begin(), command.end());
    const std::string name = std::filesystem::path(command.front()).filename().string();
    const auto run = runCommand(kChrootProgram, arguments, deadline);
    if (!run)
        return Failure{"cannot run " + name + " in the restored system: " + run.error()};
    if (!run.value().succeeded())
        return Failure{describeCommandFailure(name + " in the restored system", run.value())};
    return Done{};
}

} // namespace

Outcome<Firmware> runningFirmware()
{
    std::error_code error;
    const bool efi = std::filesystem::is_directory("/sys/firmware/efi", error);
    if (error && error != std::errc::no_such_file_or_directory)
        return Failure{"cannot tell whether this machine started through UEFI: " + error.message()};
    return efi ? Firmware::Uefi : Firmware::Bios;
}

Outcome<std::map<std::string, std::string>> parseDebconfDatabase(std::string_view text)
{
    std::map<std::string, std::string> questions;
    std::optional<std::string> name;
    std::string value;
    std::size_t lineNumber = 0;
    std::size_t stanzaLine = 0;

    const auto finishStanza = [&]() -> Status {
        if (stanzaLine == 0)
            return Done{};
        if (!name)
            return Failure{"the debconf stanza at line " + std::to_string(stanzaLine) + " has no Name"};
        if (!questions.emplace(*name, value).second)
            return Failure{"debconf lists the question " + singleLine(*name) + " twice"};
        name.reset();
        value.clear();
        stanzaLine = 0;
        return Done{};
    };

    while (true) {
        const bool atEnd = text.empty();
        const auto end = text.find('\n');
        const std::string_view line = atEnd ? std::string_view{} : text.substr(0, end);
        if (!atEnd) {
            text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
            ++lineNumber;
        }
        if (atEnd || trim(line).empty()) {
            if (const auto finished = finishStanza(); !finished)
                return Failure{finished.error()};
            if (atEnd)
                break;
            continue;
        }
        if (stanzaLine == 0)
            stanzaLine = lineNumber;
        // An indented line continues the Variables field.
        if (line.front() == ' ' || line.front() == '\t')
            continue;
        const auto colon = line.find(':');
        if (colon == std::string_view::npos)
            return Failure{"debconf database line " + std::to_string(lineNumber) + " is malformed"};
        const std::string_view field = line.substr(0, colon);
        const std::string_view content = trim(line.substr(colon + 1));
        if (field == "Name") {
            if (name || content.empty())
                return Failure{"debconf database line " + std::to_string(lineNumber) + " is malformed"};
            name = std::string(content);
        } else if (field == "Value") {
            value = std::string(content);
        }
    }
    return questions;
}

Outcome<std::vector<std::vector<std::string>>> grubInstallCommands(
    Firmware firmware, const std::map<std::string, std::string>& questions)
{
    std::vector<std::vector<std::string>> commands;
    if (firmware == Firmware::Uefi) {
        const auto removable = booleanAnswer(questions, "grub2/force_efi_extra_removable", false);
        if (!removable)
            return Failure{removable.error()};
        const auto nvram = booleanAnswer(questions, "grub2/update_nvram", true);
        if (!nvram)
            return Failure{nvram.error()};
        // The same installation the installer made.
        std::vector<std::string> command{kGrubInstallProgram, "--target=x86_64-efi", "--efi-directory=/boot/efi",
                                         "--bootloader-id=debian", "--recheck"};
        if (removable.value())
            command.emplace_back("--force-extra-removable");
        if (!nvram.value())
            command.emplace_back("--no-nvram");
        commands.push_back(std::move(command));
        return commands;
    }

    const auto devices = questions.find("grub-pc/install_devices");
    if (devices == questions.end() || trim(devices->second).empty())
        return Failure{"debconf records no device for GRUB (grub-pc/install_devices)"};
    std::string_view list = devices->second;
    while (!list.empty()) {
        const auto end = list.find(',');
        const std::string_view device = trim(list.substr(0, end));
        list = end == std::string_view::npos ? std::string_view{} : list.substr(end + 1);
        if (!isPlainDevicePath(device))
            return Failure{"debconf names '" + singleLine(device) + "' as a GRUB device (grub-pc/install_devices), "
                           "which is not a device path"};
        commands.push_back({kGrubInstallProgram, "--target=i386-pc", "--recheck", std::string(device)});
    }
    return commands;
}

Status reinstallBootloader(const std::string& systemRoot, Firmware firmware)
{
    const auto database = readTextFile(systemRoot + kDebconfDatabaseFile, kMaximumDebconfBytes);
    if (!database)
        return Failure{"cannot read the restored system's debconf database: " + database.error()};
    if (!database.value())
        return Failure{std::string("the restored system has no debconf database (") + kDebconfDatabaseFile + ")"};
    const auto questions = parseDebconfDatabase(*database.value());
    if (!questions)
        return Failure{std::string("cannot read the restored system's ") + kDebconfDatabaseFile + ": "
                       + questions.error()};
    const auto commands = grubInstallCommands(firmware, questions.value());
    if (!commands)
        return Failure{commands.error()};
    for (const std::vector<std::string>& command : commands.value()) {
        if (const auto installed = runChrooted(systemRoot, command, kGrubInstallDeadline); !installed)
            return installed;
    }
    return runChrooted(systemRoot, {kUpdateGrubProgram}, kUpdateGrubDeadline);
}

} // namespace tilanux::recovery
