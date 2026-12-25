// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// Property-based check for the locale generation of TargetConfiguration,
// mapping one-to-one to the design's correctness properties:
//   Property 6  Locale generation idempotence.
// For any existing /etc/default/locale and /etc/locale.gen content and any
// offered locale, applying the transformation twice equals applying it once,
// and the offered locale is enabled exactly once. The oracle re-derives the
// "exactly once" and "no stray language variables" conditions by counting the
// output's lines itself; it never asks defaultLocale/localeGen to confirm their
// own output. RapidCheck runs at least 100 generated cases (its default).

// gtest first: rapidcheck/gtest.h expands gtest's FAIL() and names ::testing::
// at its own definition point.
#include <gtest/gtest.h>

#include <rapidcheck/gtest.h>

#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "TargetConfiguration.h"

namespace {

// The realistic offered locales, and the locales a generated locale.gen may
// already list. A real /etc/locale.gen names each locale on a single line, so
// the generator keeps every locale unique across the file (see contentFrom).
const std::vector<std::string> kLocales = {
    "de_DE.UTF-8", "en_US.UTF-8", "zh_CN.UTF-8", "pt_BR.UTF-8",
    "fr_FR.UTF-8", "ja_JP.UTF-8", "en_GB.UTF-8", "es_ES.UTF-8"};

bool isKnownLocale(std::string_view token)
{
    for (const std::string& locale : kLocales)
        if (token == locale)
            return true;
    return false;
}

bool isAsciiSpace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
}

// A line split at runs of ASCII whitespace, dropping empty parts. Mirrors how
// locale.gen entries are tokenised, derived here independently of the code.
std::vector<std::string> whitespaceTokens(std::string_view line)
{
    std::vector<std::string> tokens;
    size_t index = 0;
    while (index < line.size()) {
        while (index < line.size() && isAsciiSpace(line[index]))
            ++index;
        const size_t start = index;
        while (index < line.size() && !isAsciiSpace(line[index]))
            ++index;
        if (index > start)
            tokens.emplace_back(line.substr(start, index - start));
    }
    return tokens;
}

// The text's physical lines, split at '\n'. A trailing '\n' leaves one final
// empty line, which no count below matches.
std::vector<std::string_view> physicalLines(std::string_view text)
{
    std::vector<std::string_view> lines;
    size_t start = 0;
    for (size_t index = 0; index <= text.size(); ++index) {
        if (index == text.size() || text[index] == '\n') {
            lines.push_back(text.substr(start, index - start));
            start = index + 1;
        }
    }
    return lines;
}

// If the line is a locale.gen entry for one of the known locales (commented or
// not), its locale; otherwise nothing. Leading '#' are the comment marker.
std::optional<std::string> entryLocale(std::string_view line)
{
    while (line.starts_with('#'))
        line.remove_prefix(1);
    const std::vector<std::string> tokens = whitespaceTokens(line);
    if (tokens.size() == 2 && tokens[1] == "UTF-8" && isKnownLocale(tokens[0]))
        return tokens[0];
    return std::nullopt;
}

// Assembles generated lines into file content: a trailing '\n' is optional, so
// both a newline-terminated file and one without a final newline are covered.
std::string joinLines(const std::vector<std::string>& lines, bool trailingNewline)
{
    std::string text;
    for (size_t index = 0; index < lines.size(); ++index) {
        text += lines[index];
        if (index + 1 < lines.size() || trailingNewline)
            text += '\n';
    }
    return text;
}

// One physical line of a locale.gen file: a locale entry (commented or not,
// with varied whitespace and an optional CR), a comment or blank decoration, or
// an arbitrary non-entry line.
rc::Gen<std::string> localeGenLine()
{
    const auto entry = rc::gen::apply(
        [](const std::string& locale, int comment, int gap, bool carriageReturn) {
            static const char* const prefixes[] = {"", "#", "# ", "#  ", "#\t"};
            std::string line = std::string(prefixes[comment]) + locale
                + std::string(static_cast<size_t>(gap) + 1, ' ') + "UTF-8";
            if (carriageReturn)
                line += '\r';
            return line;
        },
        rc::gen::elementOf(kLocales), rc::gen::inRange(0, 5), rc::gen::inRange(0, 3),
        rc::gen::arbitrary<bool>());

    static const std::vector<std::string> decorations = {
        "# This file lists locales available to be built",
        "#", "", "   ", "# en_US ISO-8859-1"};
    // No upper-case letters, so a random line can never form "UTF-8" and masquerade
    // as an entry; even so, contentFrom de-duplicates by parsed locale.
    const auto random = rc::gen::container<std::string>(
        rc::gen::elementOf(std::string("abcdefghijkl .#-_0123456789")));
    return rc::gen::oneOf(entry, rc::gen::elementOf(decorations), random);
}

