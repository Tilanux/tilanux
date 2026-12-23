tilanux_add_client(packagekit TARGET PackageKitClient
    SOURCES Catalog.cpp Installer.cpp Operation.cpp Transaction.cpp Updates.cpp
    HEADERS Catalog.h Installer.h Operation.h Transaction.h Updates.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
