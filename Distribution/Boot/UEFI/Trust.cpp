// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Boot.h"

#include <fcntl.h>
#include <openssl/crypto.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
const std::string shimVendor = "-605dab50-e046-4300-abb6-3dd810dd8b23";
const auto cert = Path("/") / bootSource / "tilanux.der";

bool flag(const std::string &name)
{
    const auto bytes = readFile(variables / name, 5);
    require(bytes.size() == 5 && (bytes[4] == 0 || bytes[4] == 1), "Invalid firmware security state");
    return bytes[4] == 1;
}
} // namespace

bool enrollmentRequired()
{
    if (!flag("SecureBoot" + globalVendor))
        return false;
    require(!flag("SetupMode" + globalVendor)
            && !fs::exists(variables / ("MokSBStateRT" + shimVendor))
            && (fs::exists(variables / ("MokListRT" + shimVendor))
                || fs::exists("/sys/firmware/efi/mok-variables/MokListRT")),
            "Boot through the signed Recovery shim with validation enabled");
    for (const auto *name : {"MokNew", "MokAuth", "MokDel", "MokDelAuth", "MokXNew", "MokXAuth"})
        require(!fs::exists(variables / (name + shimVendor)), "Finish pending MOK changes in MokManager first");
    // mokutil 0.7.2 returns 1 for any duplicate or blocked key, including
    // pending requests. Accept only the exact live MOK result.
    try {
        const auto result = run({"/usr/bin/mokutil", "--ignore-keyring", "--test-key", cert}, 4096, -1, 1);
        require(result == cert.string() + " is already enrolled\n", "Unexpected MOK trust result");
        return false;
    } catch (const std::exception &) {
        const auto result = run({"/usr/bin/mokutil", "--ignore-keyring", "--test-key", cert}, 4096);
        require(result == cert.string() + " is not enrolled\n", "Cannot establish EFI certificate trust");
        return true;
    }
}

void verifyTrust()
{
    require(!enrollmentRequired(), "Enroll the Tilanux certificate in MokManager before installing");
}

void requestEnrollment(std::string pin)
{
    require(pin.size() >= 8 && pin.size() <= 16 && pin.find_first_not_of("0123456789") == pin.npos,
            "Choose an 8 to 16 digit one-time code");
    require(enrollmentRequired(), "Certificate already enrolled");
    int pipefd[2];
    require(!pipe2(pipefd, O_CLOEXEC), "Cannot prepare MOK request");
    auto input = pin + "\n" + pin + "\n";
    OPENSSL_cleanse(pin.data(), pin.size());
    const auto written = write(pipefd[1], input.data(), input.size());
    close(pipefd[1]);
    OPENSSL_cleanse(input.data(), input.size());
    try {
        require(written == static_cast<ssize_t>(input.size()), "Cannot send one-time code");
        run({"/usr/bin/mokutil", "--import", cert}, 4096, pipefd[0]);
    } catch (...) {
        close(pipefd[0]);
        throw;
    }
    close(pipefd[0]);
    require(fs::exists(variables / ("MokNew" + shimVendor)) && fs::exists(variables / ("MokAuth" + shimVendor)),
            "MOK request was not recorded");
}
} // namespace tilanux::installation
