# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

"""Exercise the installation ISO in disposable QEMU guests, without a guest agent.

    boot.py {uefi|bios} {automatic|manual}

One run installs the ISO on a new disk image, with automatic Btrfs
partitioning or with a manual layout that keeps a protected ext4 partition,
boots the installed disk without the ISO into the Setup Assistant, creates
the first account, reaches the desktop, and boots again to the login screen,
where the system locale and keyboard setup chose are checked in the files
Debian reads. An automatic run first shuts the installation environment down
from its Tilanux menu; a manual run first restarts the Setup session from
its Tilanux menu. After an automatic installation it then demonstrates recovery: a deliberately
broken test package installed through APT, the snapshot menu reached by
holding Shift (or, where the firmware does not report Shift, by F4), the
pre-transaction snapshot booted, `tilanux-recovery restore`, and a normal
boot with the personal file written after the snapshot still there.

The guest is driven through its emulated keyboard, tablet and screen; it is
read through OCR and, in the installed system, through guest.sh, which the
test account runs with sudo and which writes only to the guest's serial port.
Every disk is an image file made here: no host device is ever attached.
"""

import contextlib
import csv
import difflib
import hashlib
import io
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import socket
import string
import subprocess
import sys
import tempfile
import time

from PIL import Image, ImageOps

EVIDENCE = Path("evidence").resolve()
TESTS = Path(__file__).resolve().parent
ACCOUNT = "river"
FULL_NAME = "river test"
HOST_NAME = "teststation"
TIME_ZONE = "Asia/Singapore"
# The language step's first offer and the layout the region step chooses.
SYSTEM_LOCALE = "en_US.UTF-8"
KEYBOARD_LAYOUT, KEYBOARD_VARIANT = "us", "alt-intl"
KEYBOARD_ID = f"{KEYBOARD_LAYOUT}-{KEYBOARD_VARIANT}"
KEYBOARD_NAME = "alt. intl"
HARNESS_LABEL = "TLXHARNESS"
BROKEN_PACKAGE = "tilanux-recovery-test-broken"
BROKEN_FILE = f"{BROKEN_PACKAGE}_1_all.deb"
BROKEN_MARKER = f"{BROKEN_PACKAGE}: the display manager is blocked"
# Never part of an installed system (Requirement 6.1).
EXCLUDED_PACKAGES = ("tilanux-installer", "tilanux-installation-environment", "live-boot", "live-config",
                     "live-tools", "user-setup", "calamares")
MiB = 1024**2
MENU_BAR_HEIGHT = 26
DISK_BYTES = 24 * 1024**3
# The manual layouts: the protected ext4 partition, and on UEFI the existing
# EFI system partition before it, as (start, size) in bytes.
PROTECTED_BIOS = (1 * MiB, 32 * MiB)
ESP_UEFI = (1 * MiB, 64 * MiB)
PROTECTED_UEFI = (65 * MiB, 32 * MiB)

KEYS = {" ": "spc", "-": "minus", "_": "shift-minus", "/": "slash", ".": "dot", ",": "comma",
        "=": "equal", ">": "shift-dot", "<": "shift-comma", "'": "apostrophe", '"': "shift-apostrophe",
        "&": "shift-7", "$": "shift-4", "?": "shift-slash", ":": "shift-semicolon", ";": "semicolon",
        "|": "shift-backslash", "~": "shift-grave_accent", "(": "shift-9", ")": "shift-0"}


class Report:
    """The run's results: every check with its outcome, and what was observed."""

    def __init__(self, firmware, layout):
        self.summary = dict(firmware=firmware, layout=layout, harness_commit=os.environ.get("GITHUB_SHA", ""),
                            iso_commit="", checks=[], observations=[], failure="")

    def check(self, name, passed, detail="", *, deferred=False):
        """Record a check. A deferred failure lets the run go on, to gather the
        rest of the evidence, and fails it at its end."""
        self.summary["checks"].append(dict(name=name, result="passed" if passed else "failed", detail=detail,
                                           deferred=deferred))
        print(("PASS " if passed else "FAIL ") + name + (": " + detail if detail else ""), flush=True)
        return passed

    def require(self, stage, *, final=False):
        failed = [c["name"] for c in self.summary["checks"]
                  if c["result"] == "failed" and (final or not c["deferred"])]
        if failed:
            raise RuntimeError(f"{stage}: failed checks: {', '.join(failed)}")

    def observe(self, text):
        self.summary["observations"].append(text)
        print("OBSERVED", text, flush=True)

    def write(self):
        (EVIDENCE / "summary.json").write_text(json.dumps(self.summary, indent=2) + "\n")


def recognize(image, psm, tsv=False):
    image.save("ocr.png")
    command = ["tesseract", "ocr.png", "stdout", "--psm", psm] + (["tsv"] if tsv else [])
    return subprocess.check_output(command, stderr=subprocess.DEVNULL, text=True)


def reads(phrase, text):
    """Whether `text` holds `phrase`, allowing for OCR misreading a letter or
    two: some stretch of `text` as long as the phrase matches it at a ratio
    of at least 0.88."""
    if phrase in text:
        return True
    size = len(phrase)
    matcher = difflib.SequenceMatcher(b=phrase, autojunk=False)
    for start in range(max(1, len(text) - size + 1)):
        matcher.set_seq1(text[start:start + size])
        if matcher.ratio() >= 0.88:
            return True
    return False


def token(text):
    return text.strip(".,:;…'\"“”").lower()


