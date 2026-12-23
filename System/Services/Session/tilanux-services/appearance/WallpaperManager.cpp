// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "WallpaperManager.h"

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <thread>

#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "base/File.h"
#include "base/Hash.h"
#include "base/Paths.h"
#include "base/Strings.h"

using namespace tilanux::base;
using namespace tilanux::base::strings;
namespace fs = std::filesystem;

// An absolute path, "." and ".." resolved by name, no trailing separator.
static std::string absolutePath(const std::string &path)
{
    std::error_code error;
    std::string result = fs::absolute(path, error).lexically_normal().string();
    while (result.size() > 1 && result.back() == '/')
        result.pop_back();
    return result;
}

static bool isFile(const std::string &path)
{
    std::error_code error;
    return fs::is_regular_file(path, error);
}

static bool isDirectory(const std::string &path)
{
    std::error_code error;
    return fs::is_directory(path, error);
}

static bool exists(const std::string &path)
{
    std::error_code error;
    return fs::exists(path, error);
}

static void removeRecursively(const std::string &path)
{
    std::error_code error;
    fs::remove_all(path, error);
}

static bool contains(const std::vector<std::string> &list, const std::string &value)
{
    return std::find(list.begin(), list.end(), value) != list.end();
}

static void removeAll(std::vector<std::string> &list, const std::string &value)
{
    std::erase(list, value);
}

static const char kDefaultWallpaper[] = "/usr/share/backgrounds/tilanux/default.jpg";

// A motion wallpaper's video is an MP4; its poster is the JPEG beside it of
// the same name. The same rule holds for the system's and for imported ones.
static bool isMotionVideo(const std::string &path)
{
    return endsWith(path, ".mp4", CaseSensitivity::Insensitive);
}

static std::string posterFor(const std::string &video)
{
    return fs::path(video).replace_extension(".jpg").string();
}

static std::vector<std::string> systemWallpaperDirectories()
{
    std::vector<std::string> directories;
    for (const std::string &dataPath : paths::dataDirectories())
        directories.push_back(absolutePath(dataPath) + "/backgrounds/tilanux");
    return directories;
}

static bool isSystemWallpaper(const std::string &path)
{
    const std::string wallpaperPath = absolutePath(path);
    for (const std::string &directory : systemWallpaperDirectories()) {
        if (startsWith(wallpaperPath, directory + '/'))
            return true;
    }

    return false;
}

static std::string userWallpaperDirectory()
{
    return paths::dataHome() + "/backgrounds/tilanux/user";
}

static std::string userMotionDirectory()
{
    return userWallpaperDirectory() + "/motion";
}

static bool isManagedUserMotion(const std::string &path)
{
    return startsWith(absolutePath(path), userMotionDirectory() + '/');
}

static std::vector<std::string> systemMotionWallpapers()
{
    std::vector<std::string> videos;
    std::set<std::string> names;
    for (const std::string &directory : systemWallpaperDirectories()) {
        std::error_code error;
        for (fs::directory_iterator it(directory + "/motion", error), end; !error && it != end; it.increment(error)) {
            const std::string path = it->path().string();
            if (isMotionVideo(path) && isFile(path) && isFile(posterFor(path))
                && names.insert(it->path().filename().string()).second)
                videos.push_back(path);
        }
    }
    std::sort(videos.begin(), videos.end());
    return videos;
}

// The compositor's decoding helper, run from a worker thread for a file the
// user chose: the probe, then the poster. It never runs for the system's own
// wallpapers. Bounded in time; its environment carries nothing of the
// session's buses or displays.
static bool runMotionHelper(const std::vector<std::string> &arguments, std::chrono::seconds timeout)
{
    std::vector<std::string> environment {"PATH=/usr/bin:/bin"};
    for (const char *name : {"HOME", "XDG_CACHE_HOME", "LIBVA_DRIVER_NAME", "LIBVA_DRIVERS_PATH"}) {
        if (const char *value = std::getenv(name))
            environment.push_back(std::string(name) + '=' + value);
    }
    std::vector<char *> argv;
    argv.push_back(const_cast<char *>(TILANUX_MOTION_DECODER));
    for (const std::string &argument : arguments)
        argv.push_back(const_cast<char *>(argument.c_str()));
    argv.push_back(nullptr);
    std::vector<char *> envp;
    for (const std::string &entry : environment)
        envp.push_back(const_cast<char *>(entry.c_str()));
    envp.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid = -1;
    const int spawned = posix_spawn(&pid, TILANUX_MOTION_DECODER, &actions, nullptr, argv.data(), envp.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0)
        return false;
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    for (;;) {
        int status = 0;
        const pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == pid)
            return WIFEXITED(status) && WEXITSTATUS(status) == 0;
        if (done < 0)
            return false;
        if (std::chrono::steady_clock::now() >= deadline) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}

