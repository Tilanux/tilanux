// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Deployment.h"
#include "Storage.h"

#include <iostream>
#include <unistd.h>

int main(int argc, char **argv)
{
    using namespace tilanux::deployment;
    try {
        require(!getuid() && !geteuid() && argc == 2, "requires privileged media builder");
        const std::string_view mode(argv[1]);
        require(mode == "offline" || mode == "network", "expected offline or network");
        require(!clearenv() && !setenv("PATH", "/usr/sbin:/usr/bin", 1)
                && !setenv("LC_ALL", "C", 1), "builder environment");
        alarm(3600);
        composeMedium(mode == "offline" ? Medium::Offline : Medium::Network);
    } catch (const std::exception &error) {
        std::cerr << "Tilanux media: " << error.what() << std::endl;
        return 1;
    }
}
