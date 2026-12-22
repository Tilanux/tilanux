# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Observe the physical scanout, then drive the real keyboard and tablet."""
import csv
import io
import json
import os
from pathlib import Path
import re
import secrets
import socket
import string
import subprocess
import sys
import time

from PIL import Image, ImageChops, ImageStat
import pexpect

from desktop import command, press

kind = sys.argv[1]
evidence = Path('/evidence/recovery')
refusals = {'damaged': 'image digest mismatch', 'duplicate': 'ambiguous source', 'absent': 'source unavailable'}
secret = ''.join(secrets.choice(string.ascii_lowercase) for _ in range(16))


def scanout(channel):
    command(channel, 'screendump', filename='/work/recovery.ppm')
    with Image.open('/work/recovery.ppm') as image:
        return image.convert('RGB')


def words(image, box):
    crop = image.crop(box).convert('L')
    if ImageStat.Stat(crop).mean[0] < 115:
        crop = crop.point(lambda value: 255 - value)
    data = io.BytesIO()
    crop.resize((3 * crop.width, 3 * crop.height)).save(data, 'PNG')
    result = subprocess.run(['tesseract', 'stdin', 'stdout', '--psm', '11', 'tsv'],
                            input=data.getvalue(), capture_output=True, check=True, timeout=30,
                            env={**os.environ, "OMP_THREAD_LIMIT":"1"})
    for word in csv.DictReader(io.StringIO(result.stdout.decode()), delimiter='\t', quoting=csv.QUOTE_NONE):
        if word.get('text'):
            yield (word['text'], box[0] + (int(word['left']) + int(word['width']) / 2) / 3,
                   box[1] + (int(word['top']) + int(word['height']) / 2) / 3)


