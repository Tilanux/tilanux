# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Exercise physical confirmation through the virtual keyboard and Debian MokManager."""
import secrets
import sys
import time

import pexpect
from recovery import Screen, command, evidence, press, scanout
from startup import monitor, startup

code = ''.join(secrets.choice('123456789') for _ in range(10))


def launch():
    return pexpect.spawn(sys.argv[1], sys.argv[2:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                         encoding='utf-8', codec_errors='replace', echo=False, timeout=90)


with launch() as guest, monitor() as channel:
    with (evidence / 'request.serial').open('w') as log:
        guest.logfile_read = log
        startup(guest, channel, 'external', None, require_logo=True)
        screen = Screen(channel)
        screen.locate('options', 'enrollment-offer', timeout=45)
        screen.click('options')
        screen.card = (390, 138, 890, 698)
        screen.locate('MokManager', 'certificate')
        for digit in code:
            press(channel, digit)
            time.sleep(.12)
        screen.click('Request')
        screen.locate('^Restart$', 'pending')
        screen.finish(True, return_page='^Restart$')
        guest.expect(pexpect.EOF)

with launch() as guest, monitor() as channel:
    def confirm(text, stage, *keys):
        guest.expect_exact(text)
        scanout(channel).save(evidence / f'mok-{stage}.png')
        for key in keys:
            press(channel, key)
            time.sleep(.18)

    with (evidence / 'manager.serial').open('w') as log:
        guest.logfile_read = log
        confirm('perform MOK management', 'prompt', 'spc')
        confirm('Enroll MOK', 'select', 'down', 'ret')
        confirm('View key 0', 'key', 'down', 'ret')
        confirm('Enroll the key(s)?', 'confirm', 'down', 'ret')
        guest.expect_exact('Password:')
        guest.logfile_read = None
        for digit in code:
            press(channel, digit)
            time.sleep(.12)
        press(channel, 'ret')
        del code
        confirm('Reboot', 'enrolled', 'ret')
        guest.expect(pexpect.EOF)
        print('Debian MokManager completed the requested enrollment')
