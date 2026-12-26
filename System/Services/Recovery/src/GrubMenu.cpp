// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
#include "GrubMenu.h"

#include <cstddef>
#include <utility>

namespace tilanux::recovery {
namespace {

struct Word
{
    std::string text;
    bool brace = false; // an unquoted "{" or "}", which opens or closes a block
};

using Command = std::vector<Word>;

std::string atLine(std::size_t line)
{
    return "line " + std::to_string(line) + ": ";
}

// The script's commands, split at newlines and ';', with their words.
Outcome<std::vector<Command>> splitCommands(std::string_view script)
{
    std::vector<Command> commands;
    Command current;
    std::string word;
    bool started = false; // a word is being read, an empty quoted one too
    bool quoted = false;  // part of it was quoted or escaped
    std::size_t line = 1;

    const auto endWord = [&] {
        if (started) {
            Word finished;
            finished.brace = !quoted && (word == "{" || word == "}");
            finished.text = std::move(word);
            current.push_back(std::move(finished));
        }
        word.clear();
        started = false;
        quoted = false;
    };
    const auto endCommand = [&] {
        endWord();
        if (!current.empty())
            commands.push_back(std::move(current));
        current.clear();
    };

    for (std::size_t i = 0; i < script.size(); ++i) {
        const char c = script[i];
        if (c == '\n') {
            endCommand();
            ++line;
            continue;
        }
        if (c == ';') {
            endCommand();
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            endWord();
            continue;
        }
        if (c == '#' && !started) {
            // A comment runs to the end of the line.
            while (i + 1 < script.size() && script[i + 1] != '\n')
                ++i;
            continue;
        }
        if (c == '\'') {
            // Everything up to the next single quote, literally.
            const std::size_t end = script.find('\'', i + 1);
            if (end == std::string_view::npos)
                return Failure{atLine(line) + "a single quote is not closed"};
            for (std::size_t k = i + 1; k < end; ++k) {
                if (script[k] == '\n')
                    ++line;
            }
            word.append(script.substr(i + 1, end - i - 1));
            started = quoted = true;
            i = end;
            continue;
        }
        if (c == '"') {
            const std::size_t opened = line;
            std::size_t k = i + 1;
            bool closed = false;
            for (; k < script.size(); ++k) {
                const char d = script[k];
                if (d == '"') {
                    closed = true;
                    break;
                }
                if (d == '\\' && k + 1 < script.size()) {
                    const char escaped = script[k + 1];
                    if (escaped == '$' || escaped == '"' || escaped == '\\') {
                        word.push_back(escaped);
                        ++k;
                        continue;
                    }
                    if (escaped == '\n') {
                        // A line continuation.
                        ++line;
                        ++k;
                        continue;
                    }
                }
                if (d == '\n')
                    ++line;
                word.push_back(d);
            }
            if (!closed)
                return Failure{atLine(opened) + "a double quote is not closed"};
            started = quoted = true;
            i = k;
            continue;
        }
        if (c == '\\' && i + 1 < script.size()) {
            const char escaped = script[++i];
            if (escaped == '\n') {
                // A line continuation joins the lines.
                ++line;
                continue;
            }
            word.push_back(escaped);
            started = quoted = true;
            continue;
        }
        word.push_back(c);
        started = true;
    }
    endCommand();
    return commands;
}

bool isKeyword(const std::string& word)
{
    for (const char* keyword : {"if", "then", "else", "elif", "fi", "while", "until", "do", "done", "!"}) {
        if (word == keyword)
            return true;
    }
    return false;
}

enum class BlockKind {
    Entry,
    Submenu,
    Other, // a function or a bare block
};

struct Block
{
    BlockKind kind = BlockKind::Other;
    std::size_t entry = 0; // the entry's index, for an Entry
};

} // namespace

Outcome<GrubMenu> parseGrubMenu(std::string_view script)
{
    auto split = splitCommands(script);
    if (!split)
        return Failure{split.error()};

    GrubMenu menu;
    std::vector<Block> blocks;
    std::vector<std::string> submenus;

    // A command belongs to the innermost menu entry around it, if any.
    const auto record = [&](GrubCommand command) {
        if (command.empty())
            return;
        for (auto block = blocks.rbegin(); block != blocks.rend(); ++block) {
            if (block->kind == BlockKind::Entry) {
                menu.entries[block->entry].commands.push_back(std::move(command));
                return;
            }
        }
        menu.commands.push_back(std::move(command));
    };

    for (const Command& words : split.value()) {
        GrubCommand segment;
        for (const Word& word : words) {
            if (!word.brace) {
                if (segment.empty() && isKeyword(word.text))
                    continue;
                segment.push_back(word.text);
                continue;
            }
            if (word.text == "{") {
                // The words before it are the block's header.
                const std::string title = segment.size() > 1 ? segment[1] : std::string();
                if (!segment.empty() && segment.front() == "menuentry") {
                    GrubMenuEntry entry;
                    entry.title = title;
                    entry.submenus = submenus;
                    menu.entries.push_back(std::move(entry));
                    blocks.push_back({BlockKind::Entry, menu.entries.size() - 1});
                } else if (!segment.empty() && segment.front() == "submenu") {
                    submenus.push_back(title);
                    blocks.push_back({BlockKind::Submenu, 0});
                } else {
                    blocks.push_back({BlockKind::Other, 0});
                }
                segment.clear();
                continue;
            }
            // "}": the words before it are the block's last command.
            record(std::move(segment));
            segment.clear();
            if (blocks.empty())
                return Failure{"a closing brace has no opening one"};
            if (blocks.back().kind == BlockKind::Submenu)
                submenus.pop_back();
            blocks.pop_back();
        }
        record(std::move(segment));
    }
    if (!blocks.empty())
        return Failure{"a menu entry, submenu or function is not closed"};
    return menu;
}

} // namespace tilanux::recovery
