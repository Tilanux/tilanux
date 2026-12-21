// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Release.h"

#include <curl/curl.h>
#include <fcntl.h>
#include <regex>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::installation {
namespace {
constexpr std::array inputs{"system.tar.zst", "recovery.deb", "coordinator.deb", "installed.packages",
                            "sources.tsv", "packages.tsv", "components.tsv", "indexes", "versions",
                            "construction.InRelease", "construction.gpg", "closure.InRelease", "closure.gpg"};
constexpr auto keyring = "/usr/share/keyrings/tilanux-installation.gpg";

uint64_t number(const Json &value, uint64_t limit = 64 * GiB)
{
    require(value.is_number_unsigned() && value > 0 && value <= limit, "Invalid release number");
    return value.get<uint64_t>();
}

bool matches(const Json &value, const char *pattern)
{
    return value.is_string() && value.get_ref<const std::string &>().size() <= 128
        && std::regex_match(value.get_ref<const std::string &>(), std::regex(pattern));
}

struct Transfer {
    int file;
    uint64_t size;
    uint64_t limit;
    std::stop_token cancel;
};

size_t receive(char *data, size_t size, size_t count, void *opaque)
{
    auto &transfer = *static_cast<Transfer *>(opaque);
    if (size != 1 || transfer.cancel.stop_requested() || count > transfer.limit - transfer.size
        || write(transfer.file, data, count) != static_cast<ssize_t>(count))
        return 0;
    transfer.size += count;
    return count;
}

int cancelled(void *token, curl_off_t, curl_off_t, curl_off_t, curl_off_t)
{
    return static_cast<std::stop_token *>(token)->stop_requested();
}

void fetch(const Path &directory, const std::string &name, uint64_t limit, std::stop_token token)
{
    const auto destination = directory / name;
    const auto url = line("/usr/lib/tilanux/channel") + "/" + name;
    require(url.starts_with("https://"), "No approved installation channel");
    if (fs::exists(destination))
        fs::remove(destination);
    const Handle out(destination, O_WRONLY | O_CREAT | O_EXCL, 0600);
    Transfer transfer{out.fd, 0, limit, token};
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    require(bool(curl), "Cannot initialize HTTPS");
    const auto set = [&](CURLoption option, auto value) {
        require(curl_easy_setopt(curl.get(), option, value) == CURLE_OK, "HTTPS option");
    };
    set(CURLOPT_URL, url.c_str());
    set(CURLOPT_PROTOCOLS_STR, "https");
    set(CURLOPT_PROXY, "");
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_CONNECTTIMEOUT, 20L);
    set(CURLOPT_TIMEOUT, 3600L);
    set(CURLOPT_LOW_SPEED_TIME, 60L);
    set(CURLOPT_LOW_SPEED_LIMIT, 1024L);
    set(CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(limit));
    set(CURLOPT_FAILONERROR, 1L);
    set(CURLOPT_NOPROGRESS, 0L);
    set(CURLOPT_XFERINFOFUNCTION, cancelled);
    set(CURLOPT_XFERINFODATA, &token);
    set(CURLOPT_WRITEFUNCTION, receive);
    set(CURLOPT_WRITEDATA, &transfer);
    const auto status = curl_easy_perform(curl.get());
    long response = 0;
    require(curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &response) == CURLE_OK, "No server response");
    require(!token.stop_requested(), "Download cancelled");
    require(status == CURLE_OK && response == 200,
            std::string("Check connectivity, portal and clock. HTTPS ") + std::to_string(response)
            + " " + curl_easy_strerror(status));
    require(transfer.size && !fsync(out.fd), "Download write failed");
    flush(directory);
}

std::string authenticate(const Path &directory)
{
    const auto raw = readFile(directory / "release.json");
    const auto sig = readFile(directory / "release.sig", 1024);
    // Only copies inside the private job directory are handed to gpgv.
    publish(work / "signed", raw);
    publish(work / "signature", sig);
    run({"/usr/bin/gpgv", "--keyring", keyring, work / "signature", work / "signed"});
    return raw;
}
} // namespace

