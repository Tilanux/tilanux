# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

tilanux_add_client(udisks TARGET UDisksClient
    SOURCES
        Bus.cpp
        Errors.cpp
        Guard.cpp
        Holders.cpp
        Identity.cpp
        Model.cpp
        Operations.cpp
        Parse.cpp
        System.cpp
        Tree.cpp
    HEADERS
        Backend.h
        Bus.h
        Errors.h
        Guard.h
        Holders.h
        Identity.h
        Model.h
        Operations.h
        System.h
        Tree.h
        Types.h
)
