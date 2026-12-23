add_library(installer-service STATIC
    AccountCreation.cpp
    AccountCreation.h
    BootloaderInstallation.cpp
    BootloaderInstallation.h
    DiskLayoutReading.cpp
    DiskLayoutReading.h
    InstallationCommands.cpp
    InstallationCommands.h
    InstallationExecution.cpp
    InstallationExecution.h
    InstallationRequestHandler.cpp
    InstallationRequestHandler.h
    LivePackageRemoval.cpp
    LivePackageRemoval.h
    PartitionCreation.cpp
    PartitionCreation.h
    PowerInhibition.cpp
    PowerInhibition.h
    StorageDeviceDiscovery.cpp
    StorageDeviceDiscovery.h
    TargetConfiguration.cpp
    TargetConfiguration.h
    TargetMounts.cpp
    TargetMounts.h
    TargetPackages.cpp
    TargetPackages.h
    TargetPreparation.cpp
    TargetPreparation.h
)
target_include_directories(installer-service PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(installer-service PUBLIC installer-contracts PRIVATE Tilanux::AccountsClient)

add_executable(tilanux-installer-service Main.cpp)
target_link_libraries(tilanux-installer-service PRIVATE installer-service)

configure_file(org.tilanux.Installer.service.in org.tilanux.Installer.service @ONLY)
configure_file(tilanux-installer.service.in tilanux-installer.service @ONLY)

install(TARGETS tilanux-installer-service DESTINATION ${CMAKE_INSTALL_LIBEXECDIR})
install(FILES org.tilanux.Installer.conf DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system.d)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/org.tilanux.Installer.service
        DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/dbus-1/system-services)
install(FILES ${CMAKE_CURRENT_BINARY_DIR}/tilanux-installer.service DESTINATION lib/systemd/system)
install(FILES org.tilanux.installer.policy DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/polkit-1/actions)
