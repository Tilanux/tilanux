# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
add_library(tilanux-storage STATIC Layout.cpp Inventory.cpp Storage.cpp Table.cpp)
target_include_directories(tilanux-storage PUBLIC .)
target_link_libraries(tilanux-storage PUBLIC fdisk blkid)
