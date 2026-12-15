find_package(TilanuxToolkit REQUIRED)

tilanux_framework_add_library(tilanux-system
    TARGET System MODULE system EXPORT TilanuxSystemTargets
    SOURCES system_info.cpp process_info.cpp
    HEADERS system_info.h process_info.h
    PUBLIC_LIBRARIES Tilanux::ToolkitBase
)
tilanux_framework_add_library(tilanux-resources
    TARGET Resources MODULE system EXPORT TilanuxSystemTargets
    SOURCES procreader.cpp diskreader.cpp networkreader.cpp gpureader.cpp nvmlreader.cpp fileutil.cpp
    HEADERS procreader.h processrecord.h metrics.h diskreader.h networkreader.h gpureader.h nvmlreader.h fileutil.h
    PUBLIC_LIBRARIES Tilanux::System
    PRIVATE_LIBRARIES ${CMAKE_DL_LIBS}
)
tilanux_framework_export(TilanuxSystem TilanuxSystemTargets)
tilanux_framework_add_package(TilanuxSystem)
