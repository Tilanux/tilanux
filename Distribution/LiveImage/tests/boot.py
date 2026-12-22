# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

"""Exercise the candidate through the emulated seat, without a guest agent."""

import json
from pathlib import Path
import secrets
import shutil
import socket
import subprocess
import sys
import tempfile
import time

from PIL import Image

EVIDENCE = Path("evidence").resolve()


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
            self.key("spc" if char == " " else char)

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

    def wait(self, name, phrase, timeout=35):
        print("Waiting for", name, flush=True)
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.capture()
            if self.screen.getbbox():
                text = subprocess.check_output(["tesseract", "screen.ppm", "stdout", "--psm", "11"],
                                               stderr=subprocess.DEVNULL, text=True)
                if phrase.lower() in text.lower():
                    self.screen.save(EVIDENCE / (name + ".png"))
                    return
                if "installation failed" in text.lower():
                    break
            time.sleep(1)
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


def live(seat, manual):
    seat.wait("language", "Choose Your Language", 240)
    seat.key("ret")
    seat.wait("utilities", "Try Tilanux")
    seat.key("ret")
    seat.wait("destination", "Internal")
    if manual:
        w, h = seat.screen.size
        seat.click(w / 2 - 310, h / 2 + 250)
        seat.wait("partition", "Free space")
    else:
        seat.key("ret")
        seat.wait("account", "Full name")


def boot(firmware, iso):
    disk = Path("disk.raw")
    manual = firmware == "bios"
    prepare(disk, manual)
    args = ["qemu-system-x86_64", "-accel", "kvm", "-cpu", "host", "-m", "6144", "-smp", "3",
            "-display", "none", "-nic", "none", "-vga", "std", "-usb", "-device", "usb-tablet",
            "-drive", f"file={disk},format=raw,if=virtio", "-qmp", "unix:seat,server=off",
            "-drive", f"file={iso},media=cdrom,readonly=on,format=raw", "-boot", "once=d"]
    if not manual:
        shutil.copyfile("/usr/share/OVMF/OVMF_VARS_4M.fd", "vars.fd")
        args.extend(["-drive", "if=pflash,format=raw,readonly=on,file=/usr/share/OVMF/OVMF_CODE_4M.fd",
                     "-drive", "if=pflash,format=raw,file=vars.fd"])
    with socket.socket(socket.AF_UNIX) as listener:
        listener.bind("seat")
        listener.listen()
        listener.settimeout(15)
        with subprocess.Popen(args) as vm:
            try:
                with listener.accept()[0] as channel:
                    channel.settimeout(20)
                    live(Seat(channel), manual)
            finally:
                vm.terminate()
                vm.wait(timeout=20)


if __name__ == "__main__":
    import contextlib

    EVIDENCE.mkdir()
    medium = Path("live.iso").resolve(strict=True)
    with tempfile.TemporaryDirectory(dir=".") as work, contextlib.chdir(work):
        boot(sys.argv[1], medium)
