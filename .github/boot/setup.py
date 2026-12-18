# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Drive installed setup and LoginWindow with real keyboard and pointer input."""
import io
import json
import os
from pathlib import Path
import secrets
import socket
import string
import sys

import pexpect
from desktop import capture, enter
from recovery import Screen, command, press, scanout, evidence

mode, sector = sys.argv[1:3]
secret = os.environ.pop('SETUP_CREDENTIAL')
if mode in ('clean', 'reconcile'):
    secret = ''.join(secrets.choice(string.ascii_lowercase) for _ in range(18))


def replace(channel, count, value):
    press(channel, 'end')
    for _ in range(count):
        press(channel, 'backspace')
    for letter in value:
        if letter.isupper():
            events = [dict(type='key', data=dict(down=down, key=dict(type='qcode', data=key)))
                      for down, key in [(True, 'shift'), (True, letter.lower()),
                                        (False, letter.lower()), (False, 'shift')]]
            command(channel, 'input-send-event', events=events)
        else:
            press(channel, 'slash' if letter == '/' else letter)


def configure(screen, test):
    channel = screen.channel
    screen.locate('Kingdom', 'region')
    screen.click('Kingdom')
    screen.click('Continue')
    screen.locate('keyboard', 'keyboard')
    replace(channel, 0, 'typing')
    screen.locate('typing', 'input')
    press(channel, 'ret')
    if mode == 'fresh' and sector == '4096':
        screen.locate('^Connected$', 'connected', timeout=45)
        screen.click('^Disconnect$')
        screen.locate('^Disconnected$', 'disconnected')
        screen.click('^Connect$')
        screen.locate('^Connected$', 'reconnected', timeout=45)
        screen.click('Continue')
    else:
        screen.locate('Skip', 'offline')
        screen.click('Skip')
    screen.locate('synchronize', 'clock')
    replace(channel, 11, 'workstation')
    press(channel, 'ret')
    replace(channel, 13, 'Europe/London')
    screen.locate('workstation', 'machine')
    press(channel, 'ret')
    screen.locate('sudo', 'account')
    screen.click('Dark')
    screen.locate('Appearance')
    if test:
        replace(channel, 0, 'root' if mode == 'faults' else 'alba')
        press(channel, 'ret')
        screen.locate('already', 'conflict')
    replace(channel, 4, dict(clean='clara', reconcile='dara').get(mode, 'alba'))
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
        screen.click('Retry')
    resumed = mode == 'fresh' and sector == '512'
    screen.locate('Protect' if resumed else 'ownership' if mode == 'reconcile' else 'Welcome',
                  'startup', timeout=45)
    guest.sendline('seat')
    guest.expect_exact('Restricted seat verified')
    if not resumed:
        configure(screen, mode in ('faults', 'reconcile'))
    if mode == 'faults':
        screen.locate('protected', 'write-failed')
        guest.sendline('writable')
        guest.expect_exact('State writable')
        screen.click('Retry')
        configure(screen, False)
        screen.locate('Protect', 'locked-account', timeout=60)
        guest.sendline('interrupt')
        guest.expect_exact('Checked locked account')
        command(channel, 'quit')
        return
    screen.locate('Protect', 'password', timeout=60)
    if resumed:
        replace(channel, 0, 'short')
        press(channel, 'ret')
        replace(channel, 0, 'short')
        press(channel, 'ret')
        screen.locate('rejected', 'weak-password')
    for _ in range(2):
        replace(channel, 0, secret)
        press(channel, 'ret')
    screen.locate('complete', 'complete', timeout=60)
    guest.sendline('login')
    screen.click('login')


def run(guest, channel):
    if mode != 'preserve':
        setup(guest, Screen(channel))
    if mode == 'faults':
        return
    guest.expect_exact('LoginWindow presented')
    capture(channel, mode + '-login')
    enter(channel, secret)
    guest.expect_exact('Authenticated setup desktop')
    capture(channel, mode + '-desktop')
    guest.sendline('captured')
    guest.expect_exact('Installed ' + mode + ' verified', timeout=240)


serial = io.StringIO()
try:
    with pexpect.spawn(sys.argv[3], sys.argv[4:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=110) as guest:
        guest.logfile_read = serial
        if mode != 'preserve':
            guest.expect_exact('Data unmounted' if mode == 'faults' else 'Setup expected')
        else:
            guest.expect_exact('Volumes ')
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(15)
            sock.connect('monitor')
            with sock.makefile('rwb', buffering=0) as channel:
                assert 'QMP' in json.loads(channel.readline(65536))
                command(channel, 'qmp_capabilities')
                try:
                    run(guest, channel)
                except Exception:
                    if guest.isalive():
                        scanout(channel).save(evidence / f'{mode}-setup-error.png')
                        guest.sendline('inspect')
                        guest.expect_exact('Diagnostics complete', timeout=10)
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
