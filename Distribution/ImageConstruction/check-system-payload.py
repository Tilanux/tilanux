#!/usr/bin/env python3
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Fails unless a system payload root is clean by construction.

    check-system-payload.py ROOT [--build-archive URL] [--verify-files]

ROOT is the system payload's root: build.sh passes the root it builds, the
ISO workflow the paths it extracts from system/filesystem.squashfs. Every
rule is checked and every violation reported; any violation exits 1.

- No installer or live package, in any dpkg state (Requirement 6.1).
- No installation user, no installation sudo or Polkit rule, no passwordless
  sudo rule, no installation session entry and no display-manager automatic
  login (6.2).
- No /usr/lib/live and no installer program (6.3).
- A dpkg database that lists exactly the installed packages: every package
  fully installed, dpkg --audit silent, one file list per installed package
  and none for any other; with --verify-files, dpkg --verify finds every
  listed file as installed (6.4). --verify-files needs the whole root.
- No APT package lists, no APT source outside the installed system's
  published archives, no build-time keyring path and, with --build-archive,
  no occurrence of the build's archive address in the APT configuration or
  the keyrings; no machine identity (6.5).
- tilanux-system depends on every essential capability, on no recommended
  application and on no other Tilanux package, and recommends every optional
  application (3.1, 3.2). build.yml's Install job checks the same relations
  as behaviour: a clean install without Recommends has no Files.
- The system file chooser, previews and desktop surface files belong to
  tilanux-file-presentation alone, and no other D-Bus activation file claims
  their names (2.4, 3.6).
