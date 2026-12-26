# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
#
# The Setup role's composition: it starts and hosts the first-boot Setup
# Assistant and performs the session handoff the assistant asks for.
add_library(tilanux-shell-setup STATIC
    AssistantHandoffChannel.cpp
    AssistantHandoffChannel.h
    SessionHandoff.cpp
    SessionHandoff.h
    SetupAssistantProcess.cpp
    SetupAssistantProcess.h
    SetupComposition.cpp
    SetupComposition.h
)
# The handoff speaks the login screen's greeter protocol, tilanux-auth's
# GreetdBackend.
target_link_libraries(tilanux-shell-setup PUBLIC tilanux-shell-hosting tilanux-auth)
