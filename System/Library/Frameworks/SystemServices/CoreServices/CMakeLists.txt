find_package(TilanuxFoundation REQUIRED)

tilanux_framework_add_library(tilanux-system
    TARGET System MODULE system EXPORT TilanuxSystemTargets
    SOURCES system_info.cpp system_format.cpp process_info.cpp fileutil.cpp
    HEADERS system_info.h system_format.h process_info.h fileutil.h
    PUBLIC_LIBRARIES Tilanux::Foundation
)
tilanux_framework_add_library(tilanux-resources
    TARGET Resources MODULE system EXPORT TilanuxSystemTargets
    SOURCES procreader.cpp diskreader.cpp networkreader.cpp gpureader.cpp nvmlreader.cpp
    HEADERS procreader.h processrecord.h metrics.h diskreader.h networkreader.h gpureader.h nvmlreader.h
    PUBLIC_LIBRARIES Tilanux::System
    PRIVATE_LIBRARIES ${CMAKE_DL_LIBS}
)
tilanux_framework_export(TilanuxSystem TilanuxSystemTargets)
tilanux_framework_add_package(TilanuxSystem)