static bool isManagedUserWallpaper(const std::string &path)
{
    return startsWith(absolutePath(path), userWallpaperDirectory() + '/');
}

// A folder the user added is mirrored here, one directory per folder: the
// originals may be moved or deleted, and the wallpapers have to survive that.
static std::string wallpaperFolderRoot()
{
    return paths::dataHome() + "/backgrounds/tilanux/folders";
}

static std::string wallpaperFolderStore(const std::string &folder)
{
    const std::string folderHash =
            CryptographicHash::hashHex(absolutePath(folder), CryptographicHash::Algorithm::Sha256).substr(0, 16);
    return wallpaperFolderRoot() + '/' + folderHash;
}

static bool isManagedFolderWallpaper(const std::string &path)
{
    return startsWith(absolutePath(path), wallpaperFolderRoot() + '/');
}

static std::vector<std::string> imagesIn(const std::string &directory)
{
    static const char *const suffixes[] = {".jpg", ".jpeg", ".png", ".webp", ".bmp", ".tif", ".tiff", ".avif"};

    std::vector<std::string> result;
    std::error_code error;
    for (fs::recursive_directory_iterator it(directory, error), end; !error && it != end; it.increment(error)) {
        std::error_code typeError;
        if (!it->is_regular_file(typeError))
            continue;
        const std::string name = it->path().filename().string();
        const bool image = std::any_of(std::begin(suffixes), std::end(suffixes), [&name](const char *suffix) {
            return name.size() > std::string_view(suffix).size()
                    && endsWith(name, suffix, CaseSensitivity::Insensitive);
        });
        if (image)
            result.push_back(it->path().string());
    }

    return result;
}

// The copy's name carries a hash of the source path, so the same source always
// maps to the same copy and a renamed one to a new copy.
static std::string mirroredFileName(const std::string &source)
{
    const std::string sourcePath = absolutePath(source);
    const std::string pathHash =
            CryptographicHash::hashHex(sourcePath, CryptographicHash::Algorithm::Sha256).substr(0, 12);
    const std::string name = fs::path(sourcePath).filename().string();
    const size_t dot = name.rfind('.');
    const std::string baseName = dot == std::string::npos ? name : name.substr(0, dot);
    const std::string suffix = dot == std::string::npos ? std::string() : name.substr(dot + 1);
    std::string fileName = baseName + '-' + pathHash;
    if (!suffix.empty())
        fileName += '.' + toAsciiLower(suffix);
    return fileName;
}

static std::string copyWallpaperInto(const std::string &path, const std::string &destinationDirectory)
{
    if (!isFile(path))
        return path;

    const std::string sourcePath = absolutePath(path);
    if (startsWith(sourcePath, destinationDirectory + '/'))
        return sourcePath;

    std::error_code error;
    fs::create_directories(destinationDirectory, error);
    if (!isDirectory(destinationDirectory))
        return path;

    const std::string destinationPath = destinationDirectory + '/' + mirroredFileName(sourcePath);
    if (exists(destinationPath))
        return destinationPath;

    const std::optional<std::string> contents = file::read(sourcePath);
    if (!contents)
        return path;

    return file::writeAtomically(destinationPath, *contents) ? destinationPath : path;
}

// A wallpaper that ships with the system is already where it belongs.
static std::string importUserWallpaper(const std::string &path)
{
    if (isSystemWallpaper(path))
        return path;

    return copyWallpaperInto(path, userWallpaperDirectory());
}