class Seat:
    """The guest's keyboard, tablet and screen, through QMP."""

    def __init__(self, channel, report):
        self.channel = channel
        self.report = report
        self.stream = channel.makefile()
        self.stream.readline()
        self.command("qmp_capabilities")
        self.screen = None
        # Set once a graphical session showed what was waited for; from then
        # on an entirely black screen is the session's screen blanking.
        self.session = False

    def command(self, name, **args):
        self.channel.sendall((json.dumps(dict(execute=name, arguments=args)) + "\n").encode())
        while True:
            line = self.stream.readline()
            if not line:
                raise ConnectionError("QEMU closed the monitor")
            reply = json.loads(line)
            if "event" in reply:
                continue
            if "error" in reply:
                raise RuntimeError(reply["error"])
            return reply["return"]

    def press(self, code, down):
        self.command("input-send-event",
                     events=[dict(type="key", data=dict(down=down, key=dict(type="qcode", data=code)))])

    def key(self, chord):
        codes = chord.split("-")
        for down in (True, False):
            events = [dict(type="key", data=dict(down=down, key=dict(type="qcode", data=code)))
                      for code in (codes if down else reversed(codes))]
            self.command("input-send-event", events=events)
            time.sleep(0.065)

    def type_text(self, text):
        for char in text:
            if char.isascii() and char.isalpha():
                self.key("shift-" + char.lower() if char.isupper() else char)
            elif char.isdigit():
                self.key(char)
            elif char in KEYS:
                self.key(KEYS[char])
            else:
                raise ValueError(f"No key for {char!r}")

    def move(self, x, y):
        width, height = self.screen.size
        self.command("input-send-event", events=[
            dict(type="abs", data=dict(axis="x", value=int(x * 32767 / width))),
            dict(type="abs", data=dict(axis="y", value=int(y * 32767 / height)))])

    def click(self, x, y):
        self.move(x, y)
        time.sleep(0.2)
        for down in (True, False):
            self.command("input-send-event", events=[dict(type="btn", data=dict(button="left", down=down))])
            time.sleep(0.1)

    def capture(self):
        self.command("screendump", filename="screen.ppm")
        with Image.open("screen.ppm") as frame:
            self.screen = frame.copy()

    def text(self, *, both=False, region=None, scale=1, psm="11"):
        image = self.screen.crop(region) if region else self.screen
        image = image.convert("L")
        if scale != 1:
            image = image.resize((image.width * scale, image.height * scale), Image.LANCZOS)
        result = recognize(image, psm)
        if both:
            # Light text on a dark or coloured ground reads better inverted.
            result += "\n" + recognize(ImageOps.invert(image), psm)
        return result.lower()

    def locate(self, phrase, *, bar=False):
        """Centres of the places that read `phrase` on one line, top to bottom:
        in the shell's menu bar with `bar`, else below it."""
        words = [token(word) for word in phrase.split()]
        gray = self.screen.convert("L")
        scaled = gray.resize((gray.width * 2, gray.height * 2), Image.LANCZOS)
        found = []
        for variant in (scaled, ImageOps.invert(scaled)):
            lines = {}
            rows = csv.DictReader(io.StringIO(recognize(variant, "11", tsv=True)), delimiter="\t",
                                  quoting=csv.QUOTE_NONE)
            for row in rows:
                if row["level"] != "5" or not (row["text"] or "").strip():
                    continue
                key = (row["block_num"], row["par_num"], row["line_num"])
                lines.setdefault(key, []).append((token(row["text"]), int(row["left"]), int(row["top"]),
                                                  int(row["width"]), int(row["height"])))
            for line in lines.values():
                texts = [word[0] for word in line]
                for start in range(len(texts) - len(words) + 1):
                    # The shell's menu bar is not the application's content.
                    in_bar = line[start][2] < 2 * MENU_BAR_HEIGHT
                    if texts[start:start + len(words)] != words or in_bar != bar:
                        continue
                    part = line[start:start + len(words)]
                    left = min(word[1] for word in part)
                    top = min(word[2] for word in part)
                    right = max(word[1] + word[3] for word in part)
                    bottom = max(word[2] + word[4] for word in part)
                    centre = ((left + right) / 4, (top + bottom) / 4)
                    if all(abs(centre[0] - x) > 8 or abs(centre[1] - y) > 8 for x, y in found):
                        found.append(centre)
        return sorted(found, key=lambda point: (point[1], point[0]))

    def click_text(self, name, phrase, timeout=30, *, bar=False):
        """Click the topmost place where `phrase` reads, in the menu bar with `bar`."""
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.capture()
            found = self.locate(phrase, bar=bar)
            if found:
                x, y = found[0]
                self.screen.save(EVIDENCE / ("click-" + name + ".png"))
                self.click(x, y)
                return
            time.sleep(0.5)
        self.screen.save(EVIDENCE / ("timeout-click-" + name + ".png"))
        raise TimeoutError("click " + name)

    def blanked(self, name, since):
        """Record that the session blanked its screen, then wake it as a user would."""
        self.screen.save(EVIDENCE / ("blank-" + name + ".png"))
        self.report.observe(f"The screen went black while waiting for {name}, "
                            f"{since:.0f} s into the wait; a pointer motion woke it.")
        width, height = self.screen.size
        self.move(width / 2, height / 2)
        self.move(width / 2 + 1, height / 2 + 1)

    def wait(self, name, phrase, timeout=35, *, bar=False, login=False, both=False, exclude="",
             failure="installation failed", graphical=True):
        """Wait until `phrase` reads on two frames in a row. `graphical` is false
        for what shows before a graphical session, such as GRUB's menu."""
        print("Waiting for", name, flush=True)
        phrase, exclude = (" ".join(text.lower().split()) for text in (phrase, exclude))
        start = time.monotonic()
        deadline = start + timeout
        matched = False
        black = None
        text = ""
        shown = start + 60
        while time.monotonic() < deadline:
            self.capture()
            visible = False
            if not self.screen.getbbox():
                now = time.monotonic()
                black = black or now
                if self.session and now - black >= 3:
                    self.blanked(name, now - start)
                    black = None
            else:
                black = None
                if login:
                    # Isolate the white account name from the photographic wallpaper.
                    x, y = self.screen.width // 2, self.screen.height
                    label = self.screen.crop((x - 40, y - 150, x + 40, y - 123)).convert("L")
                    label = label.point(lambda value: 0 if value > 210 else 255).resize((320, 108))
                    text = recognize(label, "7").lower()
                elif bar:
                    text = self.text(region=(0, 0, 360, MENU_BAR_HEIGHT), scale=3, psm="7")
                else:
                    # Bold titles read poorly at the screen's own size.
                    text = self.text(both=both, scale=2)
                # Lines break where the layout wraps them.
                text = " ".join(text.split())
                if time.monotonic() >= shown:
                    # What a long wait sees, once a minute, for the record.
                    print(f"  {name} +{time.monotonic() - start:.0f}s: {text[:200]}", flush=True)
                    shown = time.monotonic() + 60
                visible = reads(phrase, text) and (not exclude or exclude not in text)
                if visible and matched:
                    self.screen.save(EVIDENCE / (name + ".png"))
                    self.session = self.session or graphical
                    return
                if failure and failure in text:
                    self.screen.save(EVIDENCE / ("failed-" + name + ".png"))
                    (EVIDENCE / ("failed-" + name + ".txt")).write_text(text + "\n")
                    raise RuntimeError(f"{name}: the screen reads {failure!r}: {text}")
            matched = visible
            time.sleep(0.4 if visible else 1)
        self.screen.save(EVIDENCE / ("timeout-" + name + ".png"))
        (EVIDENCE / ("timeout-" + name + ".txt")).write_text(text + "\n")
        raise TimeoutError(name)


