# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

"""Exercise the candidate through the emulated seat, without a guest agent."""

import contextlib
import hashlib
import json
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

from PIL import Image

EVIDENCE = Path("evidence").resolve()
PUNCTUATION = {" ": "spc", "-": "minus", "/": "slash", "|": "shift-backslash",
               "$": "shift-4", "(": "shift-9", ")": "shift-0"}


class Seat:
    def __init__(self, channel):
        self.channel = channel
        self.stream = channel.makefile()
        self.stream.readline()
        self.command("qmp_capabilities")

    def command(self, name, **args):
        self.channel.sendall((json.dumps(dict(execute=name, arguments=args)) + "\n").encode())
        while True:
            reply = json.loads(self.stream.readline())
            if "event" in reply:
                continue
            if "error" in reply:
                raise RuntimeError(reply["error"])
            return reply["return"]

    def key(self, chord):
        codes = chord.split("-")
        for down in (True, False):
            events = [dict(type="key", data=dict(down=down, key=dict(type="qcode", data=code)))
                      for code in (codes if down else reversed(codes))]
            self.command("input-send-event", events=events)
            time.sleep(0.065)

    def type_text(self, text):
        for char in text:
            if char.isupper():
                self.key("shift-" + char.lower())
                continue
            self.key(PUNCTUATION.get(char, char))

    def report_processes(self, stage):
        # Only process IDs cross the guest serial port. Do not rely on OCR
        # to distinguish an uninterrupted session from a new automatic login.
        names = ("tilanux-compositor", "tilanux-session", "tilanux-terminal")
        fields = " ".join(f"$(pidof {name})" for name in names)
        self.type_text(f"echo {stage} {fields} | sudo tee /dev/ttyS0")
        self.key("ret")
        serial = EVIDENCE / "processes.log"
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            for line in serial.read_bytes().decode(errors="replace").splitlines():
                if re.fullmatch(stage + r" [0-9]+ [0-9]+ [0-9]+", line):
                    print(line, flush=True)
                    return line.split()[1:]
            time.sleep(0.2)
        raise TimeoutError(stage)

    def click(self, x, y):
        width, height = self.screen.size
        self.command("input-send-event", events=[
            dict(type="abs", data=dict(axis="x", value=int(x * 32767 / width))),
            dict(type="abs", data=dict(axis="y", value=int(y * 32767 / height)))])
        time.sleep(0.2)
        for down in (True, False):
            self.command("input-send-event", events=[dict(type="btn", data=dict(button="left", down=down))])
            time.sleep(0.1)

    def capture(self):
        self.command("screendump", filename="screen.ppm")
        with Image.open("screen.ppm") as frame:
            self.screen = frame.copy()

    def center_click(self, x, y):
        width, height = self.screen.size
        self.click(width / 2 + x, height / 2 + y)

    def wait(self, name, phrase, timeout=35, *, bar=False, exclude=""):
        print("Waiting for", name, flush=True)
        deadline = time.monotonic() + timeout
        matched = False
        while time.monotonic() < deadline:
            self.capture()
            visible = False
            if self.screen.getbbox():
                if name == "login":
                    # Isolate the white account name from the photographic wallpaper.
                    x, y = self.screen.width // 2, self.screen.height
                    label = self.screen.crop((x - 40, y - 150, x + 40, y - 123)).convert("L")
                    label.point(lambda value: 0 if value > 210 else 255).resize((320, 108)).save("screen.ppm")
                elif bar:
                    self.screen.crop((0, 0, 360, 26)).resize((1080, 78)).save("screen.ppm")
                mode = "7" if bar or name == "login" else "11"
                text = subprocess.check_output(["tesseract", "screen.ppm", "stdout", "--psm", mode],
                                               stderr=subprocess.DEVNULL, text=True).lower()
                visible = phrase.lower() in text and (not exclude or exclude.lower() not in text)
                if visible and matched:
                    self.screen.save(EVIDENCE / (name + ".png"))
                    return
                if "installation failed" in text:
                    break
            matched = visible
            time.sleep(0.4 if visible else 1)
        self.screen.save(EVIDENCE / ("timeout-" + name + ".png"))
        raise TimeoutError(name)