WallpaperManager::WallpaperManager(Settings &settings)
    : m_settings(settings)
{
    m_wallpaperPath = m_settings.stringValue("Appearance/Wallpaper", kDefaultWallpaper);
    // A system wallpaper an upgrade took away (the collection is replaced
    // from release to release) gives way to the default, not to a plain
    // colour on the next start.
    if (isSystemWallpaper(m_wallpaperPath) && !exists(m_wallpaperPath)) {
        m_wallpaperPath = kDefaultWallpaper;
        if (!exists(m_wallpaperPath)) {
            for (const std::string &directory : systemWallpaperDirectories()) {
                const std::vector<std::string> images = imagesIn(directory);
                if (!images.empty()) {
                    m_wallpaperPath = images.front();
                    break;
                }
            }
        }
        m_settings.setValue("Appearance/Wallpaper", m_wallpaperPath);
    }
    // A folder stays in the list even when its source is gone: what the list
    // shows is the copy taken when the folder was added.
    for (const std::string &folder : m_settings.stringListValue("Appearance/WallpaperFolders")) {
        if (folder.empty())
            continue;
        const std::string folderPath = absolutePath(folder);
        if (!folderPath.empty() && !contains(m_wallpaperFolders, folderPath))
            m_wallpaperFolders.push_back(folderPath);
    }
    m_settings.setValue("Appearance/WallpaperFolders", m_wallpaperFolders);

    for (const std::string &path : m_settings.stringListValue("Appearance/UserWallpapers")) {
        if (!exists(path))
            continue;

        const std::string importedPath = importUserWallpaper(path);
        if (isManagedUserWallpaper(importedPath))
            m_userWallpapers.push_back(importedPath);
    }
    // An imported motion wallpaper's poster belongs to its video, not to the
    // user's still pictures.
    if (exists(m_wallpaperPath) && !isSystemWallpaper(m_wallpaperPath)
        && !isManagedFolderWallpaper(m_wallpaperPath) && !isManagedUserMotion(m_wallpaperPath)) {
        m_wallpaperPath = importUserWallpaper(m_wallpaperPath);
        m_settings.setValue("Appearance/Wallpaper", m_wallpaperPath);
        if (isManagedUserWallpaper(m_wallpaperPath) && !contains(m_userWallpapers, m_wallpaperPath))
            m_userWallpapers.insert(m_userWallpapers.begin(), m_wallpaperPath);
    }
    std::vector<std::string> unique;
    for (const std::string &path : m_userWallpapers) {
        if (!contains(unique, path))
            unique.push_back(path);
    }
    m_userWallpapers = std::move(unique);
    m_settings.setValue("Appearance/UserWallpapers", m_userWallpapers);
    m_settings.sync();
    m_backgroundType = int(m_settings.intValue("Appearance/BackgroundType", 0));
    m_backgroundColor = m_settings.stringValue("Appearance/BackgroundColor", "#2B8ADA");

    for (const std::string &video : m_settings.stringListValue("Appearance/UserMotionWallpapers")) {
        if (isManagedUserMotion(video) && isFile(video) && isFile(posterFor(video))
            && !contains(m_userMotionWallpapers, video))
            m_userMotionWallpapers.push_back(video);
    }
    m_settings.setValue("Appearance/UserMotionWallpapers", m_userMotionWallpapers);
    // A video stands only with its poster in use beside it.
    m_wallpaperMotion = m_settings.stringValue("Appearance/WallpaperMotion", std::string());
    if (!m_wallpaperMotion.empty()
        && (!isFile(m_wallpaperMotion) || posterFor(m_wallpaperMotion) != m_wallpaperPath)) {
        m_wallpaperMotion.clear();
        m_settings.setValue("Appearance/WallpaperMotion", m_wallpaperMotion);
    }
    m_animation = m_settings.boolValue("Appearance/WallpaperAnimation", true);
    m_animationDelay = std::clamp(int(m_settings.intValue("Appearance/WallpaperAnimationDelay", kDefaultAnimationDelay)),
                                  kMinimumAnimationDelay, kMaximumAnimationDelay);
    m_settings.sync();
}

