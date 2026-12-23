// Copyright 2026 Reion Wong <reionwong@gmail.com>
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include <clocale>

#include <gtest/gtest.h>

#include "runtime/MainLoop.h"
#include "runtime/Preferences.h"
#include "TemporaryDirectory.h"

int main(int argc, char** argv)
{
    setlocale(LC_ALL, "");
    testing::InitGoogleTest(&argc, argv);
    const tilanux::test::TemporaryDirectory configHome;
    tilanux::setConfigHomeForTesting(configHome.path());
    const tilanux::core::MainLoop loop;
    const int result = RUN_ALL_TESTS();
    tilanux::setConfigHomeForTesting({});
    return result;
}
