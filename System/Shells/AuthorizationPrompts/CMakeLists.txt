# Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
# See LICENSE and NOTICE at the repository root.
add_library(tilanux-shell-authorization-prompts STATIC
    BluetoothPairingDialog.cpp
    BluetoothPairingDialog.h
    NetworkDialogs.cpp
    NetworkDialogs.h
    NetworkSecretAgent.cpp
    NetworkSecretAgent.h
    SecretDialog.cpp
    SecretDialog.h
    SecretPrompts.cpp
    SecretPrompts.h
    SecretStore.cpp
    SecretStore.h
    VpnSecretFields.cpp
    VpnSecretFields.h
)
target_link_libraries(tilanux-shell-authorization-prompts PUBLIC tilanux-shell-hosting
    Tilanux::NetworkManagerClient Tilanux::BluezClient)
