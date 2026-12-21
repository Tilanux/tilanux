# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Require a verifier rejection, not just absence of startup."""
import sys
import pexpect
from recovery import evidence, command, scanout
from startup import monitor

case = sys.argv[1]
with (evidence / f'rejected-{case}.serial').open('w') as log:
    with pexpect.spawn(sys.argv[2], sys.argv[3:] + ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                       encoding='utf-8', codec_errors='replace', echo=False, timeout=45) as guest, monitor() as channel:
        guest.logfile_read = log
        if case == 'kernel':
            guest.expect(r'(?i)[/\\]linux')
        guest.expect(r'(?i)security violation|access denied')
        scanout(channel).save(evidence / f'rejected-{case}.png')
        command(channel, 'quit')
        guest.expect(pexpect.EOF)