class Machine:
    """One QEMU process: a boot of the guest, which ends when the guest restarts or powers off."""

    def __init__(self, harness, label, *, medium=None, helper=True, paused=False):
        harness.boots += 1
        self.label = label
        self.serial = EVIDENCE / f"serial-{harness.boots:02d}-{label}.log"
        args = ["qemu-system-x86_64", "-accel", "kvm", "-cpu", "host", "-m", "6144", "-smp", "3",
                "-display", "none", "-nic", "none", "-vga", "std", "-usb", "-device", "usb-tablet",
                # A restart ends the process, so every boot is a new one and
                # the medium is attached only to the installation boot.
                "-no-reboot", "-serial", "file:" + str(self.serial),
                "-drive", f"file={harness.disk},format=raw,if=virtio", "-qmp", "unix:seat,server=off"]
        if harness.firmware == "uefi":
            args.extend(["-drive", "if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
                         "-drive", "if=pflash,format=raw,file=vars.fd"])
        if helper:
            args.extend(["-drive", f"file={harness.helper},format=raw,if=virtio,readonly=on"])
        if medium:
            args.extend(["-drive", f"file={medium},media=cdrom,readonly=on,format=raw", "-boot", "once=d"])
        if paused:
            args.append("-S")
        print(f"==> Boot {harness.boots}: {label}", flush=True)
        self.process = subprocess.Popen(args)
        try:
            self.channel = harness.listener.accept()[0]
            self.channel.settimeout(60)
            self.seat = Seat(self.channel, harness.report)
        except BaseException:
            self.process.kill()
            self.process.wait()
            raise

    def __enter__(self):
        return self

    def __exit__(self, *details):
        self.channel.close()
        if self.process.poll() is None:
            self.process.kill()
        self.process.wait()

    def ended(self, timeout):
        """Wait for the guest to restart or power off, which ends QEMU."""
        try:
            code = self.process.wait(timeout=timeout)
        except subprocess.TimeoutExpired:
            with contextlib.suppress(Exception):
                self.seat.capture()
                self.seat.screen.save(EVIDENCE / ("timeout-end-" + self.label + ".png"))
            raise TimeoutError("end of boot " + self.label)
        if code != 0:
            raise RuntimeError(f"QEMU exited with {code} in boot {self.label}")

    def power_button(self, timeout=180):
        self.seat.command("system_powerdown")
        self.ended(timeout)

    def serial_text(self):
        return self.serial.read_bytes().decode(errors="replace").replace("\r", "")

    def wait_serial(self, pattern, timeout):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            found = re.search(pattern, self.serial_text(), re.MULTILINE)
            if found:
                return found
            if self.process.poll() is not None:
                break
            time.sleep(0.5)
        with contextlib.suppress(Exception):
            self.seat.capture()
            self.seat.screen.save(EVIDENCE / ("timeout-serial-" + self.label + ".png"))
        raise TimeoutError(f"serial {pattern!r} in boot {self.label}")

    def guest(self, arguments, label, timeout):
        """Run guest.sh as root from the desktop Terminal; its output by section."""
        self.seat.type_text("sudo sh /mnt/guest.sh " + arguments)
        self.seat.key("ret")
        self.wait_serial(rf"^TLX END {re.escape(label)}$", timeout)
        text = self.serial_text()
        block = text[text.rindex(f"TLX BEGIN {label}\n"):text.rindex(f"TLX END {label}\n")]
        sections = {}
        for part in block.split("\nTLX SECTION ")[1:]:
            lines = part.split("\n")
            name = lines[0]
            status = None
            body = []
            for line in lines[1:]:
                found = re.fullmatch(rf"TLX STATUS {re.escape(name)} (\d+)", line)
                if found:
                    status = int(found.group(1))
                else:
                    body.append(line)
            while body and body[-1] == "":
                body.pop()
            sections[name] = (status, body)
        return sections


