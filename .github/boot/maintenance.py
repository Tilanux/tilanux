# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
import sys
import pexpect
from recovery import command, evidence, scanout
from startup import monitor

phase = sys.argv[1]
with (evidence / (phase + '.serial')).open('w') as log:
    with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=500) as guest, monitor() as channel:
        guest.logfile_read = log
        marker = {'copying': 'Copying replacement initramfs', 'cut': 'Kernel pair staging started', 'update': 'Updated boot closure verified',
                  'unpack': 'Recovery unpack started', 'configure': 'Recovery configure started',
                  'efi': 'Recovery initramfs copy started', 'predecessor': 'Retained Recovery selected',
                  'activate': 'Replacement Recovery selected', 'retire': 'Previous package retired',
                  'residual': 'Residual Recovery retired', 'previous': 'Previous signed kernel booted', 'retry': 'One-shot Recovery selected'}[phase]
        if guest.expect_exact([marker, 'Maintenance failed at ', 'Unexpected uninterrupted update']):
            guest.expect([pexpect.EOF, pexpect.TIMEOUT], timeout=10)
            log.flush()
            print((evidence / (phase + '.serial')).read_text()[-2600:], flush=True)
            raise RuntimeError(f'{phase} failed during maintenance')
        if phase in ('cut', 'copying', 'unpack', 'configure', 'efi'):
            command(channel, 'stop')
            scanout(channel).save(evidence / f'{phase}-interrupted.png')
            command(channel, 'quit')
        else:
            guest.sendline('captured')
        guest.expect(pexpect.EOF)
        print(phase, marker)