Release Release::decode(const std::string &raw, const Json &running, bool external)
{
    const auto root = parse(raw);
    require(root.size() == 10 && root.at("schema") == 2 && root.at("kind") == "construction"
            && root.at("environment") == "trixie-amd64-uefi-gpt" && root.at("boot") == "systemd-boot-type1"
            && root.at("notes").is_string(), "Unsupported release format");
    const auto &identity = root.at("identity");
    const auto &deploy = root.at("installation");
    const auto &kernel = root.at("kernel");
    const auto &artifacts = root.at("artifacts");
    const auto sequence = number(identity.at("sequence"), (1ULL << 53) - 1);
    const auto minimum = number(running.at("sequence"), (1ULL << 53) - 1);
    require(identity.size() == 6 && identity.at("architecture") == "amd64"
            && identity.at("channel") == "candidate" && matches(identity.at("revision"), "[0-9a-f]{40}")
            && matches(identity.at("version"), "[0-9]+[.][0-9]+[.][0-9]+")
            && (identity == running || (!external && sequence > minimum)), "Stale or unintended release");
    if (!external) {
        const auto built = number(root.at("built"), (1ULL << 53) - 1);
        const auto now = static_cast<uint64_t>(time(nullptr));
        require(built <= now + 300 && now <= built + 7 * 86400, "Expired candidate or wrong clock");
    }
    Release release;
    release.manifest = raw;
    release.version = std::to_string(sequence);
    release.id = "tilanux-" + identity.at("version").get<std::string>() + "-candidate." + release.version + "-amd64";
    release.package = "tilanux-recovery-image-" + release.id;
    require(identity.at("id") == release.id && deploy.size() == 6 && deploy.at("image") == release.package
            && deploy.at("version") == release.version && deploy.at("layout") == 1 && deploy.at("runtime") == 1
            && kernel.size() == 2 && matches(kernel.at("abi"), "[0-9.]+[+]deb13-amd64")
            && matches(kernel.at("package"), "[0-9.]+-[0-9]+([+]deb13u[0-9]+)?"), "Incompatible installation");
    release.abi = kernel.at("abi");
    require(kernel.at("package").get<std::string>().starts_with(release.abi.substr(0, release.abi.find('+')) + "-"),
            "Incompatible kernel");
    require(artifacts.is_object() && artifacts.size() <= 256, "Invalid artifact map");
    for (const auto &[name, file] : artifacts.items()) {
        require(matches(name, "[a-zA-Z0-9][a-zA-Z0-9_.-]{0,126}") && file.size() == 2
                && matches(file.at("sha256"), "[0-9a-f]{64}"), "Invalid artifact reference");
        release.files.emplace(name, Artifact{number(file.at("size")), file.at("sha256")});
    }
    uint64_t total = 0;
    for (const auto &name : inputs)
        total += release[name].size;
    const auto normal = release["stock.kernel"].size + release["installed.initramfs"].size;
    const auto rescue = release["stock.kernel"].size + release["recovery.initramfs"].size;
    const auto image = release["recovery.squashfs"].size;
    const auto packageBytes = release["recovery.deb"].size;
    require(packageBytes > image + rescue && number(deploy.at("workspace")) >= packageBytes + release["coordinator.deb"].size,
            "Incomplete Recovery package or transfer space");
    release.measurements = {2 * normal, 2 * rescue, 2 * (release["shim.efi"].size + release["mokmanager.efi"].size
                            + release["installed.efi"].size) + 8 * MiB,
                            std::max(normal, rescue), number(deploy.at("expanded")), number(deploy.at("workspace")),
                            total, 2 * image, packageBytes + 2 * rescue + 16 * MiB};
    return release;
}

Release selectRelease(bool external, std::stop_token cancel)
{
    if (!external) {
        fetch(work, "release.json", MiB, cancel);
        fetch(work, "release.sig", 1024, cancel);
    }
    auto result = Release::decode(authenticate(external ? offline : work),
                                  parse(readFile("/usr/lib/tilanux/release.json")), external);
    result["installation.gpg"].check(keyring);
    return result;
}

void discard(const Path &dir)
{
    require(dir.filename() == "acquisition" && dir.parent_path().filename() == ".tilanux", "Unknown staging area");
    if (!fs::exists(dir))
        return;
    privateDirectory(dir);
    for (auto name : inputs) {
        const auto file = dir / name;
        if (fs::exists(file)) {
            struct stat st{};
            require(!lstat(file.c_str(), &st) && !st.st_uid && S_ISREG(st.st_mode) && st.st_nlink == 1
                    && (st.st_mode & 0777) == 0600, "Unsafe staging entry");
            fs::remove(file);
        }
    }
    fs::remove(dir);
    flush(dir.parent_path());
}

void verifySource(const Release &release, const Path &dir, std::stop_token cancel)
{
    require(authenticate(dir == offline ? offline : work) == release.manifest, "Release selection changed");
    for (auto name : inputs) {
        const auto file = dir / name;
        struct stat st{};
        require(!lstat(file.c_str(), &st) && st.st_nlink == 1, "Substituted artifact");
        release[name].check(file, cancel);
    }
}

void acquire(const Release &release, const Path &dir, std::stop_token cancel, const Progress &progress)
{
    if (dir != offline) {
        discard(dir);
        privateDirectory(dir);
        require(fs::space(dir).available >= release.measurements.onlinePayload + 2 * GiB,
                "Insufficient staging space. Use external Recovery.");
        for (auto name : inputs) {
            progress("Downloading " + std::string(name) + " (" + std::to_string(release[name].size) + " bytes)");
            fetch(dir, name, release[name].size, cancel);
        }
    }
    progress("Verifying signed installation files");
    verifySource(release, dir, cancel);
    for (auto index : {"construction", "closure"}) {
        const std::string base = index;
        run({"/usr/bin/gpgv", "--keyring", dir / (base + ".gpg"), dir / (base + ".InRelease")});
    }
    const auto deb = dir / "recovery.deb";
    for (const auto &[field, expected] : std::map<std::string, std::string>{
            {"Package", release.package}, {"Version", release.version}, {"Architecture", "amd64"}})
        require(run({"/usr/bin/dpkg-deb", "-f", deb, field}) == expected + "\n", "Wrong Recovery image package");
    const auto coordinator = dir / "coordinator.deb";
    require(run({"/usr/bin/dpkg-deb", "-f", coordinator, "Package"}) == "tilanux-recovery\n"
            && run({"/usr/bin/dpkg-deb", "-f", coordinator, "Version"}) == release.version + "\n"
            && run({"/usr/bin/dpkg-deb", "-f", coordinator, "Architecture"}) == "amd64\n"
            && run({"/usr/bin/dpkg-deb", "-f", coordinator, "Depends"}) == release.package + " (= "
                + release.version + "), tilanux-recovery-deploy (= 1)\n", "Incompatible Recovery coordinator");
    progress("Checking System archive paths and metadata");
    systemArchive(release, dir, {}, cancel);
}
} // namespace tilanux::installation