WallpaperManager::~WallpaperManager() = default;

template<typename T>
void WallpaperManager::write(const std::string &key, const T &value)
{
    m_settings.setValue("Appearance/" + key, value);
    m_settings.sync();
}

std::string WallpaperManager::wallpaper() const
{
    return m_wallpaperPath;
}

void WallpaperManager::setWallpaper(const std::string &path)
{
    if (isMotionVideo(path)) {
        setMotionWallpaper(path);
        return;
    }
    clearMotion();
    setStillWallpaper(path);
}

void WallpaperManager::setStillWallpaper(const std::string &path)
{
    const std::string wallpaperPath =
            isManagedFolderWallpaper(path) ? absolutePath(path) : importUserWallpaper(path);
    if (exists(wallpaperPath) && isManagedUserWallpaper(wallpaperPath)
        && !contains(m_userWallpapers, wallpaperPath)) {
        m_userWallpapers.insert(m_userWallpapers.begin(), wallpaperPath);
        write("UserWallpapers", m_userWallpapers);
        userWallpapersChanged.emit();
    }

    if (m_wallpaperPath != wallpaperPath) {
        m_wallpaperPath = wallpaperPath;
        write("Wallpaper", wallpaperPath);
        wallpaperChanged.emit(wallpaperPath);
    }
}

std::string WallpaperManager::wallpaperMotion() const
{
    return m_wallpaperMotion;
}

std::vector<std::string> WallpaperManager::motionWallpapers() const
{
    std::vector<std::string> videos = systemMotionWallpapers();
    for (const std::string &video : m_userMotionWallpapers) {
        if (isFile(video) && isFile(posterFor(video)))
            videos.push_back(video);
    }
    return videos;
}

std::vector<std::string> WallpaperManager::motionWallpaperPosters() const
{
    std::vector<std::string> posters;
    for (const std::string &video : motionWallpapers())
        posters.push_back(posterFor(video));
    return posters;
}

void WallpaperManager::clearMotion()
{
    if (m_wallpaperMotion.empty())
        return;
    m_wallpaperMotion.clear();
    write("WallpaperMotion", m_wallpaperMotion);
    wallpaperMotionChanged.emit();
}

// The poster and the video change together: the compositor reads both from
// one change, so it never plays one wallpaper's video over another's poster.
void WallpaperManager::applyMotion(const std::string &video, const std::string &poster)
{
    const bool motionChanged = m_wallpaperMotion != video;
    m_wallpaperMotion = video;
    m_settings.setValue("Appearance/WallpaperMotion", m_wallpaperMotion);
    const bool posterChanged = m_wallpaperPath != poster;
    m_wallpaperPath = poster;
    m_settings.setValue("Appearance/Wallpaper", m_wallpaperPath);
    m_settings.sync();
    if (motionChanged)
        wallpaperMotionChanged.emit();
    if (posterChanged || motionChanged)
        wallpaperChanged.emit(m_wallpaperPath);
}

