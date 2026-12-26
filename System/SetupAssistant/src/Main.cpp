// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "OfferedLanguages.h"
#include "SetupAssistantWindow.h"
#include "SetupState.h"

#include "base/CommandLine.h"
#include "base/I18n.h"
#include "ui/Application.h"

using namespace tilanux;

int main(int argc, char** argv)
{
    base::CommandLineParser parser;
    parser.setApplicationDescription("Sets up Tilanux when it starts for the first time.");
    parser.setApplicationVersion(SETUP_ASSISTANT_VERSION);
    parser.addHelpOption();
    parser.addVersionOption();
    parser.process(argc, argv);

    ui::Application app(argc, argv);
    // The Setup shell hosts this window; the id matches the executable and
    // the desktop entry.
    app.setApplicationId("tilanux-setup-assistant");
    i18n::setDomain("tilanux-setup-assistant");

    // The display manager, which alone can read the root-only setup state,
    // passes the installer's hints in the setup session's environment.
    setup::SetupAssistantWindow window(setup::readOfferedLanguages(), setup::hintsFromEnvironment());
    window.activateWindow();
    return app.run();
}
