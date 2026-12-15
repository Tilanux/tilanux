# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

cmake_minimum_required(VERSION 3.22)
project(TilanuxProtocols LANGUAGES NONE)
file(GLOB protocols CONFIGURE_DEPENDS tilanux-*.xml)
install(FILES ${protocols} DESTINATION share/tilanux/protocols)
