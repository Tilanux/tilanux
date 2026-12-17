# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Drive the actual supervised Recovery client, keeping credentials out of evidence."""
import json
import socket
import sys

import pexpect
from recovery import Screen, command, press, scanout, evidence

mode = sys.argv[1]


def perform(guest, screen):
    fresh = mode.startswith('fresh')
    clean = 'clean' in mode
    action = '^Install$' if fresh else '^Reinstall$'
    screen.locate(action, 'offer', timeout=60)
    screen.click(action)
    screen.locate('Inspect', 'targets')
    screen.click(action)
    screen.locate('Review', 'default')
    if not fresh:
        screen.locate('Preserve')
        if clean:
            screen.click('Preserve')
            screen.locate('removes', 'unchecked')
    screen.click('Review')
    screen.locate('Cancel', 'plan', timeout=240)
    # Cancel has initial keyboard focus in every approval view.
    press(screen.channel, 'tab')
    press(screen.channel, 'ret')
    guest.expect_exact('Installation acquiring', timeout=30)
    guest.expect_exact('Checking System archive', timeout=600)
    screen.locate('Cancel', 'verified', timeout=240)
    press(screen.channel, 'tab')
    press(screen.channel, 'ret')
    if clean:
        screen.locate('backup|important', 'destruction')
        press(screen.channel, 'tab')
        press(screen.channel, 'ret')
    guest.expect_exact('Installation writing', timeout=30)
    guest.expect(r'Installation writing [0-9]+s complete', timeout=700)
    screen.locate('verified', 'complete', timeout=40)
    guest.sendline('inspect')
    guest.expect_exact('Inspected device roles')
    guest.sendline('finish')
    guest.expect_exact('Installation mounts released')
    guest.expect(pexpect.EOF)


with (evidence / f'{mode}.serial').open('w') as log:
    with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=150) as guest:
        guest.logfile_read = log
        guest.expect_exact('Installation observer ready')
        with socket.socket(socket.AF_UNIX) as sock:
            sock.settimeout(15)
            sock.connect('monitor')
            with sock.makefile('rwb', buffering=0) as channel:
                assert 'QMP' in json.loads(channel.readline(65536))
                command(channel, 'qmp_capabilities')
                try:
                    perform(guest, Screen(channel))
                except Exception:
                    if guest.isalive():
                        scanout(channel).save(evidence / f'{mode}-error.png')
                        guest.sendline('inspect')
                        guest.expect_exact('Inspected device roles', timeout=15)
                    raise
        guest.close()
        assert guest.exitstatus == 0