def prepare(disk, manual):
    with disk.open("xb") as image:
        image.truncate(24 * 1024**3)
    if manual:
        subprocess.run(["sfdisk", disk], input=b"label: dos\nstart=2048,size=65536,type=83\n", check=True)
        Path("data").mkdir()
        Path("data/known").write_bytes(secrets.token_bytes(1024))
        subprocess.run(["mkfs.ext4", "-q", "-F", "-L", "Protected", "-d", "data", "volume", "32M"], check=True)
        with disk.open("r+b") as image, open("volume", "rb") as volume:
            image.seek(1024**2)
            shutil.copyfileobj(volume, image)


def handoff(seat):
    seat.wait("language", "Choose Your Language", 240)
    seat.key("ret")
    seat.wait("utilities", "Try Tilanux")
    seat.key("down")
    seat.key("down")
    seat.key("ret")
    seat.wait("disk-utility", "Capacity")
    seat.key("ctrl-q")
    seat.wait("return", "Try Tilanux")
    # The installation bar's Terminal heading opens Terminal without a menu.
    # The heading is always on the bar, so the active application decides.
    seat.click(250, 12)
    seat.wait("terminal", "Terminal", bar=True, exclude="Installer")
    original = seat.report_processes("before")
    # Simulate unexpected frontend loss before any disk operation.
    seat.type_text("killall tilanux-installer")
    seat.key("ret")
    seat.wait("recovery", "Installer is unavailable")
    # Native DialogButton activates on Space release.
    seat.key("spc")
    seat.wait("retry", "Choose Your Language")
    seat.key("ret")
    seat.wait("chooser", "Try Tilanux")
    seat.key("down")
    seat.key("ret")
    seat.wait("handoff", "tilanux-compositor", exclude="Try Tilanux")
    seat.center_click(0, 0)
    seat.wait("desktop-terminal", "Terminal", bar=True)
    if original != seat.report_processes("after"):
        raise RuntimeError("Compositor, session or Terminal restarted")
    seat.capture()
    seat.screen.save(EVIDENCE / "continuity.png")
    # Opened again from the desktop, the running installer restores the
    # installation presentation at its chooser; Try Tilanux returns to the
    # same desktop session.
    seat.type_text("tilanux-installer")
    seat.key("ret")
    seat.wait("restored", "Try Tilanux", exclude="Choose a Disk")
    seat.key("down")
    seat.key("ret")
    seat.wait("returned", "tilanux-compositor", exclude="Try Tilanux")
    seat.center_click(0, 0)
    seat.wait("returned-terminal", "Terminal", bar=True)
    if original != seat.report_processes("returned"):
        raise RuntimeError("Compositor, session or Terminal restarted")


def live(seat, manual, password):
    seat.wait("language", "Choose Your Language", 240)
    seat.key("ret")
    seat.wait("utilities", "Try Tilanux")
    seat.key("ret")
    seat.wait("destination", "Internal")
    if manual:
        seat.center_click(-310, 250)
        seat.wait("partition", "Free space")
        # Use only the large second, unallocated extent of the DOS disk.
        seat.center_click(-260, -10)
        seat.center_click(122, 162)
        seat.wait("editor", "Add Partition")
        seat.center_click(150, 95)
        seat.wait("planned", "Partition the Disk", exclude="Add Partition")
        seat.center_click(400, 290)
    else:
        seat.key("ret")
    seat.wait("account", "Full name")
    for value in ("river test", "river", "teststation", password, password):
        seat.key("ctrl-a")
        seat.type_text(value)
        seat.key("ret")
    seat.wait("timezone", "Time Zone")
    seat.type_text("singapore")
    seat.key("ret")
    seat.wait("region", "Singapore")
    seat.center_click(320, 250)
    seat.wait("review", "Ready to Install")
    seat.center_click(320, 250)
    seat.wait("progress", "Installing Tilanux")
    seat.wait("success", "Is Installed", 600)
    seat.center_click(-320, 250)
    seat.wait("desktop", "Desktop", 60, bar=True)


