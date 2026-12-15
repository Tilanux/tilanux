# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.

find_package(TilanuxFoundation REQUIRED)

tilanux_framework_add_library(tilanux-system
    TARGET System MODULE system EXPORT TilanuxSystemTargets
    SOURCES Notifications.cpp SystemInfo.cpp SystemFormat.cpp ProcessInfo.cpp FileUtil.cpp
    HEADERS Notifications.h SystemInfo.h SystemFormat.h ProcessInfo.h FileUtil.h
    PUBLIC_LIBRARIES Tilanux::Foundation
)
tilanux_framework_add_library(tilanux-resources
    TARGET Resources MODULE system EXPORT TilanuxSystemTargets
    SOURCES ProcReader.cpp DiskReader.cpp NetworkReader.cpp GpuReader.cpp NvmlReader.cpp
    HEADERS ProcReader.h ProcessRecord.h Metrics.h DiskReader.h NetworkReader.h GpuReader.h NvmlReader.h
    PUBLIC_LIBRARIES Tilanux::System
    PRIVATE_LIBRARIES ${CMAKE_DL_LIBS}
)
tilanux_framework_export(TilanuxSystem TilanuxSystemTargets)
tilanux_framework_add_package(TilanuxSystem)