"""

import argparse
import configparser
import fnmatch
import os
import re
import subprocess
import sys

INSTALLATION_USER = "tilanux-installation"

# Requirement 6.1, by binary package name; the live-boot, live-config and
# Calamares families by prefix, whatever their binary packages are called.
EXCLUDED_PACKAGES = {
    "tilanux-installer",
    "tilanux-installation-environment",
    "live-boot",
    "live-config",
    "live-tools",
    "user-setup",
    "calamares",
}
EXCLUDED_PREFIXES = ("live-boot-", "live-config-", "calamares-")

# Files only the installation environment's packages install
# (tilanux-installer, tilanux-installation-environment) and live-boot's
# directory; none of them may exist in the payload, owned or not.
EXCLUDED_PATHS = (
    "usr/lib/live",
    "usr/bin/tilanux-installer",
    "usr/libexec/tilanux-installer-service",
    "usr/share/dbus-1/system.d/org.tilanux.Installer.conf",
    "usr/share/dbus-1/system-services/org.tilanux.Installer.service",
    "usr/share/polkit-1/actions/org.tilanux.installer.policy",
    "usr/lib/systemd/system/tilanux-installer.service",
    "usr/share/applications/tilanux-installer.desktop",
    "etc/xdg/autostart/tilanux-installer.desktop",
    "etc/sudoers.d/tilanux-installation",
    "usr/share/polkit-1/rules.d/60-tilanux-installation.rules",
    "etc/polkit-1/rules.d/60-tilanux-installation.rules",
    "usr/share/wayland-sessions/tilanux-installation.desktop",
    "var/lib/tilanux-installation",
)

# The installed system's APT sources: Debian's mirrors as build.sh writes
# them into etc/apt/sources.list.d/debian.sources, and the published Tilanux
# archive of tilanux-system's tilanux.sources.
ALLOWED_SOURCES = {
    "http://deb.debian.org/debian",
    "http://security.debian.org/debian-security",
    "https://tilanux.github.io/apt",
}
BUILD_KEYRING_DIRECTORY = "/run/tilanux-image"

# Requirement 3.1: the packages providing the essential capabilities, each
# a hard dependency of tilanux-system: compositor, session services, display
# manager, frameworks, file services, file presentation, desktop portal,
# System Settings, Setup Assistant, recovery, release identity, archive
# keyring, boot theme, icon theme, wallpapers and Qt integration.
ESSENTIAL = {
    "tilanux-compositor",
    "tilanux-core",
    "tilanux-dm",
    "tilanux-framework",
    "tilanux-foundation",
    "tilanux-ui1",
    "tilanux-file-services",
    "tilanux-file-presentation",
    "xdg-desktop-portal-tilanux",
    "tilanux-settings",
    "tilanux-setup-assistant",
    "tilanux-recovery",
    "tilanux-release",
    "tilanux-archive-keyring",
    "tilanux-plymouth-theme",
    "tilanux-icon-theme",
    "tilanux-wallpapers",
    "tilanux-qt-plugins",
}
# Requirement 3.2: Files, Terminal, Text Editor, Preview, Video Player,
# Calendar, Calculator, Clock, Disk Utility, Activity Monitor, System
# Information, Firefox ESR and Computer Use, recommended only.
RECOMMENDED = {
    "tilanux-filemanager",
    "tilanux-terminal",
    "tilanux-text-editor",
    "tilanux-preview",
    "tilanux-video-player",
    "tilanux-calendar",
    "tilanux-calculator",
    "tilanux-clock",
    "tilanux-disk-utility",
    "tilanux-system-monitor",
    "tilanux-system-information",
    "firefox-esr",
    "tilanux-computer-use",
}

# System/Services/FilePresentation/CMakeLists.txt: the resident process
# (chooser, Quick Look, desktop surface), their D-Bus activation, the mount
# rule they need without Files, and the library Files links.
FILE_PRESENTATION = "tilanux-file-presentation"
FILE_PRESENTATION_PATHS = (
    "/usr/bin/tilanux-file-presentation",
    "/usr/share/dbus-1/services/org.tilanux.FileChooser.service",
    "/usr/share/dbus-1/services/org.tilanux.FilePreview.service",
    "/usr/share/polkit-1/rules.d/60-tilanux-file-presentation.rules",
)
FILE_PRESENTATION_LIBRARY = "/usr/lib/*/libfilepresentation.so.*"
FILE_PRESENTATION_NAMES = {"org.tilanux.FileChooser", "org.tilanux.FilePreview"}

failures = []


def fail(message):
    failures.append(message)


def ok(message):
    print(f"  ok   {message}")


class Root:
    """Paths of the payload, symbolic links resolved inside it, never on the
    host that checks it (var/lib/dbus/machine-id links to /etc/machine-id)."""

    def __init__(self, path):
        self.path = os.path.realpath(path)

    def resolve(self, relative):
        pending = [part for part in relative.split("/") if part not in ("", ".")]
        current = []
        hops = 0
        while pending:
            part = pending.pop(0)
            if part == "..":
                if current:
                    current.pop()
                continue
            candidate = os.path.join(self.path, *current, part)
            if os.path.islink(candidate):
                hops += 1
                if hops > 40:
                    raise OSError(f"too many symbolic links below {relative}")
                target = os.readlink(candidate)
                if target.startswith("/"):
                    current = []
                pending = [p for p in target.split("/") if p not in ("", ".")] + pending
                continue
            current.append(part)
        return os.path.join(self.path, *current)

    def exists(self, relative):
        candidate = os.path.join(self.path, relative)
        return os.path.lexists(candidate) or os.path.exists(self.resolve(relative))

    def read(self, relative):
        with open(self.resolve(relative), "rb") as handle:
            return handle.read()

    def text(self, relative):
        return self.read(relative).decode("utf-8", errors="replace")

    def files(self, relative):
        """Every regular file below a directory, as root-relative paths."""
        top = self.resolve(relative)
        found = []
        if not os.path.isdir(top):
            return found
        for directory, _, names in os.walk(top):
            for name in sorted(names):
                path = os.path.join(directory, name)
                if os.path.isfile(path) and not os.path.islink(path):
                    found.append(os.path.relpath(path, self.path))
        return sorted(found)


def stanzas(text):
    """deb822 paragraphs as dictionaries, continuation lines joined."""
    result = []
    for block in re.split(r"\n\s*\n", text):
        fields = {}
        key = None
        for line in block.split("\n"):
            if not line or line.startswith("#"):
                continue
            if line[0] in " \t" and key:
                fields[key] += "\n" + line.strip()
                continue
            key, sep, value = line.partition(":")
            if not sep:
                key = None
                continue
            fields[key.strip()] = value.strip()
        if fields:
            result.append(fields)
    return result


def relation_names(value):
    """Package names of a Depends-style field, every alternative included."""
    names = set()
    for clause in value.split(","):
        for alternative in clause.split("|"):
            name = re.sub(r"\(.*?\)|\[.*?\]|<.*?>", "", alternative).strip()
            name = name.split(":")[0]
            if name:
                names.add(name)
    return names


def run(arguments):
    return subprocess.run(arguments, capture_output=True, text=True, check=False)


def check_packages(status):
    names = {(p.get("Package", ""), p.get("Status", "")) for p in status}
    excluded = sorted(
        f"{name} ({state})"
        for name, state in names
        if name in EXCLUDED_PACKAGES or name.startswith(EXCLUDED_PREFIXES)
    )
    if excluded:
        fail("installer or live packages are in the payload's dpkg database: " + ", ".join(excluded))
    else:
        ok("no installer or live package in any dpkg state")


def check_database(root, status, admindir, verify_files):
    unclean = sorted(
        f"{p.get('Package')} ({p.get('Status')})" for p in status if p.get("Status") != "install ok installed"
    )
    if unclean:
        fail("dpkg lists packages that are not fully installed: " + ", ".join(unclean))
    audit = run(["dpkg", f"--admindir={admindir}", "--audit"])
    if audit.returncode != 0 or audit.stdout.strip() or audit.stderr.strip():
        fail(f"dpkg --audit of the payload reports (exit {audit.returncode}):\n{audit.stdout}{audit.stderr}")
    installed = {p["Package"] for p in status if p.get("Status") == "install ok installed"}
    info = os.path.join(admindir, "info")
    listed = {name[: -len(".list")].split(":")[0] for name in os.listdir(info) if name.endswith(".list")}
    if installed - listed:
        fail("installed packages without a dpkg file list: " + ", ".join(sorted(installed - listed)))
    if listed - installed:
        fail("dpkg file lists of packages that are not installed: " + ", ".join(sorted(listed - installed)))
    if not unclean and installed == listed and audit.returncode == 0 and not audit.stdout.strip():
        ok(f"dpkg database: {len(installed)} packages, all fully installed, one file list each")
    if verify_files:
        verify = run(["dpkg", f"--root={root.path}", "--verify", "--verify-format=rpm"])
        if verify.returncode != 0 or verify.stdout.strip() or verify.stderr.strip():
            lines = (verify.stdout + verify.stderr).splitlines()
            fail(
                f"dpkg --verify of the payload reports {len(lines)} discrepancies (exit {verify.returncode}):\n"
                + "\n".join(lines[:100])
            )
        else:
            ok("dpkg --verify: every listed file is installed as its package ships it")


def check_users(root):
    clean = True
    for name, member_fields in (
        ("etc/passwd", ()),
        ("etc/shadow", ()),
        ("etc/group", (3,)),
        ("etc/gshadow", (2, 3)),
        ("etc/subuid", ()),
        ("etc/subgid", ()),
    ):
        if not root.exists(name):
            if name in ("etc/passwd", "etc/shadow", "etc/group"):
                fail(f"the payload has no {name} to check")
                clean = False
            continue
        for number, line in enumerate(root.text(name).splitlines(), 1):
            fields = line.split(":")
            members = {m for i in member_fields if i < len(fields) for m in fields[i].split(",")}
            if fields[0] == INSTALLATION_USER or INSTALLATION_USER in members:
                fail(f"{name}:{number} ({fields[0]}) names the installation user {INSTALLATION_USER}")
                clean = False
    if clean:
        ok(f"no {INSTALLATION_USER} account, group or membership")


def active_lines(text):
    return [line for line in text.splitlines() if line.strip() and not line.lstrip().startswith("#")]


def check_authorization(root):
    clean = True
    for path in ["etc/sudoers"] + root.files("etc/sudoers.d"):
        if not root.exists(path):
            continue
        for line in active_lines(root.text(path)):
            if "NOPASSWD" in line or INSTALLATION_USER in line:
                fail(f"{path} grants passwordless or installation-user sudo: {line.strip()}")
                clean = False
    for directory in ("etc/polkit-1/rules.d", "usr/share/polkit-1/rules.d"):
        for path in root.files(directory):
            if INSTALLATION_USER in root.text(path):
                fail(f"{path} is a Polkit rule for the installation user")
                clean = False
    if clean:
        ok("no passwordless or installation sudo rule, no installation Polkit rule")


def check_sessions(root):
    clean = True
    if root.exists("etc/tilanux-dm.conf"):
        parser = configparser.ConfigParser(interpolation=None, strict=False)
        parser.optionxform = str
        try:
            parser.read_string(root.text("etc/tilanux-dm.conf"))
        except configparser.Error as error:
            fail(f"etc/tilanux-dm.conf cannot be read: {error}")
            clean = False
        else:
            user = parser.get("Autologin", "User", fallback="").strip()
            if user:
                fail(f"etc/tilanux-dm.conf logs {user} in automatically")
                clean = False
    for directory in ("usr/share/wayland-sessions", "usr/share/xsessions"):
        for path in root.files(directory):
            for line in root.text(path).splitlines():
                if line.startswith(("Exec=", "TryExec=")) and (
                    re.search(r"--role[ =](installation|setup)\b", line) or "tilanux-installer" in line
                ):
                    fail(f"{path} is an installation or setup session entry: {line}")
                    clean = False
    if clean:
        ok("no display-manager automatic login and no installation session entry")


def check_paths(root):
    present = [path for path in EXCLUDED_PATHS if root.exists(path)]
    for path in present:
        fail(f"the payload contains /{path}")
    if not present:
        ok("no /usr/lib/live and no installation-environment file")


def apt_sources(root):
    """(file, URI, Signed-By) of every source APT reads."""
    entries = []
    files = ["etc/apt/sources.list"] + [
        f for f in root.files("etc/apt/sources.list.d") if f.endswith((".list", ".sources"))
    ]
    for path in files:
        if not root.exists(path):
            continue
        text = root.text(path)
        if path.endswith(".sources"):
            for paragraph in stanzas(text):
                if paragraph.get("Enabled", "yes").lower() == "no":
                    continue
                for uri in paragraph.get("URIs", "").split():
                    entries.append((path, uri, paragraph.get("Signed-By", "")))
            continue
        for line in active_lines(text):
            match = re.match(r"\s*deb(?:-src)?\s+(?:\[([^\]]*)\]\s+)?(\S+)", line)
            if not match:
                fail(f"{path} has an unreadable source line: {line.strip()}")
                continue
            options = match.group(1) or ""
            signed = re.search(r"signed-by=(\S+)", options)
            entries.append((path, match.group(2), signed.group(1) if signed else ""))
    return entries


def check_apt(root, build_archive):
    clean = True
    lists = root.resolve("var/lib/apt/lists")
    if os.path.isdir(lists):
        for directory, _, names in os.walk(lists):
            for name in names:
                relative = os.path.relpath(os.path.join(directory, name), lists)
                if relative != "lock":
                    fail(f"the payload carries the APT list var/lib/apt/lists/{relative}")
                    clean = False
    for path, uri, signed in apt_sources(root):
        if uri.rstrip("/") not in ALLOWED_SOURCES:
            fail(f"{path} names the APT source {uri}, not one the installed system uses")
            clean = False
        if signed.startswith(BUILD_KEYRING_DIRECTORY):
            fail(f"{path} is signed by the build-time keyring {signed}")
            clean = False
    needles = [BUILD_KEYRING_DIRECTORY.encode()]
    if build_archive and build_archive.rstrip("/") not in ALLOWED_SOURCES:
        needles.append(build_archive.rstrip("/").encode())
    for path in root.files("etc/apt") + root.files("usr/share/keyrings"):
        data = root.read(path)
        for needle in needles:
            if needle in data:
                fail(f"{path} carries the build-time {needle.decode()}")
                clean = False
    if clean:
        ok("no APT list, only the installed system's APT sources, no build-time archive or keyring")


def check_identity(root):
    clean = True
    for path in ("etc/machine-id", "var/lib/dbus/machine-id", "var/lib/systemd/random-seed"):
        target = root.resolve(path)
        if os.path.isfile(target) and os.path.getsize(target) > 0:
            fail(f"the payload carries the machine identity /{path}")
            clean = False
    if clean:
        ok("no machine identity")


def check_dependencies(status):
    system = [p for p in status if p.get("Package") == "tilanux-system" and p.get("Status") == "install ok installed"]
    if len(system) != 1:
        fail("tilanux-system is not installed exactly once in the payload")
        return
    depends = relation_names(system[0].get("Pre-Depends", "")) | relation_names(system[0].get("Depends", ""))
    recommends = relation_names(system[0].get("Recommends", ""))
    problems = []
    if ESSENTIAL - depends:
        problems.append("does not depend on " + ", ".join(sorted(ESSENTIAL - depends)))
    if RECOMMENDED & depends:
        problems.append("depends on the optional " + ", ".join(sorted(RECOMMENDED & depends)))
    extra = {n for n in depends if n.startswith("tilanux-")} - ESSENTIAL
    if extra:
        problems.append("depends on the non-essential " + ", ".join(sorted(extra)))
    if RECOMMENDED - recommends:
        problems.append("does not recommend " + ", ".join(sorted(RECOMMENDED - recommends)))
    for problem in problems:
        fail(f"tilanux-system {problem}")
    if not problems:
        ok(f"tilanux-system depends on the {len(ESSENTIAL)} essential capabilities and recommends the {len(RECOMMENDED)} optional applications")


def owners(admindir, pattern):
    """{path: owners} that dpkg -S reports for a path or pattern."""
    query = run(["dpkg-query", f"--admindir={admindir}", "-S", pattern])
    found = {}
    # dpkg-query -S exits 1 when no package owns the path; anything else is
    # a failure of the query itself, never an answer.
    if query.returncode == 1 and not query.stdout.strip():
        return found
    if query.returncode != 0:
        fail(f"dpkg-query -S {pattern} failed (exit {query.returncode}): {query.stderr.strip()}")
        return found
    for line in query.stdout.splitlines():
        if line.startswith("diversion "):
            continue
        packages, sep, path = line.partition(": ")
        if sep:
            found.setdefault(path, set()).update(p.strip().split(":")[0] for p in packages.split(","))
    return found


def check_file_presentation(root, admindir):
    clean = True
    for path in FILE_PRESENTATION_PATHS:
        found = owners(admindir, path).get(path)
        if found != {FILE_PRESENTATION}:
            fail(f"{path} is owned by {sorted(found) if found else 'no package'}, not {FILE_PRESENTATION} alone")
            clean = False
    libraries = {
        path: found
        for path, found in owners(admindir, FILE_PRESENTATION_LIBRARY).items()
        if fnmatch.fnmatch(path, FILE_PRESENTATION_LIBRARY)
    }
    if not libraries:
        fail(f"no package owns {FILE_PRESENTATION_LIBRARY}")
        clean = False
    for path, found in sorted(libraries.items()):
        if found != {FILE_PRESENTATION}:
            fail(f"{path} is owned by {sorted(found)}, not {FILE_PRESENTATION} alone")
            clean = False
    for path in root.files("usr/share/dbus-1/services"):
        if "/" + path in FILE_PRESENTATION_PATHS:
            continue
        for line in root.text(path).splitlines():
            name = line.partition("=")[2].strip() if line.startswith("Name=") else ""
            if name in FILE_PRESENTATION_NAMES:
                fail(f"/{path} also activates {name}")
                clean = False
    if clean:
        ok(f"the file chooser, previews and desktop surface belong to {FILE_PRESENTATION} alone")


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("root")
    parser.add_argument("--build-archive", default="", help="the archive address the payload was built from")
    parser.add_argument("--verify-files", action="store_true", help="run dpkg --verify; needs the whole root")
    arguments = parser.parse_args()

    root = Root(arguments.root)
    admindir = os.path.join(root.path, "var/lib/dpkg")
    if not os.path.isfile(os.path.join(admindir, "status")) or not os.path.isdir(os.path.join(admindir, "info")):
        print(f"FAIL {arguments.root} has no dpkg database (var/lib/dpkg/status and info/)", file=sys.stderr)
        return 1
    status = stanzas(open(os.path.join(admindir, "status"), encoding="utf-8", errors="replace").read())
    print(f"Checking the system payload at {arguments.root}:")

    check_packages(status)
    check_database(root, status, admindir, arguments.verify_files)
    check_users(root)
    check_authorization(root)
    check_sessions(root)
    check_paths(root)
    check_apt(root, arguments.build_archive)
    check_identity(root)
    check_dependencies(status)
    check_file_presentation(root, admindir)

    if failures:
        for message in failures:
            print(f"FAIL {message}", file=sys.stderr)
        print(f"The system payload is not clean: {len(failures)} violation(s).", file=sys.stderr)
        return 1
    print("The system payload is clean.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
