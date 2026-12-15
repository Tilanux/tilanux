# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(DocumentList LANGUAGES CXX)
find_package(TilanuxUI 1 REQUIRED)
find_package(TilanuxSystem 1 REQUIRED)
add_executable(document-list Main.cpp)
target_link_libraries(document-list PRIVATE Tilanux::UI Tilanux::System)
install(TARGETS document-list RUNTIME DESTINATION bin)
install(FILES org.example.DocumentList.desktop DESTINATION share/applications)
