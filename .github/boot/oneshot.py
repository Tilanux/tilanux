# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Check one-shot selection and boot the untouched internal Recovery entry."""
from pathlib import Path
import sys
import time

import pexpect
from virt.firmware.varstore import autodetect
from recovery import Screen, evidence, scanout
from startup import monitor

origin = sys.argv[1]
before = autodetect.open_varstore('vars.fd').get_varlist()
binding = evidence.parent / 'image-1.binding' if origin == 'replacement' else Path('/inputs/recovery.binding')
token = binding.read_text().split()[0]
entry = f'tilanux-recovery-{token}.conf'
assert before['LoaderEntryOneShot'].data.decode('utf-16-le').rstrip('\0') == entry
assert 'LoaderEntryDefault' not in before and 'BootNext' not in before
with (evidence / f'{origin}-oneshot.serial').open('w') as log:
    with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=90) as guest, monitor() as channel:
        guest.logfile_read = log
        guest.expect_exact('starting Boot')
        deadline = time.monotonic() + 85
        while time.monotonic() < deadline:
            frame = scanout(channel)
            if frame.size == (1280, 800) and frame.convert('L').resize((1, 1)).getpixel((0, 0)) > 30:
                break
            time.sleep(.25)
        screen = Screen(channel)
        screen.locate('^Reinstall$', 'home', timeout=45)
        scanout(channel).save(evidence / f'{origin}-oneshot.png')
        screen.finish(False, return_page='^Reinstall$')
        guest.expect(pexpect.EOF)
        guest.close()
        assert guest.exitstatus == 0
after = autodetect.open_varstore('vars.fd').get_varlist()
assert not {'LoaderEntryOneShot', 'LoaderEntryDefault', 'BootNext'}.intersection(after)
assert before['BootOrder'].data == after['BootOrder'].data
print(origin, entry, 'booted and consumed once')
