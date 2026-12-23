# The requests the installer sends and the installation service checks: the
# options, the disk layout and the partition plan, with their D-Bus encoding.
add_library(installer-contracts STATIC
    InstallationRequest.cpp
    InstallationRequest.h
    PartitionPlan.cpp
    PartitionPlan.h
)
target_include_directories(installer-contracts PUBLIC ${PROJECT_SOURCE_DIR})
target_link_libraries(installer-contracts PUBLIC Tilanux::Foundation)
