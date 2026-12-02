titanium_add_client(packagekit TARGET PackageKitClient
    SOURCES catalog.cpp installer.cpp operation.cpp transaction.cpp updates.cpp
    HEADERS catalog.h installer.h operation.h transaction.h updates.h
)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
