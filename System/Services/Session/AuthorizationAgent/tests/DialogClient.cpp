// Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#include "../Dialog.h"
#include "ui/Application.h"

// Show the agent's native window without contacting PAM or requesting privileges.
int main(int argc, char *argv[])
{
    tilanux::ui::Application app(argc, argv);
    app.setApplicationId("tilanux-authorization-dialog-test");
    Dialog dialog("Authentication is required to install Tilanux.", "Test User");
    dialog.onCancel = [&] { app.quit(0); };
    dialog.onAccepted = [&] { app.quit(1); };
    dialog.show();
    return app.run();
}
