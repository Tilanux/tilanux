# SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
# SPDX-License-Identifier: BSD-3-Clause

# The turning drums, shared with the alarm editor's time picker.
add_library(clock-wheel STATIC Wheel.cpp)
target_link_libraries(clock-wheel PUBLIC clock-page clock-stopwatch)

add_library(clock-timers STATIC
    Composer.cpp
    TimerCard.cpp
    TimerMath.cpp
    TimerRing.cpp
    TimersPage.cpp
    WheelPicker.cpp
)
target_link_libraries(clock-timers PUBLIC clock-page clock-stopwatch clock-wheel clock-store clock-alarm-logic)