void WallpaperManager::setMotionWallpaper(const std::string &video)
{
    const std::string source = absolutePath(video);
    // The system's own, and an import already made, are ready as they are.
    if ((isSystemWallpaper(source) || isManagedUserMotion(source)) && isFile(source) && isFile(posterFor(source))) {
        applyMotion(source, posterFor(source));
        return;
    }
    if (!isFile(source)) {
        wallpaperRejected.emit(video, "The file cannot be read.");
        return;
    }
    if (m_importingMotion.contains(source))
        return;
    const std::string destination = userMotionDirectory() + '/' + mirroredFileName(source);
    m_importingMotion[source] = runInThread(
            [source, destination]() -> std::string {
                std::error_code error;
                const uintmax_t size = fs::file_size(source, error);
                if (error)
                    return "The file cannot be read.";
                if (size > (uintmax_t(1) << 30))
                    return "The video is larger than 1 GiB.";
                if (!runMotionHelper({"--probe", source}, std::chrono::seconds(15)))
                    return "The video is not an AV1 MP4 motion wallpaper this system can show.";
                fs::create_directories(fs::path(destination).parent_path(), error);
                const std::string partial = destination + ".part";
                fs::copy_file(source, partial, fs::copy_options::overwrite_existing, error);
                if (error)
                    return "The video cannot be copied.";
                fs::rename(partial, destination, error);
                if (error) {
                    fs::remove(partial, error);
                    return "The video cannot be copied.";
                }
                if (!runMotionHelper({"--poster", destination, posterFor(destination)}, std::chrono::seconds(30))) {
                    fs::remove(destination, error);
                    return "This computer cannot decode the video in hardware.";
                }
                return {};
            },
            [this, video, source, destination](std::string failure) {
                m_importingMotion.erase(source);
                if (!failure.empty()) {
                    wallpaperRejected.emit(video, failure);
                    return;
                }
                if (!contains(m_userMotionWallpapers, destination)) {
                    m_userMotionWallpapers.insert(m_userMotionWallpapers.begin(), destination);
                    write("UserMotionWallpapers", m_userMotionWallpapers);
                    motionWallpapersChanged.emit();
                }
                applyMotion(destination, posterFor(destination));
            });
}

bool WallpaperManager::wallpaperAnimation() const
{
    return m_animation;
}

void WallpaperManager::setWallpaperAnimation(bool enabled)
{
    if (m_animation == enabled)
        return;
    m_animation = enabled;
    write("WallpaperAnimation", m_animation);
    wallpaperAnimationChanged.emit();
}

int WallpaperManager::wallpaperAnimationDelay() const
{
    return m_animationDelay;
}

void WallpaperManager::setWallpaperAnimationDelay(int seconds)
{
    seconds = std::clamp(seconds, kMinimumAnimationDelay, kMaximumAnimationDelay);
    if (m_animationDelay == seconds)
        return;
    m_animationDelay = seconds;
    write("WallpaperAnimationDelay", m_animationDelay);
    wallpaperAnimationChanged.emit();
}

std::vector<std::string> WallpaperManager::userWallpapers() const
{
    return m_userWallpapers;
}

void WallpaperManager::removeUserWallpaper(const std::string &path)
{
    if (contains(m_userMotionWallpapers, path)) {
        std::error_code error;
        fs::remove(path, error);
        fs::remove(posterFor(path), error);
        removeAll(m_userMotionWallpapers, path);
        write("UserMotionWallpapers", m_userMotionWallpapers);
        motionWallpapersChanged.emit();
        if (path == m_wallpaperMotion) {
            clearMotion();
            setStillWallpaper(kDefaultWallpaper);
        }
        return;
    }
    if (!isManagedUserWallpaper(path) || !contains(m_userWallpapers, path))
        return;

    std::error_code error;
    if (exists(path) && !fs::remove(path, error))
        return;

    removeAll(m_userWallpapers, path);
    write("UserWallpapers", m_userWallpapers);

    if (path != m_wallpaperPath) {
        userWallpapersChanged.emit();
        return;
    }

    std::string replacement;
    for (const std::string &candidate : m_userWallpapers) {
        if (exists(candidate)) {
            replacement = candidate;
            break;
        }
    }

    if (replacement.empty()) {
        for (const std::string &directory : systemWallpaperDirectories()) {
            const std::vector<std::string> wallpapers = imagesIn(directory);
            if (!wallpapers.empty()) {
                replacement = wallpapers.front();
                break;
            }
        }
    }

    m_wallpaperPath = replacement;
    write("Wallpaper", replacement);
    wallpaperChanged.emit(replacement);

    if (replacement.empty())
        setBackgroundType(1);

    userWallpapersChanged.emit();
}

std::vector<std::string> WallpaperManager::wallpaperFolders() const
{
    return m_wallpaperFolders;
}

void WallpaperManager::addWallpaperFolder(const std::string &path)
{
    const std::string folderPath = absolutePath(path);
    if (!isDirectory(folderPath) || contains(m_wallpaperFolders, folderPath))
        return;

    m_wallpaperFolders.push_back(folderPath);
    write("WallpaperFolders", m_wallpaperFolders);
    syncWallpaperFolder(folderPath);
    wallpaperFoldersChanged.emit();
}

