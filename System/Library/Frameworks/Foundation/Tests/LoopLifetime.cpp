// Copyright (c) 2026 Asaad Khan.
// All rights reserved.
//
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "base/event_loop.h"

int main()
{
    tilanux::base::LoopHandle handle;
    {
        tilanux::base::EventLoop loop;
        handle = loop.handle();
        bool dispatched = false;
        if (!handle.post([&] {
                dispatched = true;
                loop.quit();
            }) || loop.run() != 0 || !dispatched)
            return 1;
    }
    return handle.post([] {}) ? 1 : 0;
}
