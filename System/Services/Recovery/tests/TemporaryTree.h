// SPDX-FileCopyrightText: 2026 Asaad Khan
// SPDX-License-Identifier: LicenseRef-Tilanux-Proprietary
// A directory tree for one test, removed with everything in it when the
// test ends: a stand-in for a mounted Btrfs top level.
#pragma once

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace tilanux::recovery::testing {

class TemporaryTree
{
public:
    TemporaryTree()
    {
        std::string pattern = (std::filesystem::temp_directory_path() / "tilanux-recovery-test.XXXXXX").string();
        std::vector<char> buffer(pattern.begin(), pattern.end());
        buffer.push_back('\0');
        const char* created = ::mkdtemp(buffer.data());
        EXPECT_NE(created, nullptr);
        if (created)
            m_path = created;
    }
    TemporaryTree(const TemporaryTree&) = delete;
    TemporaryTree& operator=(const TemporaryTree&) = delete;
    ~TemporaryTree()
    {
        if (m_path.empty())
            return;
        std::error_code error;
        std::filesystem::remove_all(m_path, error);
    }

    const std::string& path() const { return m_path; }

    // A file at `relative` (from the tree's top) with `contents`, and its
    // directories.
    void addFile(std::string_view relative, std::string_view contents = "data")
    {
        const std::filesystem::path file = std::filesystem::path(m_path) / std::filesystem::path(relative).relative_path();
        std::filesystem::create_directories(file.parent_path());
        std::ofstream out(file, std::ios::binary | std::ios::trunc);
        out << contents;
        EXPECT_TRUE(out.good()) << file;
    }

    void addDirectory(std::string_view relative)
    {
        std::filesystem::create_directories(std::filesystem::path(m_path) / std::filesystem::path(relative).relative_path());
    }

    void addSymlink(std::string_view relative, std::string_view target)
    {
        const std::filesystem::path link = std::filesystem::path(m_path) / std::filesystem::path(relative).relative_path();
        std::filesystem::create_directories(link.parent_path());
        std::filesystem::create_symlink(std::filesystem::path(target), link);
    }

private:
    std::string m_path;
};

} // namespace tilanux::recovery::testing