class Harness:
    def __init__(self, firmware, layout, iso, payload, provenance):
        self.firmware = firmware
        self.layout = layout
        self.iso = iso
        self.report = Report(firmware, layout)
        self.boots = 0
        self.disk = Path("disk.raw").resolve()
        self.helper = Path("harness.img").resolve()
        self.password = "".join(secrets.choice(string.ascii_lowercase) for _ in range(14))
        self.marker = "after-snapshot-" + secrets.token_hex(8)
        self.manifest = payload_manifest(iso)
        self.payload = dict(line.split("\t") for line in payload.read_text().splitlines() if line)
        commits = re.findall(r"^ISO source commit:\s+([0-9a-f]{40})$", provenance.read_text(), re.MULTILINE)
        self.report.summary["iso_commit"] = commits[0] if commits else ""
        self.listener = socket.socket(socket.AF_UNIX)
        self.listener.bind("seat")
        self.listener.listen()
        self.listener.settimeout(30)

    # Disks -------------------------------------------------------------

    def prepare(self):
        with self.disk.open("xb") as image:
            image.truncate(DISK_BYTES)
        if self.firmware == "uefi":
            shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd", "vars.fd")
        if self.layout == "manual":
            Path("data").mkdir()
            Path("data/known").write_bytes(secrets.token_bytes(1024))
            start, size = self.protected()
            subprocess.run(["mkfs.ext4", "-q", "-F", "-L", "Protected", "-d", "data", "volume",
                            f"{size // MiB}M"], check=True)
            if self.firmware == "uefi":
                esp_start, esp_size = ESP_UEFI
                table = (f"label: gpt\nstart={esp_start // 512},size={esp_size // 512},"
                         "type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B\n"
                         f"start={start // 512},size={size // 512},type=0FC63DAF-8483-4772-8E79-3D69D8477DE4\n")
            else:
                table = f"label: dos\nstart={start // 512},size={size // 512},type=83\n"
            subprocess.run(["sfdisk", self.disk], input=table.encode(), check=True)
            if self.firmware == "uefi":
                subprocess.run(["mkfs.vfat", "-C", "esp", str(esp_size // 1024)], check=True)
                self.write_at(esp_start, "esp")
            self.write_at(start, "volume")
        self.build_helper()

    def protected(self):
        return PROTECTED_UEFI if self.firmware == "uefi" else PROTECTED_BIOS

    def write_at(self, offset, source):
        with self.disk.open("r+b") as image, open(source, "rb") as data:
            image.seek(offset)
            shutil.copyfileobj(data, image)

    def build_helper(self):
        """The read-only harness disk: guest.sh and the broken test package."""
        root = Path("broken")
        (root / "DEBIAN").mkdir(parents=True)
        (root / "DEBIAN/control").write_text(
            f"Package: {BROKEN_PACKAGE}\nVersion: 1\nArchitecture: all\n"
            "Maintainer: Tilanux VM harness <developer.asaad@gmail.com>\nSection: misc\nPriority: optional\n"
            "Description: deliberately broken package of the Tilanux VM harness\n"
            " Keeps the display manager from starting, so that the system needs recovery.\n")
        dropin = root / "etc/systemd/system/tilanux-dm.service.d/50-recovery-test-broken.conf"
        dropin.parent.mkdir(parents=True)
        dropin.write_text(f"[Service]\nExecStartPre=/bin/sh -c 'echo {BROKEN_MARKER} >/dev/ttyS0; exit 1'\n")
        files = Path("helper")
        files.mkdir()
        subprocess.run(["dpkg-deb", "--root-owner-group", "--build", str(root), str(files / BROKEN_FILE)],
                       check=True)
        shutil.copyfile(TESTS / "guest.sh", files / "guest.sh")
        subprocess.run(["mkfs.ext4", "-q", "-F", "-O", "^has_journal", "-L", HARNESS_LABEL, "-d", str(files),
                        str(self.helper), "16M"], check=True)

    def check_protected(self):
        start, size = self.protected()
        with self.disk.open("rb") as image:
            image.seek(start)
            protected = image.read(size)
        unchanged = protected == Path("volume").read_bytes()
        Path("after").write_bytes(protected)
        # debugfs reads the copy, an ordinary file.
        subprocess.run(["debugfs", "-R", "dump /known recovered", "after"], check=True)
        known = Path("recovered").read_bytes() == Path("data/known").read_bytes()
        self.report.check("manual: protected partition unchanged", unchanged, hashlib.sha256(protected).hexdigest())
        self.report.check("manual: protected file unchanged", known)
        self.report.require("protected partition")

    # Installation ------------------------------------------------------

    def power_from_menu(self, boot, stage, item, title):
        """Restart or shut down through the menu bar's Tilanux menu and its
        confirmation, as a user would (Requirements 4.3 and 16.3)."""
        seat = boot.seat
        seat.click_text(stage + "-menu", "Tilanux", bar=True)
        seat.click_text(stage + "-menu-" + token(item).replace(" ", "-"), item)
        seat.wait(stage + "-power-dialog", title)
        seat.key("ret")
        boot.ended(300)
        self.report.check(f"{stage}: {item} from the Tilanux menu ends the session and the machine", True)

    def install(self):
        if self.layout == "automatic":
            # Before anything is chosen, as a user who changed their mind.
            with Machine(self, "installation-shut-down", medium=self.iso, helper=False) as boot:
                boot.seat.wait("installer-language-first", "Choose Your Language", 300)
                self.power_from_menu(boot, "installation-environment", "Shut Down", "Shut down now")
        with Machine(self, "installation", medium=self.iso, helper=False) as boot:
            seat = boot.seat
            # Return continues unless the focused control takes it: the
            # language list, the utilities and the disk do not.
            seat.wait("installer-language", "Choose Your Language", 300)
            seat.key("ret")
            seat.wait("installer-utilities", "Install Tilanux on this computer")
            seat.key("ret")
            seat.wait("installer-disk", "Internal", 60)
            if self.layout == "manual":
                self.partition(seat)
            else:
                seat.key("ret")
            seat.wait("installer-review", "Ready to Install")
            if self.layout == "manual":
                # Requirement 11.8: an ext4 root rules out snapshots, and the
                # review says so.
                seat.wait("installer-review-recovery", "snapshots will not be available")
            # The review focuses Back; the install button follows it.
            seat.key("tab")
            seat.key("ret")
            seat.wait("installer-progress", "Installing Tilanux")
            seat.wait("installer-success", "Is Installed", 1500)
            # Restart Now is the last control: Shift+Tab reaches it from
            # outside the focus chain or from its start.
            seat.key("shift-tab")
            seat.key("ret")
            boot.ended(300)
        self.report.check(f"{self.layout} installation on {self.firmware}", True)

    def partition(self, seat):
        seat.click_text("installer-manual", "Partition Manually")
        seat.wait("partition", "Free space", 60)
        if self.firmware == "uefi":
            # Keep the existing EFI system partition, used as /boot/efi.
            seat.click_text("partition-esp", "vfat")
            seat.click_text("partition-edit", "Edit")
            # Only an existing partition's editor offers to format it.
            seat.wait("partition-esp-editor", "Format this partition")
            # The editor opens with nothing focused: Tab reaches "Use as",
            # and Space opens its menu.
            seat.key("tab")
            seat.key("spc")
            seat.wait("partition-esp-uses", "EFI system")
            seat.click_text("partition-esp-use", "EFI system")
            seat.wait("partition-esp-chosen", "EFI system")
            # From the first control, Shift+Tab wraps to Save.
            seat.key("shift-tab")
            seat.key("spc")
            seat.wait("partition-esp-planned", "EFI system", exclude="Format this partition")
        seat.click_text("partition-free", "Free space")
        seat.click_text("partition-add", "Add")
        seat.wait("partition-root-editor", "Add Partition")
        # A new partition starts as the system's: "/", ext4, all the space.
        # Nothing is focused, so Shift+Tab reaches Add.
        seat.key("shift-tab")
        seat.key("spc")
        seat.wait("partition-planned", "No existing partition is erased", exclude="Add Partition")
        # Focus is on the Add… button, now disabled, which leaves Return to
        # the assistant frame: Continue.
        seat.key("ret")
        try:
            seat.wait("installer-review", "Ready to Install", 20)
            self.report.check("partition page: Return continues once the editor closed", True)
        except TimeoutError:
            # Recorded as a failure; the run goes on to gather the rest.
            self.report.check("partition page: Return continues once the editor closed", False,
                              "timeout-installer-review.png", deferred=True)
            # Outside the focus chain, Shift+Tab reaches Continue.
            seat.key("shift-tab")
            seat.key("ret")

    # Installed system --------------------------------------------------

    def set_up(self, boot):
        """The first boot: the Setup Assistant, then the new account's desktop."""
        seat = boot.seat
        # The assistant's alert when a system service refused a setting.
        refused = "setting could not be applied"
        # Return continues unless the focused control takes it, as a text
        # field or a menu button does.
        seat.wait("setup-language", "Welcome to Tilanux", 300, failure=refused)
        seat.key("ret")
        seat.wait("setup-region", "Region and Keyboard", failure=refused)
        # A layout other than the system's default, so that the evidence
        # shows the Setup Assistant wrote it and that it survives a restart.
        # Its variant keeps the US keys the harness types and moves only the
        # dead keys to AltGr. The region's menu button is focused first; Tab
        # leads to the layout search and on to its list, where Home chooses
        # the first match.
        seat.key("tab")
        seat.type_text(KEYBOARD_ID)
        seat.wait("setup-region-search", KEYBOARD_NAME, failure=refused)
        seat.key("tab")
        seat.key("home")
        seat.key("ret")
        # No network device: the network step is left out (Requirement 13.2).
        seat.wait("setup-account", "Create Your Account", failure=refused)
        seat.type_text(FULL_NAME)
        for value in (ACCOUNT, self.password, self.password, HOST_NAME):
            seat.key("tab")
            seat.key("ctrl-a")
            seat.type_text(value)
        # After the computer name come Back and Continue.
        seat.key("tab")
        seat.key("tab")
        seat.key("ret")
        seat.wait("setup-time", "Date and Time", 60, failure=refused)
        seat.type_text("singapore")
        seat.wait("setup-time-search", "Singapore", failure=refused)
        # The search field leads to the list; Home chooses its first city.
        seat.key("tab")
        seat.key("home")
        seat.key("ret")
        seat.wait("setup-appearance", "Choose Your Look", failure=refused)
        seat.key("ret")
        seat.wait("setup-final", "Ready to Finish", failure=refused)
        # With the account's password still held, Start Using Tilanux is focused.
        seat.key("ret")
        seat.wait("setup-desktop", "Desktop", 240, bar=True, failure=refused)
        self.report.check("first boot without the medium: Setup Assistant, account, handoff to the desktop", True)

    def log_in(self, boot, stage):
        seat = boot.seat
        seat.wait(stage + "-login", FULL_NAME, 300, login=True)
        seat.type_text(self.password)
        seat.key("ret")
        seat.wait(stage + "-desktop", "Desktop", 120, bar=True)

    def terminal(self, boot, stage):
        """Open Terminal from Launchpad, authorize sudo and mount the harness disk."""
        seat = boot.seat
        seat.key("meta_l")
        # Launchpad's labels are light on the wallpaper.
        seat.wait(stage + "-launchpad", "Terminal", both=True)
        seat.type_text("terminal")
        seat.key("ret")
        seat.wait(stage + "-terminal", "Terminal", 60, bar=True)
        seat.type_text(f"sudo sh -c 'mount -o ro /dev/disk/by-label/{HARNESS_LABEL} /mnt; "
                       "echo TLX MOUNT $? >/dev/ttyS0'")
        seat.key("ret")
        seat.wait(stage + "-sudo", "password for", 30, both=True)
        seat.type_text(self.password)
        seat.key("ret")
        status = boot.wait_serial(r"^TLX MOUNT (\d+)$", 60).group(1)
        if status != "0":
            raise RuntimeError(f"{stage}: the harness disk did not mount ({status})")

    def restart(self, boot, command="reboot"):
        boot.seat.type_text("sudo systemctl " + command)
        boot.seat.key("ret")
        boot.ended(300)

    # Evidence ----------------------------------------------------------

    def check_state(self, stage, sections, *, root_subvolume):
        report = self.report
        for name, (status, body) in sections.items():
            (EVIDENCE / f"{stage}.{name}.txt").write_text("\n".join(body) + f"\n[exit status {status}]\n")
        mounts = {}
        for line in sections["mounts"][1]:
            fields = line.split(" ")
            if len(fields) >= 3:
                mounts[fields[0]] = fields[1:]
        root = mounts.get("/", ["", ""])
        if self.layout == "automatic":
            report.check(f"{stage}: / is Btrfs subvolume {root_subvolume}",
                         root[1] == "btrfs" and root[0].endswith(f"[{root_subvolume}]"), " ".join(root))
            home = mounts.get("/home", ["", ""])
            report.check(f"{stage}: /home is Btrfs subvolume /@home",
                         home[1] == "btrfs" and home[0].endswith("[/@home]"), " ".join(home))
            paths = [line.rsplit(" path ", 1)[-1].removeprefix("<FS_TREE>/")
                     for line in sections["subvolumes"][1] if " path " in line]
            report.check(f"{stage}: subvolumes @ and @home exist", "@" in paths and "@home" in paths,
                         ", ".join(paths))
        else:
            report.check(f"{stage}: / is the manually planned ext4 partition", root[1] == "ext4", " ".join(root))
        if self.firmware == "uefi":
            esp = mounts.get("/boot/efi", ["", ""])
            report.check(f"{stage}: /boot/efi is the vfat EFI system partition", esp[1] == "vfat", " ".join(esp))

        release = self.manifest["kernel_package"].removeprefix("linux-image-")
        kernel = sections["kernel"][1]
        report.check(f"{stage}: running kernel is the payload's {release}", kernel == [release], " ".join(kernel))

        installed = {}
        states = {}
        for line in sections["packages"][1]:
            fields = line.split("\t")
            if len(fields) == 3:
                states[fields[1]] = fields[0].strip()
                if fields[0].startswith("ii"):
                    installed[fields[1]] = fields[2]
        broken = [name for name, state in states.items() if state not in ("ii", "un", "rc")]
        report.check(f"{stage}: no package is half installed or unpacked", not broken, ", ".join(broken))
        kernel_package = self.manifest["kernel_package"]
        report.check(f"{stage}: kernel package {kernel_package} {self.manifest['kernel_version']} installed",
                     installed.get(kernel_package) == self.manifest["kernel_version"],
                     installed.get(kernel_package, "absent"))
        excluded = [name for name in EXCLUDED_PACKAGES if name in installed]
        report.check(f"{stage}: no installer or live package", not excluded, ", ".join(excluded))
        audit = sections["audit"]
        report.check(f"{stage}: dpkg --audit is clean", audit[0] == 0 and not audit[1], "\n".join(audit[1]))
        return installed

    def check_installed(self, stage, sections):
        """The freshly set up system: everything the Setup Assistant and the installer configured."""
        report = self.report
        installed = self.check_state(stage, sections, root_subvolume="/@")
        differing = sorted(name for name, version in self.payload.items() if installed.get(name) != version)
        report.check(f"{stage}: every system payload package is installed at its payload version", not differing,
                     ", ".join(differing[:20]))
        loader = "grub-efi-amd64" if self.firmware == "uefi" else "grub-pc"
        report.check(f"{stage}: boot loader package {loader} installed from the offline pool", loader in installed)
        extra = sorted(set(installed) - set(self.payload))
        report.observe(f"{stage}: packages beyond the system payload: {', '.join(extra) or 'none'}")
        report.check(f"{stage}: setup state removed after setup", sections["setup-state"][0] == 0,
                     " | ".join(sections["setup-state"][1]))
        account = " ".join(sections["account"][1])
        report.check(f"{stage}: {ACCOUNT} exists as an administrator", f"({ACCOUNT})" in account and "(sudo)" in account,
                     account)
        report.check(f"{stage}: host name {HOST_NAME}", sections["hostname"][1] == [HOST_NAME],
                     " ".join(sections["hostname"][1]))
        report.check(f"{stage}: time zone {TIME_ZONE}", sections["timezone"][1] == [TIME_ZONE],
                     " ".join(sections["timezone"][1]))
        self.check_configuration(stage, sections)
        recovery = sections["recovery"][1]
        if self.layout == "automatic":
            report.check(f"{stage}: recovery protection enabled", "Recovery protection: enabled" in recovery,
                         " | ".join(recovery))
        else:
            reason = [line for line in recovery if line.startswith("Reason: ")]
            report.check(f"{stage}: recovery protection unavailable, with its reason",
                         "Recovery protection: unavailable" in recovery and bool(reason), " | ".join(recovery))
        report.require(stage)

    def check_configuration(self, stage, sections):
        """The system locale and keyboard the Setup Assistant set, in the files
        Debian reads at every start and as locale1 reports them (Requirement 14.1)."""
        report = self.report
        locale = sections["locale-conf"][1]
        report.check(f"{stage}: /etc/locale.conf sets LANG={SYSTEM_LOCALE}",
                     sections["locale-conf"][0] == 0 and f"LANG={SYSTEM_LOCALE}" in locale, " | ".join(locale))
        keyboard = sections["keyboard-file"][1]
        report.check(f"{stage}: /etc/default/keyboard sets {KEYBOARD_ID}",
                     sections["keyboard-file"][0] == 0 and f'XKBLAYOUT="{KEYBOARD_LAYOUT}"' in keyboard
                     and f'XKBVARIANT="{KEYBOARD_VARIANT}"' in keyboard, " | ".join(keyboard))
        links = sections["locale-links"][1]
        report.check(f"{stage}: Debian's links to the locale and keyboard files are intact",
                     sections["locale-links"][0] == 0 and links == ["../locale.conf", "default/keyboard"],
                     " | ".join(links))
        reported = sections["locale1"][1]
        report.check(f"{stage}: locale1 reports the locale and keyboard set",
                     sections["locale1"][0] == 0 and len(reported) == 3 and f'"LANG={SYSTEM_LOCALE}"' in reported[0]
                     and reported[1] == f's "{KEYBOARD_LAYOUT}"' and reported[2] == f's "{KEYBOARD_VARIANT}"',
                     " | ".join(reported))

    # Recovery ----------------------------------------------------------

    def break_system(self, boot):
        """Install the broken package through APT; the hook snapshots first."""
        sections = self.guest_evidence(boot, "protected")
        recovery = sections["recovery"][1]
        self.report.check("before the transaction: protection enabled, no snapshot yet",
                          "Recovery protection: enabled" in recovery and "Retained snapshots: 0" in recovery,
                          " | ".join(recovery))
        sections = boot.guest(f"break /mnt/{BROKEN_FILE}", "break", 900)
        for name, (status, body) in sections.items():
            (EVIDENCE / f"break.{name}.txt").write_text("\n".join(body) + f"\n[exit status {status}]\n")
        self.report.check("the broken package installs through APT", sections["install"][0] == 0)
        snapshots = [match.group(1) for line in sections["recovery"][1]
                     if (match := re.match(r"^\s+(\S+)\s+automatic\s", line))]
        self.report.check("APT's hook took exactly one automatic snapshot before the transaction",
                          len(snapshots) == 1, ", ".join(snapshots))
        self.report.require("broken package")
        # Written by the account after the snapshot, into /home (@home).
        boot.seat.type_text(f"echo {self.marker} >~/after-snapshot.txt && sudo sh -c 'sync; echo TLX SAVED >/dev/ttyS0'")
        boot.seat.key("ret")
        boot.wait_serial(r"^TLX SAVED$", 60)
        return snapshots[0]

    def guest_evidence(self, boot, stage):
        return boot.guest("evidence " + stage, stage, 300)

    def grub_menu(self, boot, method, timeout=240):
        """Boot with Shift held (repeated make codes, as a keyboard does) or F4 pressed
        until the GRUB menu shows; False when the system started without it."""
        seat = boot.seat
        seat.command("cont")
        start = time.monotonic()
        look = start
        while time.monotonic() < start + timeout:
            if method == "shift":
                seat.press("shift", True)
            else:
                seat.key("f4")
            if BROKEN_MARKER in boot.serial_text():
                if method == "shift":
                    seat.press("shift", False)
                return False
            if time.monotonic() >= look:
                seat.capture()
                if seat.screen.getbbox() and "snapshots" in seat.text(both=True):
                    if method == "shift":
                        seat.press("shift", False)
                    seat.screen.save(EVIDENCE / f"grub-menu-{method}.png")
                    return True
                look = time.monotonic() + 1
            time.sleep(0.1)
        seat.screen.save(EVIDENCE / f"timeout-grub-{method}.png")
        raise TimeoutError("GRUB menu with " + method)

    def boot_snapshot(self, boot, name):
        """From the GRUB menu: the snapshot submenu, the snapshot, its kernel."""
        seat = boot.seat
        # The snapshot submenu is the menu's last entry.
        seat.key("end")
        seat.key("ret")
        # grub-btrfs names each entry after the snapshot's path.
        seat.wait("grub-snapshots", "timeshift", 30, both=True, failure="", graphical=False)
        # The only snapshot, after the column header.
        seat.key("end")
        seat.key("ret")
        seat.wait("grub-snapshot-kernels", "vmlinuz", 30, both=True, failure="", graphical=False)
        seat.key("end")
        seat.key("ret")
        self.log_in(boot, "snapshot")
        self.terminal(boot, "snapshot")
        sections = self.guest_evidence(boot, "snapshot")
        self.check_state("snapshot", sections, root_subvolume=f"/timeshift-btrfs/snapshots/{name}/@")
        self.report.check("snapshot: the broken package is absent from the snapshot",
                          BROKEN_PACKAGE not in self.package_names(sections))
        self.report.check("snapshot: the personal file written after the snapshot is in /home",
                          sections["personal-file"][1] == [self.marker], " ".join(sections["personal-file"][1]))
        recovery = sections["recovery"][1]
        self.report.check("snapshot: status says the system runs from the snapshot, not restored",
                          any(line.startswith(f"Running from the Timeshift snapshot {name}") for line in recovery),
                          " | ".join(recovery))
        self.report.require("snapshot boot")
        sections = boot.guest("restore " + name, "restore", 1500)
        (EVIDENCE / "restore.txt").write_text("\n".join(sections["restore"][1]) + "\n")
        self.report.check(f"tilanux-recovery restore {name} succeeded", sections["restore"][0] == 0,
                          " | ".join(sections["restore"][1]))
        for line in sections["restore"][1]:
            if "held before" in line:
                self.report.observe("restore: " + line)
        self.report.require("restore")
        self.restart(boot)

    @staticmethod
    def package_names(sections):
        return {line.split("\t")[1] for line in sections["packages"][1]
                if line.startswith("ii") and len(line.split("\t")) == 3}

    def recover(self, name):
        # A normal start of the broken system: the display manager is blocked.
        with Machine(self, "broken") as boot:
            boot.wait_serial(re.escape(BROKEN_MARKER), 300)
            self.report.check("the broken package keeps the display manager from starting", True)
            boot.power_button()
        with Machine(self, "shift", paused=True) as boot:
            shown = self.grub_menu(boot, "shift")
            self.report.observe(f"{self.firmware}: Shift held from power-on "
                                + ("showed the GRUB menu" if shown else
                                   "did not show the GRUB menu; the system started normally"))
            if self.firmware == "bios":
                # SeaBIOS reports Shift to GRUB (Requirement 19.3).
                self.report.check("bios: holding Shift shows the GRUB menu", shown)
                self.report.require("Shift")
            if shown:
                self.boot_snapshot(boot, name)
            else:
                boot.power_button()
        if not shown:
            # OVMF maps Escape to its own boot manager, so F4, GRUB's other
            # interrupt key, is the one pressed from power-on.
            with Machine(self, "f4", paused=True) as boot:
                shown = self.grub_menu(boot, "f4")
                self.report.observe(f"{self.firmware}: F4 pressed from power-on "
                                    + ("showed the GRUB menu" if shown else "did not show the GRUB menu"))
                self.report.check(f"{self.firmware}: the GRUB menu is reachable", shown)
                self.report.require("GRUB menu")
                self.boot_snapshot(boot, name)
        with Machine(self, "restored") as boot:
            # The login screen shows again: the broken package went with @.
            self.log_in(boot, "restored")
            self.terminal(boot, "restored")
            sections = self.guest_evidence(boot, "restored")
            self.check_state("restored", sections, root_subvolume="/@")
            self.report.check("restored: the broken package is gone", BROKEN_PACKAGE not in self.package_names(sections))
            self.report.check("restored: the personal file written after the snapshot is preserved",
                              sections["personal-file"][1] == [self.marker], " ".join(sections["personal-file"][1]))
            recovery = sections["recovery"][1]
            self.report.check("restored: protection enabled, running from @",
                              "Recovery protection: enabled" in recovery
                              and not any(line.startswith("Running from") for line in recovery), " | ".join(recovery))
            self.report.observe("restored: snapshots retained: " + " | ".join(
                line.strip() for line in recovery if re.match(r"^\s+\S+\s+(automatic|manual)\s", line)))
            self.report.observe("restored: snapshot menu entries: " + " | ".join(
                line.strip() for line in sections["snapshot-menu"][1]))
            self.report.require("restored system")
            self.restart(boot, "poweroff")

    # The run -----------------------------------------------------------

    def run(self):
        iso_commit = self.report.summary["iso_commit"]
        self.report.check("the payload manifest's revision is the ISO source commit",
                          bool(iso_commit) and self.manifest["revision"] == iso_commit,
                          f"{self.manifest['revision']} / {iso_commit}")
        self.report.require("provenance")
        self.prepare()
        self.install()
        if self.layout == "manual":
            self.check_protected()
            # Setup restarts at its first step, which is still pending
            # (Requirement 13.6).
            with Machine(self, "setup-restart") as boot:
                boot.seat.wait("setup-language-first", "Welcome to Tilanux", 300,
                               failure="setting could not be applied")
                self.power_from_menu(boot, "setup", "Restart", "Restart now")
        with Machine(self, "first-boot") as boot:
            self.set_up(boot)
            self.terminal(boot, "first-boot")
            self.check_installed("first-boot", self.guest_evidence(boot, "first-boot"))
            self.restart(boot)
        with Machine(self, "login") as boot:
            self.log_in(boot, "login")
            self.report.check("second boot: login screen, password, desktop", True)
            self.terminal(boot, "login")
            # What setup configured is still there after the restart.
            self.check_configuration("login", self.guest_evidence(boot, "login"))
            self.report.require("login")
            if self.layout == "automatic":
                snapshot = self.break_system(boot)
                self.restart(boot)
            else:
                self.restart(boot, "poweroff")
        if self.layout == "automatic":
            self.recover(snapshot)
        self.report.require("run", final=True)


def payload_manifest(iso):
    """The system payload manifest, read from the checksummed ISO itself."""
    subprocess.run(["xorriso", "-osirrox", "on", "-indev", str(iso), "-extract", "/system/payload.manifest",
                    "payload.manifest"], check=True, stderr=subprocess.DEVNULL)
    fields = dict(line.split("=", 1) for line in Path("payload.manifest").read_text().splitlines() if line)
    for key in ("kernel_package", "kernel_version", "revision"):
        if not fields.get(key):
            raise RuntimeError(f"payload manifest lacks {key}")
    return fields


def payload_bus_policy(iso):
    """The system payload's D-Bus system bus policy, copied into the evidence
    from the checksummed ISO: what decides which calls the installed system's
    clients may make."""
    subprocess.run(["xorriso", "-osirrox", "on", "-indev", str(iso), "-extract", "/system/filesystem.squashfs",
                    "payload.squashfs"], check=True, stderr=subprocess.DEVNULL)
    target = EVIDENCE / "payload-bus-policy"
    subprocess.run(["unsquashfs", "-no-progress", "-d", str(target), "payload.squashfs",
                    "usr/share/dbus-1/system.conf", "usr/share/dbus-1/system.d", "etc/dbus-1"], check=True)
    Path("payload.squashfs").unlink()


def main(firmware, layout):
    if firmware not in ("uefi", "bios") or layout not in ("automatic", "manual"):
        raise SystemExit("usage: boot.py {uefi|bios} {automatic|manual}")
    EVIDENCE.mkdir()
    iso = Path("live.iso").resolve(strict=True)
    payload = Path("system.packages").resolve(strict=True)
    provenance = Path("PROVENANCE.txt").resolve(strict=True)
    with tempfile.TemporaryDirectory(dir=".") as work, contextlib.chdir(work):
        harness = Harness(firmware, layout, iso, payload, provenance)
        payload_bus_policy(iso)
        try:
            harness.run()
        except BaseException as error:
            harness.report.summary["failure"] = f"{type(error).__name__}: {error}"
            raise
        finally:
            harness.report.write()
            harness.listener.close()


if __name__ == "__main__":
    main(*sys.argv[1:])
