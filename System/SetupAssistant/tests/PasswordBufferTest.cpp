// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The wiping password buffer: the password is wiped after use, when the
// buffer is assigned over, moved from or destroyed, and the string it was
// taken from is wiped too. The program replaces the array forms of operator
// new and delete, so the bytes a buffer frees can be read just before they
// are freed; nothing else in this program allocates arrays it inspects.

#include "PasswordBuffer.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <utility>

namespace {

// The allocation being watched, and whether it was all zero when freed.
const void* g_watched = nullptr;
size_t g_watchedSize = 0;
bool g_freed = false;
bool g_freedZeroed = false;

void inspect(void* pointer)
{
    if (!pointer || pointer != g_watched)
        return;
    const char* bytes = static_cast<const char*>(pointer);
    g_freed = true;
    g_freedZeroed = std::all_of(bytes, bytes + g_watchedSize, [](char c) { return c == 0; });
    g_watched = nullptr;
}

void watch(const tilanux::setup::PasswordBuffer& buffer)
{
    g_watched = buffer.view().data();
    g_watchedSize = buffer.size();
    g_freed = false;
    g_freedZeroed = false;
}

bool allZero(const char* bytes, size_t size)
{
    return std::all_of(bytes, bytes + size, [](char c) { return c == 0; });
}

} // namespace

void* operator new[](std::size_t size)
{
    if (void* pointer = std::malloc(size ? size : 1))
        return pointer;
    throw std::bad_alloc();
}

void operator delete[](void* pointer) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

void operator delete[](void* pointer, std::size_t) noexcept
{
    inspect(pointer);
    std::free(pointer);
}

using tilanux::setup::PasswordBuffer;
using tilanux::setup::wipeString;

TEST(PasswordBuffer, TakesThePasswordAndWipesItsSource)
{
    std::string typed = "correct horse battery";
    const char* source = typed.data();
    const size_t length = typed.size();
    PasswordBuffer buffer = PasswordBuffer::take(typed);
    EXPECT_EQ(buffer.view(), "correct horse battery");
    EXPECT_NE(buffer.view().data(), source);
    EXPECT_TRUE(typed.empty());
    // The string keeps its storage when cleared, so its bytes can be read.
    EXPECT_TRUE(allZero(source, length));
}

TEST(PasswordBuffer, IsWipedAfterUse)
{
    std::string typed = "secret";
    PasswordBuffer buffer = PasswordBuffer::take(typed);
    const char* bytes = buffer.view().data();
    buffer.wipe();
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.view(), "");
    // The allocation stays, zeroed, until the buffer goes.
    EXPECT_TRUE(allZero(bytes, 6));
}

TEST(PasswordBuffer, MovingHandsTheBytesOverWithoutACopy)
{
    std::string typed = "secret";
    PasswordBuffer source = PasswordBuffer::take(typed);
    const char* bytes = source.view().data();
    PasswordBuffer moved(std::move(source));
    EXPECT_TRUE(source.empty());
    EXPECT_EQ(moved.view(), "secret");
    EXPECT_EQ(moved.view().data(), bytes);

    PasswordBuffer assigned;
    assigned = std::move(moved);
    EXPECT_TRUE(moved.empty());
    EXPECT_EQ(assigned.view().data(), bytes);
}

TEST(PasswordBuffer, IsWipedWhenAssignedOverAndWhenDestroyed)
{
    std::string first = "first password";
    PasswordBuffer buffer = PasswordBuffer::take(first);
    watch(buffer);
    std::string second = "second";
    buffer = PasswordBuffer::take(second);
    EXPECT_TRUE(g_freed);
    EXPECT_TRUE(g_freedZeroed);
    EXPECT_EQ(buffer.view(), "second");

    {
        std::string typed = "going away";
        PasswordBuffer scoped = PasswordBuffer::take(typed);
        watch(scoped);
    }
    EXPECT_TRUE(g_freed);
    EXPECT_TRUE(g_freedZeroed);
}

TEST(PasswordBuffer, AnEmptyPasswordHoldsNothing)
{
    std::string typed;
    PasswordBuffer buffer = PasswordBuffer::take(typed);
    EXPECT_TRUE(buffer.empty());
    EXPECT_EQ(buffer.view(), "");
    buffer.wipe();
    EXPECT_TRUE(buffer.empty());
}

TEST(PasswordBuffer, WipesATransientCopy)
{
    std::string copy = "a copy of a password";
    const char* bytes = copy.data();
    const size_t length = copy.size();
    wipeString(copy);
    EXPECT_TRUE(copy.empty());
    EXPECT_TRUE(allZero(bytes, length));
}
