# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Drive installed setup and LoginWindow with real keyboard and pointer input."""
import io
import os
from pathlib import Path
import secrets
from startup import monitor, startup
import string
import sys
import time

from PIL import ImageChops, ImageStat

import pexpect
from desktop import capture, enter
from recovery import Screen, command, press, scanout, evidence

mode, sector = sys.argv[1:3]
secret = os.environ.pop('SETUP_CREDENTIAL')
if mode in ('clean', 'reconcile'):
    secret = ''.join(secrets.choice(string.ascii_lowercase) for _ in range(18))


def key(channel, letter):
    # The virtio input queue is bounded. Observe a rendered edit (or focus
    # change) before advancing. A blinking caret alone has width one.
    def panel():
        return scanout(channel).crop((395, 205, 885, 580)).convert('L')
    before = panel()
    if letter.isupper():
        events = [dict(type='key', data=dict(down=down, key=dict(type='qcode', data=code)))
                  for down, code in [(True, 'shift'), (True, letter.lower()),
                                     (False, letter.lower()), (False, 'shift')]]
        command(channel, 'input-send-event', events=events)
    else:
        press(channel, 'slash' if letter == '/' else letter)
    deadline = time.monotonic() + 6
    while time.monotonic() < deadline:
        delta = ImageChops.difference(panel(), before)
        bounds = delta.point(lambda n: 255 if n > 28 else 0).getbbox()
        if bounds and bounds[2] - bounds[0] > 2:
            return
        time.sleep(.04)
    raise RuntimeError('No response from the focused field')


def replace(channel, count, value):
    for _ in range(count):
        key(channel, 'backspace')
    for letter in value:
        key(channel, letter)


def keyboard_test(screen):
    # The control border confuses sparse text recognition. Require glyphs
    # to appear across the text field, excluding the blinking caret.
    x, y, _, _ = screen.card
    field = (x + 41, y + 101, x + 145, y + 127)
    before = scanout(screen.channel).crop(field).convert('L')
    replace(screen.channel, 0, 'typing')
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        image = scanout(screen.channel)
        delta = ImageChops.difference(image.crop(field).convert('L'), before)
        bounds = delta.point(lambda n: 255 if n > 50 else 0).getbbox()
        if bounds and bounds[2] - bounds[0] > 30:
            image.save(evidence / f'{mode}-input.png')
            return
        time.sleep(.1)
    raise RuntimeError('No input feedback')


def configure(screen, test, retry=False):
    channel = screen.channel
    _, row = screen.locate('Kingdom', 'region')
    if not retry:
        press(channel, 'down')
        press(channel, 'ret')
    # The check mark moves to the left of English (United Kingdom).
    # Wait for that edit before activating the newly rebuilt footer.
    deadline = time.monotonic() + 10
    while True:
        frame = scanout(channel)
        icon = frame.crop((550, round(row) - 9, 562, round(row) + 9)).convert('L')
        low, high = icon.getextrema()
        if high - low > 90:
            frame.save(evidence / f'{mode}-language.png')
            break
        if time.monotonic() > deadline:
            raise RuntimeError('Keyboard region selection was not applied')
        time.sleep(.08)
    screen.click_at(screen.card[2] - 123, screen.card[3] - 38)
    screen.locate('keyboard', 'keyboard')
    keyboard_test(screen)
    press(channel, 'ret')
    if mode == 'fresh' and sector == '4096':
        screen.locate('^Connected$', 'connected', timeout=45)
        screen.click('^Disconnect$')
        screen.locate('^Disconnected$', 'disconnected')
        # Confirm the observed control after device and profile changes.
        screen.locate('^Connect$', 'available')
        # Skip is focused. Tab wraps to the first action in the list.
        key(channel, 'tab')
        scanout(channel).save(evidence / 'ethernet-focus.png')
        press(channel, 'ret')
        screen.locate('^Connected$', 'reconnected', timeout=45)
        press(channel, 'ret')
    else:
        screen.locate('offline', 'offline')
        press(channel, 'ret')
    screen.locate('synchronize', 'clock')
    replace(channel, 11 if retry else 7, 'workstation')
    key(channel, 'ret')
    replace(channel, 13 if retry else 3, 'Europe/London')
    screen.locate('synchronize', 'machine')
    press(channel, 'ret')
    screen.locate('sudo', 'account')
    if not retry:
        screen.click('Dark')
    deadline = time.monotonic() + 10
    while ImageStat.Stat(scanout(channel).crop(screen.card).convert('L')).mean[0] > 135:
        if time.monotonic() > deadline:
            raise RuntimeError('Dark appearance did not apply')
        time.sleep(.1)
    screen.locate('Appearance', 'dark')
    if test:
        replace(channel, 0, 'root' if mode == 'faults' else 'alba')
        press(channel, 'ret')
        screen.locate('already', 'conflict')
    replace(channel, 4 if test or retry else 0, dict(clean='clara', reconcile='dara').get(mode, 'alba'))
    press(channel, 'ret')


