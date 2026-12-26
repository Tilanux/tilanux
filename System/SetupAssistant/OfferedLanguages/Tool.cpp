// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// tilanux-setup-languages: the offered-language catalog for scripts. The
// image builder runs "locale-gen" to learn exactly which locales the system
// payload generates, so every language the Setup Assistant offers works
// offline.
//
//   tilanux-setup-languages locale-gen [--catalog F] [--supported F]
//
// prints one locale.gen line per offered locale, each once, spelled as the
// SUPPORTED list (default /usr/share/i18n/SUPPORTED) spells it. It fails,
// printing nothing on standard output, when the catalog is malformed or
// names a locale the SUPPORTED list does not offer in UTF-8: a build must
// never produce a payload that lacks one.

#include "OfferedLanguages.h"

#include <fstream>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr int kSuccess = 0;
constexpr int kFailure = 1;
constexpr int kUsage = 2;

int usage(std::ostream& out)
{
    out << "Usage: tilanux-setup-languages locale-gen [--catalog F] [--supported F]\n"
           "  Prints the locale.gen line of every offered language's locale.\n"
           "Options:\n"
           "  --catalog F     the catalog; default "
        << tilanux::setup::kOfferedLanguagesPath
        << "\n"
           "  --supported F   glibc's list of locales; default "
        << tilanux::setup::kSupportedLocalesPath << "\n";
    return kUsage;
}

std::optional<std::string> readText(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);
    if (!file)
        return std::nullopt;
    std::ostringstream text;
    text << file.rdbuf();
    if (file.bad())
        return std::nullopt;
    return text.str();
}

} // namespace

int main(int argc, char** argv)
{
    const std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() == 1 && (args[0] == "-h" || args[0] == "--help")) {
        usage(std::cout);
        return kSuccess;
    }
    if (args.empty() || args[0] != "locale-gen")
        return usage(std::cerr);

    std::string catalogPath = tilanux::setup::kOfferedLanguagesPath;
    std::string supportedPath = tilanux::setup::kSupportedLocalesPath;
    for (size_t i = 1; i < args.size(); ++i) {
        std::string* value = args[i] == "--catalog" ? &catalogPath
                : args[i] == "--supported"           ? &supportedPath
                                                     : nullptr;
        if (!value || i + 1 >= args.size())
            return usage(std::cerr);
        *value = args[++i];
    }

    const tilanux::setup::OfferedLanguageCatalog catalog = tilanux::setup::readOfferedLanguages(catalogPath);
    if (!catalog.ok()) {
        std::cerr << "tilanux-setup-languages: " << catalog.error << "\n";
        return kFailure;
    }
    const std::optional<std::string> supported = readText(supportedPath);
    if (!supported) {
        std::cerr << "tilanux-setup-languages: cannot read " << supportedPath << "\n";
        return kFailure;
    }
    const tilanux::setup::LocaleGeneration generation =
            tilanux::setup::deriveLocaleGeneration(catalog.languages, *supported);
    if (!generation.ok()) {
        std::cerr << "tilanux-setup-languages: " << supportedPath << ": " << generation.error << "\n";
        return kFailure;
    }

    for (const std::string& line : generation.lines)
        std::cout << line << "\n";
    std::cout.flush();
    return std::cout ? kSuccess : kFailure;
}