void WallpaperManager::removeWallpaperFolder(const std::string &path)
{
    const std::string folderPath = absolutePath(path);
    if (!contains(m_wallpaperFolders, folderPath))
        return;

    // The folder's copies go with it, so a wallpaper still in use is kept by
    // moving it over to the user's own wallpapers first.
    const std::string store = wallpaperFolderStore(folderPath);
    if (startsWith(m_wallpaperPath, store + '/')) {
        const std::string importedPath = importUserWallpaper(m_wallpaperPath);
        if (isManagedUserWallpaper(importedPath)) {
            m_wallpaperPath = importedPath;
            write("Wallpaper", importedPath);
            if (!contains(m_userWallpapers, importedPath)) {
                m_userWallpapers.insert(m_userWallpapers.begin(), importedPath);
                write("UserWallpapers", m_userWallpapers);
                userWallpapersChanged.emit();
            }
            wallpaperChanged.emit(importedPath);
        }
    }

    removeRecursively(store);
    removeAll(m_wallpaperFolders, folderPath);
    write("WallpaperFolders", m_wallpaperFolders);
    wallpaperFoldersChanged.emit();
}

// The copies are what the folder shows; the source is read again on every
// query so that images added to it later turn up here too. Copying a folder
// takes long enough to be worth a thread: the caller is told to ask again
// once the copies are on disk.
void WallpaperManager::syncWallpaperFolder(const std::string &folder)
{
    if (m_syncingFolders.contains(folder))
        return;

    const std::string wallpaperInUse = m_wallpaperPath;
    m_syncingFolders[folder] = runInThread(
            [folder, wallpaperInUse] {
                const std::string store = wallpaperFolderStore(folder);
                std::vector<std::string> before = imagesIn(store);
                std::sort(before.begin(), before.end());
                std::set<std::string> expected;
                for (const std::string &source : imagesIn(folder)) {
                    copyWallpaperInto(source, store);
                    expected.insert(mirroredFileName(source));
                }
                // A copy whose source was renamed, replaced or removed has no use, unless it is the
                // wallpaper in use; a source folder that is gone as a whole keeps its copies.
                if (isDirectory(folder)) {
                    for (const std::string &copy : imagesIn(store)) {
                        std::error_code error;
                        if (copy != wallpaperInUse && !expected.contains(fs::path(copy).filename().string()))
                            fs::remove(copy, error);
                    }
                }
                std::vector<std::string> after = imagesIn(store);
                std::sort(after.begin(), after.end());
                return after != before;
            },
            [this, folder](bool copied) {
                onWallpaperFolderSynced(folder, copied);
            });
}

void WallpaperManager::onWallpaperFolderSynced(const std::string &folder, bool copied)
{
    m_syncingFolders.erase(folder);

    // The folder was removed while its copies were still being made.
    if (!contains(m_wallpaperFolders, folder)) {
        removeRecursively(wallpaperFolderStore(folder));
        return;
    }

    if (copied)
        wallpaperFolderImagesChanged.emit(folder);
}

std::vector<std::string> WallpaperManager::wallpaperFolderImages(const std::string &path)
{
    const std::string folderPath = absolutePath(path);
    if (!contains(m_wallpaperFolders, folderPath))
        return {};

    syncWallpaperFolder(folderPath);
    return imagesIn(wallpaperFolderStore(folderPath));
}

int WallpaperManager::backgroundType() const
{
    return m_backgroundType;
}

void WallpaperManager::setBackgroundType(int type)
{
    if (m_backgroundType != type) {
        m_backgroundType = type;
        write("BackgroundType", m_backgroundType);
        backgroundTypeChanged.emit();
    }
}

std::string WallpaperManager::backgroundColor() const
{
    return m_backgroundColor;
}

void WallpaperManager::setBackgroundColor(const std::string &color)
{
    if (m_backgroundColor != color) {
        m_backgroundColor = color;
        write("BackgroundColor", m_backgroundColor);
        backgroundColorChanged.emit();
    }
}
