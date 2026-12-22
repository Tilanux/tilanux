# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Drive the actual supervised Recovery client, keeping credentials out of evidence."""
import os
from startup import monitor, startup, choose_recovery
import sys
import time

import pexpect
from recovery import Screen, command, press, scanout, evidence

mode = sys.argv[1]
standalone = os.environ.get('MEDIUM') == 'product.iso'


def perform(guest, screen):
    fresh = mode.startswith('fresh')
    erased = mode in ('clean-config-interrupt', 'clean-boot-interrupt', 'clean-retry')
    retry = erased or mode in ('fresh-retry', 'clean-online-interrupt')
    clean = 'clean' in mode
    action = '^Install$' if fresh and not retry else '^Reinstall$'
    try:
        screen.locate(action, 'offer', timeout=45)
    except RuntimeError:
        screen.click('options')
        screen.locate('Inspect', 'diagnostic')
        raise
    screen.click(action)
    screen.card = (screen.width // 2 - 250, max(38, screen.height // 2 - 262),
                   screen.width // 2 + 250, screen.height // 2 + 298)
    screen.locate('Inspect', 'targets')
    screen.click(action)
    screen.locate('Preserve' if clean and not erased else 'Review', 'default')
    if retry:
        screen.locate('Interrupted', 'interrupted')
    if erased:
        screen.locate('formatted', 'irreversible')
    elif not fresh:
        screen.locate('Preserve')
        if clean:
            screen.click('Preserve')
            screen.locate('removes', 'unchecked')
            screen.locate('Review')
    if mode == 'capacity':
        guest.sendline('occupy')
        guest.expect_exact('Staging capacity occupied')
    screen.click('Review')
    if mode in ('bad-signature', 'clock', 'capacity'):
        guest.expect_exact('Installation planning stopped:', timeout=120)
        expected = {'bad-signature': 'gpgv', 'clock': 'HTTPS', 'capacity': 'Insufficient'}
        guest.expect_exact(expected[mode])
        screen.locate('Inspect', 'refusal')
        if mode == 'capacity':
            guest.sendline('restore')
            guest.expect_exact('Staging capacity restored')
        return
    screen.locate('^format$', 'plan', timeout=300)
    # Cancel has initial keyboard focus in every approval view.
    press(screen.channel, 'tab')
    press(screen.channel, 'ret')
    if standalone:
        # Observe acquisition before accepting a second, distinct review.
        screen.locate('elapsed|Checking', 'acquiring', timeout=40)
    else:
        guest.expect_exact('Installation acquiring', timeout=30)
        if mode in ('truncated', 'hash'):
            guest.expect_exact('Installation acquiring stopped:', timeout=240)
            guest.expect_exact('HTTPS' if mode == 'truncated' else 'Invalid digest')
            screen.locate('Inspect', 'refusal')
            return
        step = guest.expect_exact(['Checking System archive', 'Installation acquiring stopped:'], timeout=600)
        if step:
            raise RuntimeError('Acquisition failed')
    screen.locate('^format$', 'verified', timeout=240)
    if mode == 'changed':
        command(screen.channel, 'device_add', driver='virtio-blk-pci', drive='late', bus='lateport',
                id='hotplug', serial='LateDisk')
        guest.sendline('changed')
        guest.expect_exact('Late disk detected')
    if mode == 'busy':
        guest.sendline('busy')
        guest.expect_exact('System mounted after plan')
    if mode == 'preserve' and os.environ['MODE'] == 'interruption':
        _, row = screen.locate('hello', 'packages')
        # Start on Cancel. Move to the first of the two choices and use
        # Space to select it. Check the actual painted indicator.
        for key in ('up', 'up', 'spc'):
            press(screen.channel, key)
        deadline = time.monotonic() + 15
        while True:
            frame = scanout(screen.channel)
            x = screen.card[0] + 36
            y = int(row)
            indicator = frame.crop((x - 6, y - 6, x + 6, y + 6))
            if sum(blue > red + 40 for red, _, blue in indicator.getdata()) > 35:
                frame.save(evidence / f'{mode}-selected.png')
                break
            if time.monotonic() >= deadline:
                raise RuntimeError('Package selection did not change')
            time.sleep(.15)
        # Move from the selected package to the next package, Cancel,
        # then the final Reinstall control.
        for _ in range(3):
            press(screen.channel, 'down')
        press(screen.channel, 'ret')
    else:
        press(screen.channel, 'tab')
        press(screen.channel, 'ret')
    if clean:
        screen.locate('backup|important', 'destruction')
        if mode == 'clean-cancel':
            press(screen.channel, 'ret')
            screen.locate('Inspect', 'cancelled', timeout=30)
            return
        press(screen.channel, 'tab')
        press(screen.channel, 'ret')
    if mode == 'changed':
        guest.expect_exact('Installation writing stopped:', timeout=30)
        guest.expect_exact('Storage topology or source changed')
        return
    if mode == 'busy':
        guest.expect_exact('Installation writing stopped:', timeout=30)
        guest.expect_exact('Device or resource busy')
        guest.sendline('release')
        guest.expect_exact('System released')
        return
    if standalone:
        screen.locate('connected|elapsed', 'writing', timeout=40)
        # "System verified" is an intermediate progress detail. The
        # removal instruction appears only after boot publication.
        screen.locate('^Remove$', 'finished', timeout=700)
        screen.locate('verified', 'complete')
        screen.finish(False, return_page='^Remove$')
        return
    guest.expect_exact('Installation writing', timeout=30)
    if mode == 'clean-transfer':
        guest.expect_exact('Extracting System', timeout=300)
        guest.sendline('obstruct')
        guest.expect_exact('Transfer destination obstructed')
        guest.expect_exact('Installation writing stopped:', timeout=360)
        guest.expect_exact('Unsafe maintenance directory')
        screen.locate('incomplete', 'transfer-failed')
        return
    if erased:
        guest.expect_exact('Reusing reformatted Data', timeout=360)
    if mode.endswith('interrupt'):
        boundary = {'fresh-interrupt': 'Extracting System', 'clean-interrupt': 'Data formatted',
                    'clean-online-interrupt': 'Data formatted', 'clean-config-interrupt': 'Configuring System',
                    'clean-boot-interrupt': 'Publishing boot files'}[mode]
        guest.expect_exact(boundary, timeout=450)
        command(screen.channel, 'stop')
        scanout(screen.channel).save(evidence / f'{mode}-interruption.png')
        command(screen.channel, 'quit')
        return
    if fresh:
        guest.expect_exact('Extracting System', timeout=360)
        guest.sendline('inhibitor')
        guest.expect_exact('Critical operation inhibited', timeout=15)
    if guest.expect([r'Installation writing [0-9]+s complete', 'Installation writing stopped:'], timeout=700):
        raise RuntimeError('Storage transaction failed')
    screen.locate('verified', 'complete', timeout=40)


def finish(guest):
    if standalone or mode.endswith('interrupt'):
        guest.expect(pexpect.EOF)
        return
    guest.sendline('inspect')
    guest.expect_exact('Inspected device roles')
    guest.sendline('finish')
    guest.expect_exact('Installation mounts released')
    guest.expect(pexpect.EOF)


with (evidence / f'{mode}.serial').open('w') as log:
    with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=150) as guest:
        guest.logfile_read = log
        with monitor() as channel:
            try:
                if os.environ.get('SELECT_RECOVERY'):
                    choose_recovery(guest, channel, mode)
                if standalone:
                    startup(guest, channel, mode, None, require_logo=True)
                elif mode in ('fresh', 'preserve'):
                    startup(guest, channel, mode, 'Installation observer ready', require_logo=True)
                else:
                    guest.expect_exact('Installation observer ready', timeout=90)
                if mode != 'audit':
                    perform(guest, Screen(channel))
                finish(guest)
            except Exception:
                if guest.isalive():
                    scanout(channel).save(evidence / f'{mode}-error.png')
                    if not standalone:
                        guest.sendline('inspect')
                        guest.expect_exact(['Inspected device roles', pexpect.TIMEOUT, pexpect.EOF], timeout=15)
                raise
        guest.close()
        assert guest.exitstatus == 0
