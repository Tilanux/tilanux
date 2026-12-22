# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Record firmware, Plymouth and VT handoff from the actual guest display."""
from contextlib import contextmanager
import json
from pathlib import Path
import socket
import time

from PIL import ImageStat
import pexpect
from recovery import command, evidence, press, scanout


@contextmanager
def monitor():
    deadline = time.monotonic() + 15
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(15)
        while True:
            try:
                sock.connect("monitor")
                break
            except (FileNotFoundError, ConnectionRefusedError):
                if time.monotonic() > deadline:
                    raise
                time.sleep(.05)
        with sock.makefile('rwb', buffering=0) as channel:
            assert 'QMP' in json.loads(channel.readline(65536))
            command(channel, 'qmp_capabilities')
            yield channel


def choose_recovery(guest, channel, mode):
    guest.expect_exact('starting Boot', timeout=45)
    deadline = time.monotonic() + 15
    while time.monotonic() < deadline:
        press(channel, 'spc')
        if guest.expect_exact(['Tilanux Recovery', pexpect.TIMEOUT], timeout=.035) == 0:
            break
    else:
        raise RuntimeError('Space did not reveal Recovery')
    guest.expect_exact('use the firmware boot menu.')
    scanout(channel).save(evidence / f'{mode}-menu.png')
    press(channel, 'down')
    guest.expect_exact('Tilanux Recovery')
    press(channel, 'ret')


def startup(guest, channel, mode, ready, *, require_logo=False):
    start = time.monotonic()
    frames = evidence / (mode + '-startup')
    frames.mkdir(exist_ok=True)
    found = False
    last = ''
    with (frames / 'timing.tsv').open('w') as trace:
        while time.monotonic() - start < 110:
            if ready is None:
                time.sleep(.16)
            elif guest.expect_exact([ready, pexpect.TIMEOUT], timeout=.16) == 0:
                break
            frame = scanout(channel)
            width, height = frame.size
            gray = frame.convert('L')
            center = gray.crop((width * .32, height * .43, width * .68, height * .57))
            extent = center.point(lambda x: 255 if x > 65 else 0).getbbox()
            light = ImageStat.Stat(gray).mean[0]
            phase = 'black' if gray.getextrema()[1] < 20 else 'display'
            if extent and light < 6 and width >= 800:
                x, y, right, bottom = extent
                scale = min(width / 1920, height / 1080)
                if (360 * scale < right - x < 450 * scale and 43 * scale < bottom - y < 80 * scale
                        and abs(x + right - center.width) < 12 and abs(y + bottom - center.height) < 12):
                    phase = 'plymouth'
                    found = True
            elapsed = time.monotonic() - start
            print(f'{elapsed:.3f}', width, height, phase, extent, file=trace, flush=True)
            if phase != last or (phase == 'display' and elapsed < 20):
                captured = frame if phase != last else frame.resize((width // 2, height // 2))
                captured.save(frames / f'{elapsed:07.3f}-{phase}.png')
            last = phase
            # An unmodified medium has no serial observer. Once the
            # desktop appears the caller verifies the actual native controls.
            if ready is None and found and light > 30:
                break
        else:
            raise RuntimeError('Startup did not reach ' + (ready or 'graphical handoff'))
    if require_logo and not found:
        raise RuntimeError('No correctly scaled, centered Plymouth logo on ' + mode)
