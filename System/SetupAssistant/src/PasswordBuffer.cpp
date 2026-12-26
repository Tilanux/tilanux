// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "PasswordBuffer.h"

#include <cstring>
#include <string.h>
#include <utility>

namespace tilanux::setup {

PasswordBuffer::~PasswordBuffer()
{
    wipe();
}

PasswordBuffer::PasswordBuffer(PasswordBuffer&& other) noexcept
    : m_data(std::move(other.m_data))
    , m_size(std::exchange(other.m_size, 0))
    , m_capacity(std::exchange(other.m_capacity, 0))
{
}

PasswordBuffer& PasswordBuffer::operator=(PasswordBuffer&& other) noexcept
{
    if (this != &other) {
        wipe();
        m_data = std::move(other.m_data);
        m_size = std::exchange(other.m_size, 0);
        m_capacity = std::exchange(other.m_capacity, 0);
    }
    return *this;
}

PasswordBuffer PasswordBuffer::take(std::string& text)
{
    PasswordBuffer buffer;
    if (!text.empty()) {
        buffer.m_data.reset(new char[text.size()]);
        std::memcpy(buffer.m_data.get(), text.data(), text.size());
        buffer.m_size = text.size();
        buffer.m_capacity = text.size();
    }
    wipeString(text);
    return buffer;
}

void PasswordBuffer::wipe()
{
    // explicit_bzero is not removed as a dead store before the free.
    if (m_data)
        explicit_bzero(m_data.get(), m_capacity);
    m_size = 0;
}

void wipeString(std::string& text)
{
    if (!text.empty())
        explicit_bzero(text.data(), text.size());
    text.clear();
}

} // namespace tilanux::setup
