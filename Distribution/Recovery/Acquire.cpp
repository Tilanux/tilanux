// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "Install.h"

#include <curl/curl.h>
#include <charconv>
#include <fcntl.h>
#include <memory>
#include <sstream>
#include <sys/stat.h>
#include <unistd.h>

namespace tilanux::recovery {
namespace {
constexpr uint64_t MiB = 1ULL << 20;

struct Transfer {
    int file;
    uint64_t size;
    uint64_t limit;
    std::stop_token cancel;
    ~Transfer() { if (file >= 0) close(file); }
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

void fetch(const std::string &file, uint64_t limit, const Artifact *artifact, std::stop_token token)
{
    const auto destination = downloads / file;
    const Path partial = destination.string() + ".part";
    if (artifact && fs::exists(destination)) {
        artifact->check(destination);
        return;
    }
    if (!artifact)
        fs::remove(partial);
    auto offset = fs::exists(partial) ? fs::file_size(partial) : 0;
    if (offset >= limit) {
        fs::remove(partial);
        offset = 0;
    }
    Transfer transfer{open(partial.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC | O_NOFOLLOW | O_APPEND, 0600),
                      offset, limit, token};
    require(transfer.file >= 0, "Cannot stage download");
    const auto url = line("/usr/lib/tilanux/channel") + "/" + file;
    std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(), curl_easy_cleanup);
    require(bool(curl), "Cannot initialize HTTPS");
    const auto set = [&](CURLoption option, auto value) {
        require(curl_easy_setopt(curl.get(), option, value) == CURLE_OK, "HTTPS option");
    };
    set(CURLOPT_URL, url.c_str());
    set(CURLOPT_CAINFO, "/usr/lib/tilanux/channel.pem");
    set(CURLOPT_PROTOCOLS_STR, "https");
    set(CURLOPT_PROXY, "");
    set(CURLOPT_NOSIGNAL, 1L);
    set(CURLOPT_CONNECTTIMEOUT, 20L);
    set(CURLOPT_TIMEOUT, 3600L);
    set(CURLOPT_LOW_SPEED_TIME, 60L);
    set(CURLOPT_LOW_SPEED_LIMIT, 1024L);
    set(CURLOPT_MAXFILESIZE_LARGE, static_cast<curl_off_t>(limit));
    set(CURLOPT_RESUME_FROM_LARGE, static_cast<curl_off_t>(offset));
    set(CURLOPT_FAILONERROR, 1L);
    set(CURLOPT_NOPROGRESS, 0L);
    set(CURLOPT_XFERINFOFUNCTION, cancelled);
    set(CURLOPT_XFERINFODATA, &token);
    set(CURLOPT_WRITEFUNCTION, receive);
    set(CURLOPT_WRITEDATA, &transfer);
    const auto status = curl_easy_perform(curl.get());
    long response = 0;
    require(curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &response) == CURLE_OK, "No server response");
    if (status == CURLE_RANGE_ERROR || (offset && response == 200) || (response >= 300 && response < 400))
        fs::remove(partial);
    require(!token.stop_requested(), "Download cancelled");
    require(status == CURLE_OK && response == (offset ? 206 : 200),
            std::string("Check connectivity, proxy, portal and clock. HTTPS ") + std::to_string(response)
            + " " + curl_easy_strerror(status));
    require(transfer.size && !fsync(transfer.file), "Download write failed");
    if (artifact) {
        try {
            artifact->check(partial);
        } catch (...) {
            fs::remove(partial);
            throw;
        }
    }
    fs::rename(partial, destination);
    flush(downloads);
}
} // namespace

Path offlineDirectory()
{
    const auto commit = line(work / "recovery-session");
    require(checksum(commit) && line(work / "commit") == commit, "Recovery identity mismatch");
    const auto path = Path("/sysroot/ostree/tilanux") / commit;
    require(fs::canonical(path) == path, "Offline payload unavailable. Use network or external recovery.");
    return path;
}

Release acquire(Source source, std::stop_token cancel, const Progress &progress)
{
    if (source == Source::Offline) {
        const auto path = offlineDirectory();
        auto release = verify(path, 0, {});
        require(release.recovery == line(work / "commit"), "Wrong offline recovery");
        release.identity.check("/usr/lib/tilanux/release.json");
        release.checkOffline(path);
        return release;
    }
    require(source == Source::Network, "Invalid source");
    fs::create_directory(downloads);
    require(fs::canonical(downloads) == downloads, "Unsafe staging directory");
    fetch("release.json", MiB, nullptr, cancel);
    fetch("release.sig", 1024, nullptr, cancel);
    const auto release = verify(downloads, 0, {});
    const auto current = line("/usr/lib/tilanux/sequence");
    uint64_t minimum = 0;
    const auto end = current.data() + current.size();
    const auto parsed = std::from_chars(current.data(), end, minimum);
    require(parsed.ec == std::errc{} && parsed.ptr == end && release.sequence >= minimum
            && (release.sequence > minimum || release.recovery == line(work / "commit")), "Stale release");
    const auto marker = downloads / "manifest-hash";
    const auto hash = digest(downloads / "release.json");
    const bool resume = fs::exists(marker) && line(marker) == hash;
    const std::pair<std::string, const Artifact *> files[] = {
        {"manager.efi", &release.manager}, {"recovery.efi", &release.rescue},
        {"installed.efi", &release.system}, {"recovery.runtime", &release.runtime},
        {"system.full", &release.payload}};
    uint64_t remaining = 0;
    for (const auto &[name, item] : files) {
        const auto path = downloads / name;
        if (!resume) {
            fs::remove(path);
            fs::remove(path.string() + ".part");
        }
        const auto partial = path.string() + ".part";
        const auto present = fs::exists(path) ? fs::file_size(path) : fs::exists(partial) ? fs::file_size(partial) : 0;
        remaining += item->size - std::min(item->size, present);
    }
    // tmpfs reports its configured limit even when the machine cannot
    // supply those pages. Keep room for the desktop and the import.
    std::istringstream memory(read("/proc/meminfo", 65536));
    uint64_t available = 0;
    for (std::string row; std::getline(memory, row);) {
        if (row.starts_with("MemAvailable:")) {
            std::istringstream field(row.substr(13));
            std::string unit;
            require((field >> available >> unit) && unit == "kB", "Memory accounting unavailable");
            break;
        }
    }
    require(fs::space(downloads).available >= remaining + 16 * MiB
            && available >= (remaining + 1024 * MiB + 1023) / 1024, "Insufficient download space. Use offline media.");
    publish(marker, hash);
    uint64_t verified = 0;
    for (const auto &[name, item] : files) {
        progress(Stage::Acquire, "Downloading " + name + " (" + std::to_string(verified / MiB) + " MiB verified)");
        fetch(name, item->size, item, cancel);
        verified += item->size;
    }
    return release;
}
} // namespace tilanux::recovery