// Realistic /etc/locale.gen content: varied lines with each known locale listed
// at most once (commented or uncommented), so the "enabled exactly once"
// invariant is exercised across absent, commented and uncommented cases rather
// than against a file no system ships.
rc::Gen<std::string> localeGenContent()
{
    return rc::gen::apply(
        [](std::vector<std::string> lines, bool trailingNewline) {
            std::set<std::string> seen;
            std::vector<std::string> kept;
            for (std::string& line : lines) {
                if (const std::optional<std::string> locale = entryLocale(line)) {
                    if (!seen.insert(*locale).second)
                        continue;
                }
                kept.push_back(std::move(line));
            }
            return joinLines(kept, trailingNewline);
        },
        rc::gen::container<std::vector<std::string>>(localeGenLine()), rc::gen::arbitrary<bool>());
}

// One physical line of a /etc/default/locale file: a language variable
// assignment (any category, including the ones a new language must displace), a
// comment or blank, or an arbitrary non-assignment line.
rc::Gen<std::string> defaultLocaleLine()
{
    static const std::vector<std::string> keys = {
        "LANG=", "LANGUAGE=", "LC_ALL=", "LC_MESSAGES=", "LC_TIME=", "LC_CTYPE=", "LC_NUMERIC="};
    static const std::vector<std::string> values = {
        "de_DE.UTF-8", "en_US.UTF-8", "en_US:en", "C", "POSIX", "zh_CN.UTF-8", ""};
    const auto assignment = rc::gen::apply(
        [](const std::string& key, const std::string& value, bool carriageReturn) {
            std::string line = key + value;
            if (carriageReturn)
                line += '\r';
            return line;
        },
        rc::gen::elementOf(keys), rc::gen::elementOf(values), rc::gen::arbitrary<bool>());

    static const std::vector<std::string> decorations = {
        "#  File generated by update-locale", "", "   ", "# comment"};
    // No upper-case L/C, so a random line can never begin with LANG=, LANGUAGE=,
    // LC_ALL= or LC_MESSAGES= and be stripped unexpectedly.
    const auto random = rc::gen::container<std::string>(
        rc::gen::elementOf(std::string("abcdef_=.:- 019")));
    return rc::gen::oneOf(assignment, rc::gen::elementOf(decorations), random);
}

rc::Gen<std::string> defaultLocaleContent()
{
    return rc::gen::apply(
        [](const std::vector<std::string>& lines, bool trailingNewline) {
            return joinLines(lines, trailingNewline);
        },
        rc::gen::container<std::vector<std::string>>(defaultLocaleLine()), rc::gen::arbitrary<bool>());
}

} // namespace

// Property 6: locale generation idempotence. Over generated default-locale and
// locale.gen content and an offered locale, each transformation is idempotent,
// locale.gen enables the offered locale exactly once, and default-locale holds
// exactly one LANG line and no other language variable.
// Validates: Requirements 14.1, 14.6
RC_GTEST_PROP(LocaleGenerationProperties, GenerationIsIdempotentAndEnablesOnce, ())
{
    const std::string locale = *rc::gen::elementOf(kLocales);
    const std::string defaultContent = *defaultLocaleContent();
    const std::string genContent = *localeGenContent();

    // Idempotence: a second application changes nothing.
    const std::string defaultOnce = defaultLocale(defaultContent, locale);
    RC_ASSERT(defaultLocale(defaultOnce, locale) == defaultOnce);
    const std::string genOnce = localeGen(genContent, locale);
    RC_ASSERT(localeGen(genOnce, locale) == genOnce);

    // locale.gen enables "<locale> UTF-8" exactly once, counted independently.
    int enabled = 0;
    for (const std::string_view line : physicalLines(genOnce)) {
        if (line.starts_with('#'))
            continue;
        const std::vector<std::string> tokens = whitespaceTokens(line);
        if (tokens.size() == 2 && tokens[0] == locale && tokens[1] == "UTF-8")
            ++enabled;
    }
    RC_ASSERT(enabled == 1);

    // default-locale holds exactly one LANG=<locale> and no competing variable.
    int langLines = 0;
    for (const std::string_view line : physicalLines(defaultOnce)) {
        if (line.starts_with("LANG=")) {
            ++langLines;
            RC_ASSERT(line == "LANG=" + locale);
        }
        RC_ASSERT(!line.starts_with("LANGUAGE="));
        RC_ASSERT(!line.starts_with("LC_ALL="));
        RC_ASSERT(!line.starts_with("LC_MESSAGES="));
    }
    RC_ASSERT(langLines == 1);
}