class Screen:
    def __init__(self, channel):
        self.channel = channel
        self.width, self.height = scanout(channel).size
        self.top = (0, 0, self.width, 36)
        self.menu = (0, 36, 260, 192)
        self.card = (self.width // 2 - 250, max(38, self.height // 2 - 187),
                     self.width // 2 + 250, self.height // 2 + 223)

    def locate(self, pattern, stage=None, box=None, timeout=18):
        deadline = time.monotonic() + timeout
        last = None
        while True:
            image = scanout(self.channel)
            sample = image.crop(box or self.card)
            if last is None or ImageChops.difference(sample, last).getbbox():
                results = list(words(image, box or self.card))
                last = sample
            for word, x, y in results:
                if re.search(pattern, word, re.I):
                    if stage == 'home' and ImageStat.Stat(image.crop((0, 40, 110, image.height))).stddev[0] < 4:
                        break
                    if stage:
                        image.save(evidence / f'{kind}-{stage}.png')
                    return x, y
            if time.monotonic() > deadline:
                image.save(evidence / f'{kind}-missing.png')
                raise RuntimeError(f'Missing {pattern}: ' + ' '.join(w[0] for w in results))
            time.sleep(.2)

    def click(self, pattern, box=None):
        self.click_at(*self.locate(pattern, box=box))

    def click_at(self, x, y):
        def axis(name, position, length):
            return dict(type='abs', data=dict(axis=name, value=round(32767 * position / length)))
        command(self.channel, 'input-send-event', events=[axis('x', x, self.width), axis('y', y, self.height)])
        for down in (True, False):
            command(self.channel, 'input-send-event', events=[dict(type='btn', data=dict(button='left', down=down))])

    def type_password(self, text):
        box = (self.card[0] + 15, self.card[1] + 79, self.card[2] - 15, self.card[1] + 144)
        before = scanout(self.channel).crop(box).convert('L')
        for key in text:
            press(self.channel, key)
            deadline = time.monotonic() + 4
            while time.monotonic() < deadline:
                after = scanout(self.channel).crop(box).convert('L')
                if sum(ImageChops.difference(before, after).histogram()[40:]) > 10:
                    before = after
                    break
                time.sleep(.05)
            else:
                raise RuntimeError('No masked password feedback')
        press(self.channel, 'ret')

    def await_theme(self, dark):
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            image = scanout(self.channel)
            bar = image.crop((self.width // 2 - 30, 3, self.width // 2 + 30, 30)).convert('L')
            if (ImageStat.Stat(bar).mean[0] < 120) == dark:
                image.save(evidence / ('dark.png' if dark else 'light.png'))
                return
            time.sleep(.1)
        raise RuntimeError('No visible contrast change')

    def utilities(self, guest):
        self.click('Disk')
        self.locate('partition', 'volumes')
        self.click('dev')
        self.locate('bytes', 'inspection')
        press(self.channel, 'esc')
        self.locate('partition')
        press(self.channel, 'esc')
        self.click('Utilities', self.top)
        self.locate('Terminal', 'menu', self.menu)
        self.click('Terminal', self.menu)
        guest.sendline('terminal')
        guest.expect(r'Restricted shell verified UID ([1-9][0-9]{1,3})[\r\n]')
        uid = guest.match.group(1)
        left = max(12, self.width // 2 - 400)
        top = self.height // 2 - 247
        self.locate('Restricted', 'terminal', (left, top, left + 350, top + 52))
        for key in 'id -u':
            press(self.channel, {' ': 'spc', '-': 'minus'}.get(key, key))
        press(self.channel, 'ret')
        terminal = (left + 16, top + 56, left + 232, top + 154)
        self.locate(uid, 'terminal-uid', terminal)
        self.click('Done', (self.width // 2 + 210, self.height // 2 - 245, self.width - 8, self.height // 2 - 175))
        self.locate('Disk')
        self.click('Information')
        self.locate('Linux', 'diagnostics')
        self.click('Input', self.top)
        self.locate('Keyboard', 'input')
        # Tab from Input through Done and the keyboard rows. The accessibility
        # controls must scroll into view even on the 800 x 600 output.
        for _ in range(11):
            press(self.channel, 'tab')
        self.locate('larger', 'scrolled')
        self.click('dark')
        self.await_theme(dark=True)
        self.click('dark')
        self.await_theme(dark=False)
        press(self.channel, 'esc')
        self.locate('Terminal')
        self.click('Input', self.top)
        self.click('^us$')
        self.locate('^us$', 'layout', self.top)
        self.locate('Terminal')

    def wifi(self, guest):
        guest.sendline('wireless')
        guest.expect_exact('Ready for radio setup')
        guest.sendline(secret)
        guest.expect_exact('WPA2 available')
        self.click('Network|Connected', self.top)
        self.locate('Fixture', 'scan')
        self.click('Fixture')
        self.locate('password', 'join')
        self.click('Cancel')
        self.locate('Scan', 'join-cancelled')
        self.click('Fixture')
        self.locate('password')
        self.type_password('invalidcredential')
        self.locate('Authentication', 'authentication-error', timeout=70)
        guest.sendline('rejected')
        guest.expect_exact('Rejection observed')
        self.locate('Scan')
        self.click('Fixture')
        self.locate('^Join$', 'retry')
        self.type_password(secret)
        guest.expect_exact('WPA2 DHCP first', timeout=185)
        self.locate('192[.]0[.]2', 'wifi-dhcp')
        self.click('^Disconnect$')
        guest.expect_exact('Wi-Fi disconnected')
        self.locate('^Disconnected$', 'disconnected')
        self.click('Fixture')
        guest.expect_exact('WPA2 DHCP reconnect')
        guest.expect_exact('Private volatile profile verified')
        self.locate('192[.]0[.]2', 'wifi-reconnected')
        # The isolated AP provides DHCP but no DNS service or outside route.
        # The status above the button also mentions Internet.
        left, top, right, bottom = self.card
        self.click('Internet', (left, top + 115, right, bottom))
        self.locate('Testing', 'active-test')
        self.click('Recovery', self.top)
        self.click('Shut', self.menu)
        self.locate('operation', 'active-warning')
        press(self.channel, 'ret')
        self.locate('failed', 'no-uplink', timeout=30)

    def finish(self, restart, return_page='Network'):
        self.click('Recovery', self.top)
        self.click('Restart' if restart else 'Shut', self.menu)
        self.locate('Cancel', 'confirm')
        # Cancel has initial focus. Return must leave Recovery running.
        press(self.channel, 'ret')
        self.locate(return_page, 'cancelled')
        self.click('Recovery', self.top)
        self.click('Restart' if restart else 'Shut', self.menu)
        _, y = self.locate('Cancel')
        self.click('Restart' if restart else 'Shut', (self.card[0], int(y + 16), self.card[2], int(y + 80)))


def verify(guest):
    if kind == 'standalone':
        from startup import monitor, startup
        with monitor() as channel:
            startup(guest, channel, kind, None, require_logo=True)
            ui = Screen(channel)
            ui.locate('Terminal', 'home', timeout=45)
            ui.finish(False, return_page='Terminal')
        guest.expect(pexpect.EOF)
        return
    if kind in refusals:
        guest.expect_exact('Recovery refused: ' + refusals[kind])
        return
    guest.expect_exact('Recovery verified ' + ('internal' if kind == 'internal' else 'external'))
    guest.expect_exact('Recovery observer ready')
    with socket.socket(socket.AF_UNIX) as sock:
        sock.settimeout(12)
        sock.connect('monitor')
        with sock.makefile('rwb', buffering=0) as channel:
            assert 'QMP' in json.loads(channel.readline(65536))
            command(channel, 'qmp_capabilities')
            ui = Screen(channel)
            print(kind, 'scanout', ui.width, ui.height, flush=True)
            assert ui.width >= 640 and ui.height >= 480
            if kind == 'optical':
                assert ui.width <= 800 and ui.height <= 600
            ui.locate('Terminal', 'home')
            if kind == 'optical':
                ui.utilities(guest)
                guest.sendline('offline')
                ui.click('Network|Connected', ui.top)
                ui.locate('Offline', 'offline')
            elif kind == 'usb':
                try:
                    ui.wifi(guest)
                except Exception:
                    scanout(channel).save(evidence / 'usb-failure.png')
                    raise
            else:
                guest.sendline('wired')
                guest.expect_exact('Ethernet route verified')
                ui.click('Connected', ui.top)
                ui.locate('Gateway', 'wired')
                ui.click('Internet')
                ui.locate('succeeded', 'download', timeout=30)
            guest.sendline('complete')
            guest.expect_exact('Independent session verified')
            guest.sendline('acknowledged')
            ui.finish(kind == 'internal')
    guest.expect_exact('reboot: Restarting system' if kind == 'internal' else 'reboot: Power down', timeout=90)
    guest.expect(pexpect.EOF, timeout=90)


if __name__ == '__main__':
    log = io.StringIO()
    try:
        with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                           encoding='utf-8', codec_errors='replace', echo=False, timeout=160) as vm:
            vm.logfile_read = log
            verify(vm)
            vm.close()
            if kind not in refusals:
                assert vm.exitstatus == 0
    finally:
        serial = log.getvalue()
        sanitized = serial.replace(secret, '[redacted]')
        print(sanitized[-2400:], flush=True)
        (evidence / f'{kind}.serial').write_text(sanitized)
        if any(message in serial for message in ('Failed unmounting', 'Failed to unmount', 'Unable to finalize remaining file systems')):
            raise RuntimeError('Shutdown could not release guest mounts cleanly')
        if serial != sanitized:
            raise RuntimeError('Guest exposed a network credential')
