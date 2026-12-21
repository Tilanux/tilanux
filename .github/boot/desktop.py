# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Drive the disposable guest through normal keyboard input and inspect scanout."""
import json
import secrets
import socket
import string
import sys
import time

import pexpect
from PIL import Image, ImageChops, ImageStat


def command(channel, name, **args):
    channel.write(json.dumps(dict(execute=name, arguments=args)).encode() + b'\n')
    for _ in range(64):
        reply = json.loads(channel.readline(65536))
        if 'error' in reply:
            raise RuntimeError(reply['error']['class'])
        if 'return' in reply:
            return
    raise RuntimeError('No QMP reply')


def capture(channel, stage, previous=None, *, visible=None):
    deadline = time.monotonic() + 12
    last = None
    stable = 0
    while time.monotonic() < deadline:
        command(channel, 'screendump', filename='/work/frame.ppm')
        with Image.open('/work/frame.ppm') as image:
            small = image.convert('L').resize((160, 100))
            if ImageStat.Stat(small).stddev[0] > 5 and last is not None:
                motion = ImageStat.Stat(ImageChops.difference(small, last)).mean[0]
                # Login handoff can show wallpaper before the bar and Dock.
                # Launchpad must change the body, not just a status icon.
                if visible is not None and not visible(image):
                    changed = False
                elif previous is None:
                    changed = True
                else:
                    delta = ImageChops.difference(small, previous)
                    if stage == 'desktop' or stage.endswith('-desktop'):
                        bar = ImageStat.Stat(delta.crop((0, 0, 160, 3))).mean[0]
                        dock = ImageStat.Stat(delta.crop((56, 92, 104, 100))).mean[0]
                        changed = bar > 12 and dock > 12
                    else:
                        changed = ImageStat.Stat(delta.crop((20, 14, 140, 84))).mean[0] > 8
                stable = stable + 1 if changed and motion < .5 else 0
                if stable >= 3:
                    image.save('/evidence/' + stage + '.png')
                    return small
            last = small
        time.sleep(.2)
    raise RuntimeError('No stable changed frame for ' + stage)


def press(channel, key):
    command(channel, 'input-send-event', events=[
        dict(type='key', data=dict(down=down, key=dict(type='qcode', data=key)))
        for down in (True, False)])


def password_field(channel):
    # Observe masked glyphs in the lower, centred account panel. QMP accepting
    # the event does not mean the guest keyboard has drained its input queue.
    command(channel, 'screendump', filename='/work/frame.ppm')
    with Image.open('/work/frame.ppm') as image:
        w, h = image.size
        return image.crop((w // 2 - 116, int(h * .82), w // 2 + 116, int(h * .94))).convert('L')


def enter(channel, secret, field=password_field):
    before = field(channel)
    for key in secret:
        press(channel, key)
        deadline = time.monotonic() + 4
        while time.monotonic() < deadline:
            current = field(channel)
            if sum(ImageChops.difference(before, current).histogram()[35:]) > 8:
                before = current
                break
            time.sleep(.04)
        else:
            raise RuntimeError('No masked keyboard feedback from the native field')
    press(channel, 'ret')


def verify(vm):
    secret = ''.join(secrets.choice(string.ascii_lowercase) for _ in range(20))
    vm.expect_exact('Guest account ready')
    vm.sendline(secret)
    vm.expect_exact('LoginWindow presented')
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(10)
        sock.connect('monitor')
        with sock.makefile('rwb', buffering=0) as channel:
            assert 'QMP' in json.loads(channel.readline(65536))
            command(channel, 'qmp_capabilities')
            previous = capture(channel, 'login')
            enter(channel, secret)
            for stage in ('desktop', 'launcher', 'utility', 'locked', 'unlocked'):
                if stage == 'locked':
                    vm.expect_exact('Session securely locked')
                else:
                    vm.expect_exact('Display ' + stage)
                previous = capture(channel, stage, previous)
                if stage == 'locked':
                    enter(channel, secret)
                else:
                    vm.sendline('captured')
    vm.expect_exact('Authenticated desktop verified')
    vm.expect(pexpect.EOF)


if __name__ == "__main__":
    with open(sys.argv[1], 'w') as log, pexpect.spawn(
            sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
            encoding='utf-8', codec_errors='replace', echo=False, timeout=120) as vm:
        vm.logfile_read = log
        verify(vm)
        vm.close()
        if vm.exitstatus != 0:
            raise RuntimeError('Guest did not shut down cleanly')