def setup(guest, screen):
    channel = screen.channel
    screen.card = (screen.width // 2 - 265, screen.height // 2 - 255,
                   screen.width // 2 + 265, screen.height // 2 + 255)
    if mode == 'faults':
        screen.locate('mounted', 'missing-data', timeout=45)
        guest.sendline('restore')
        guest.expect_exact('State protected')
        guest.expect_exact('Setup expected')
        press(channel, 'ret')
    resumed = mode == 'fresh' and sector == '512' and os.environ['MODE'] != 'secure'
    screen.locate('^Protect$' if resumed else 'ownership' if mode == 'reconcile' else 'Welcome',
                  'startup', timeout=45)
    guest.sendline('seat')
    guest.expect_exact('Restricted seat verified')
    if not resumed:
        configure(screen, mode in ('faults', 'reconcile'))
    if mode == 'faults':
        screen.locate('protected', 'write-failed')
        guest.sendline('writable')
        guest.expect_exact('State writable')
        press(channel, 'ret')
        configure(screen, False, retry=True)
        screen.locate('^Protect$', 'locked-account', timeout=60)
        guest.sendline('interrupt')
        guest.expect_exact('Checked locked account')
        command(channel, 'quit')
        return
    screen.locate('^Protect$', 'password', timeout=60)
    if resumed:
        replace(channel, 0, 'short')
        key(channel, 'ret')
        replace(channel, 0, 'short')
        press(channel, 'ret')
        screen.locate('rejected', 'weak-password')
    replace(channel, 0, secret)
    key(channel, 'ret')
    replace(channel, 0, secret)
    press(channel, 'ret')
    screen.locate('complete', 'complete', timeout=60)
    guest.sendline('login')
    press(channel, 'ret')


def run(guest, channel):
    if mode != 'preserve':
        setup(guest, Screen(channel))
    if mode == 'faults':
        return
    guest.expect_exact('LoginWindow presented')
    # During VT handoff the previous framebuffer can remain stable even
    # after a new compositor reports readiness over the session bus.
    def wallpaper(image):
        area = ImageStat.Stat(image.crop((800, 70, 1240, 500)).convert('L'))
        return area.mean[0] > 40 and area.stddev[0] > 20

    def desktop(image):
        dock = ImageStat.Stat(image.crop((440, 736, 816, 790)).convert('L'))
        return wallpaper(image) and dock.stddev[0] > 55

    greeter = capture(channel, mode + '-login', visible=wallpaper)
    enter(channel, secret)
    guest.expect_exact('Authenticated setup desktop')
    capture(channel, mode + '-desktop', greeter, visible=desktop)
    guest.sendline('captured')
    guest.expect_exact('Installed ' + mode + ' verified', timeout=240)
    if os.environ['MODE'] == 'secure' and mode == 'preserve':
        screen = Screen(channel)
        screen.card = (335, 90, 1170, 695)
        x, y = screen.locate('^Restart$', 'startup-disk', timeout=45)
        screen.click_at(x, y)
        screen.locate('^Cancel$', 'restart-confirm')
        press(channel, 'ret')
        screen.card = (398, 190, 882, 610)
        screen.locate('^Authentication$', 'authorize', timeout=45)
        screen.locate('^Recovery$')
        _, user_y = screen.locate('^alba$')
        # The placeholder is low contrast and overlaps the blinking caret.
        # Check the actual focus ring and require masked feedback on each key.
        y = round(user_y) + 37
        cx = screen.width // 2
        ring = scanout(channel).crop((cx - 116, y - 16, cx + 116, y + 16))
        assert sum(b > r + 70 for r, _, b in ring.getdata()) > 350
        field = (cx - 107, y - 10, cx + 107, y + 10)
        enter(channel, secret, lambda ch: scanout(ch).crop(field).convert('L'))
    else:
        guest.sendline('verified')


serial = io.StringIO()
try:
    with pexpect.spawn(sys.argv[3], sys.argv[4:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=110) as guest:
        guest.logfile_read = serial
        with monitor() as channel:
            try:
                ready = 'Data unmounted' if mode == 'faults' else 'Volumes ' if mode == 'preserve' else 'Setup expected'
                startup(guest, channel, mode + '-installed', ready, require_logo=mode in ('fresh', 'preserve'))
                run(guest, channel)
            except Exception:
                if guest.isalive():
                    scanout(channel).save(evidence / f'{mode}-setup-error.png')
                    guest.sendline('inspect')
                    guest.expect_exact(['Diagnostics complete', pexpect.EOF, pexpect.TIMEOUT], timeout=10)
                raise
        guest.expect(pexpect.EOF)
        guest.close()
        assert guest.exitstatus == 0
finally:
    output = serial.getvalue()
    clean = output.replace(secret, '[redacted]')
    Path('/evidence/' + mode + '.boot').write_text(clean)
    print(clean[-2200:], flush=True)
    assert clean == output, 'Exposed account credential'
