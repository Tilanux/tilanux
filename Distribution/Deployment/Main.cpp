// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deployment.h"

#include <iostream>
#include <stdexcept>
#include <string_view>
#include <unistd.h>

int main(int argc, char **argv)
{
    using namespace tilanux::deployment;
    try {
        if (geteuid() || getuid() || argc != 2)
            throw std::runtime_error("requires one privileged deployment operation");
        const std::string_view action(argv[1]);
        if (clearenv() || setenv("PATH", "/usr/sbin:/usr/bin", 1) || setenv("LC_ALL", "C", 1))
            throw std::runtime_error("environment");
        alarm(3600);
        if (action == "initialize")
            execute(Operation::Initialize);
        else if (action == "stage")
            execute(Operation::Stage);
        else if (action == "health")
            execute(Operation::Health);
        else if (action == "offline")
            execute(Operation::Offline);
        else if (action == "inspect")
            execute(Operation::Inspect);
        else if (action == "previous")
            execute(Operation::Previous);
        else if (action == "recovery")
            execute(Operation::Recovery);
        else if (action == "rollback")
            execute(Operation::Rollback);
        else if (action == "default")
            execute(Operation::RestoreDefault);
        else if (action == "prune")
            execute(Operation::Prune);
        else
            throw std::runtime_error("unknown deployment operation");
    } catch (const std::exception &error) {
        std::cerr << "Tilanux deployment: " << error.what() << std::endl;
        return 1;
    }
}
