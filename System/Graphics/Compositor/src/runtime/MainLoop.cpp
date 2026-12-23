// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "runtime/MainLoop.h"

#include "base/EventLoop.h"

namespace tilanux::core {

namespace {

MainLoop *s_instance = nullptr;

} // namespace

MainLoop::MainLoop()
    : m_loop(std::make_unique<base::EventLoop>())
    , m_previous(s_instance)
{
    s_instance = this;
}

MainLoop::~MainLoop()
{
    if (s_instance == this)
        s_instance = m_previous;
    m_loop.reset();
}

base::EventLoop *mainLoop()
{
    return s_instance ? &s_instance->loop() : nullptr;
}

} // namespace tilanux::core