def check_disk(disk, manual):
    if manual:
        with disk.open("rb") as image:
            image.seek(1024**2)
            protected = image.read(32 * 1024**2)
        if protected != Path("volume").read_bytes():
            raise RuntimeError("Protected volume changed")
        Path("after").write_bytes(protected)
        subprocess.run(["debugfs", "-R", "dump /known recovered", "after"], check=True)
        if Path("recovered").read_bytes() != Path("data/known").read_bytes():
            raise RuntimeError("Protected file changed")
        print("Protected volume and file unchanged", hashlib.sha256(protected).hexdigest())
    table = json.loads(subprocess.check_output(["sfdisk", "-J", disk]))["partitiontable"]
    root = max(table["partitions"], key=lambda p: p["size"])
    # Work with an ordinary file. Never attach the guest disk to a host device.
    subprocess.run(["dd", "if=" + str(disk), "of=root.img", "bs=4M", "conv=sparse",
                    f"skip={root['start'] * table['sectorsize']}B",
                    f"count={root['size'] * table['sectorsize']}B"], check=True)

    def read(path, action="cat"):
        return subprocess.check_output(["debugfs", "-R", f"{action} {path}", "root.img"],
                                       stderr=subprocess.DEVNULL).decode(errors="replace")

    required = {"/etc/hostname": "teststation", "/etc/passwd": "river:x:",
                "/etc/locale.conf": "LANG=en_US.UTF-8",
                "/etc/locale.gen": "\nen_US.UTF-8 UTF-8",
                "/var/lib/AccountsService/users/river": "Icon=/var/lib/AccountsService/icons/river",
                "/boot/grub/grub.cfg": "linux"}
    for path, expected in required.items():
        if expected not in read(path):
            raise RuntimeError(path)
    # debugfs cat reads inodes directly, without following Debian's symlink.
    if "../locale.conf" not in read("/etc/default/locale", "stat"):
        raise RuntimeError("Default locale link")
    if "Asia/Singapore" not in read("/etc/localtime", "stat"):
        raise RuntimeError("Timezone")
    if "Inode:" not in read("/var/lib/AccountsService/icons/river", "stat"):
        raise RuntimeError("Account picture")
    for service in ("tilanux-auth", "tilanux-dm"):
        pam = read("/etc/pam.d/" + service)
        if not pam or "pam_succeed_if.so user = tilanux" in pam or "tilanux-live-session" in pam:
            raise RuntimeError(service)
    if "Autologin" in read("/etc/tilanux-dm.conf") or "ACScreenOff=-1" in read("/home/river/.config/tilanux/services.conf"):
        raise RuntimeError("Live configuration")
    for directory in ("/etc/xdg/autostart", "/home/river/Desktop", "/usr/share/applications", "/usr/bin"):
        if "tilanux-installer" in read(directory, "ls"):
            raise RuntimeError(directory)
    print("Checked installed identity, locale, zone, picture, GRUB and live isolation")


def boot(firmware, iso, scenario):
    disk = Path("disk.raw")
    manual = firmware == "bios"
    prepare(disk, manual)
    password = "".join(secrets.choice(string.ascii_lowercase) for _ in range(14))
    args = ["qemu-system-x86_64", "-accel", "kvm", "-cpu", "host", "-m", "6144", "-smp", "3",
            "-display", "none", "-nic", "none", "-vga", "std", "-usb", "-device", "usb-tablet",
            "-drive", f"file={disk},format=raw,if=virtio", "-qmp", "unix:seat,server=off"]
    if scenario == "handoff":
        args.extend(["-serial", "file:" + str(EVIDENCE / "processes.log")])
    if not manual:
        shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd", "vars.fd")
        args.extend(["-drive", "if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
                     "-drive", "if=pflash,format=raw,file=vars.fd"])
    with socket.socket(socket.AF_UNIX) as listener:
        listener.bind("seat")
        listener.listen()
        listener.settimeout(15)
        medium = ["-drive", f"file={iso},media=cdrom,readonly=on,format=raw", "-boot", "once=d"]
        for devices in (medium, []):
            with subprocess.Popen(args + devices) as vm:
                try:
                    with listener.accept()[0] as channel:
                        channel.settimeout(20)
                        seat = Seat(channel)
                        if scenario == "handoff":
                            handoff(seat)
                            return
                        if devices:
                            live(seat, manual, password)
                        else:
                            seat.wait("login", "river test", 180)
                            seat.type_text(password)
                            seat.key("ret")
                            seat.wait("installed", "Desktop", 90, bar=True)
                finally:
                    vm.terminate()
                    vm.wait(timeout=20)
            if devices:
                check_disk(disk, manual)


if __name__ == "__main__":
    EVIDENCE.mkdir()
    medium = Path("live.iso").resolve(strict=True)
    with tempfile.TemporaryDirectory(dir=".") as work, contextlib.chdir(work):
        boot(sys.argv[1], medium, sys.argv[2])
