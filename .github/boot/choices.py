# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""BootNext, isolation, negative trust and independent firmware selection on closed VM disks."""
import copy
import json
from pathlib import Path
import subprocess
import sys
import time

import pexpect
from virt.firmware.efi import devpath
from virt.firmware.varstore import autodetect
from recovery import command, evidence, press, scanout
from startup import monitor

windows = r'\EFI\Microsoft\Boot\bootmgfw.efi'
store = autodetect.open_varstore('vars.fd')
original = store.get_varlist()


def option(variables, index, disk, number, path, *, active=True, stale=False):
    table = json.loads(subprocess.check_output(['sfdisk', '-J', disk]))['partitiontable']
    part = table['partitions'][number - 1]
    hd = devpath.DevicePathElem()
    hd.set_gpt(number, part['start'] + int(stale), part['size'], part['uuid'])
    loader = devpath.DevicePath.filepath(path)
    loader.insert(0, hd)
    name = f'Boot{index:04X}'
    assert name not in variables
    variables.set_boot_entry(index, 'Windows Boot Manager', loader)
    if not active:
        variables[name].data = bytes(4) + variables[name].data[4:]
    variables.append_boot_order(index)


def launch(extra=()):
    return pexpect.spawn(sys.argv[1], sys.argv[2:] + list(extra) +
                         ['-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait'],
                         encoding='utf-8', codec_errors='replace', echo=False, timeout=45)


for separate in (False, True):
    options = copy.deepcopy(original)
    disk = 'other.raw' if separate else 'target.raw'
    extra = ('-drive', 'file=other.raw,format=raw,if=virtio') if separate else ()
    stage = 'separate' if separate else 'same'
    option(options, 0xCA, disk, 1, windows)
    option(options, 0xCB, disk, 1, windows)
    option(options, 0xCC, disk, 1, windows, active=False)
    option(options, 0xCD, disk, 1, windows, stale=True)
    option(options, 0xCE, 'target.raw', 2, r'\EFI\Tilanux\shimx64.efi')
    option(options, 0xCF, disk, 1, windows)
    options['Boot00CF'].data = options['Boot00CF'].data[:-10]
    store.write_varstore('choice.fd', options)
    Path('choice.fd').replace('vars.fd')
    with launch(extra) as guest, monitor() as channel, (evidence / (stage + '.serial')).open('w') as log:
        guest.logfile_read = log
        guest.expect_exact('starting Boot')
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            press(channel, 'spc')
            if guest.expect_exact(['use the firmware boot menu.', pexpect.TIMEOUT], timeout=.04) == 0:
                break
        else:
            raise RuntimeError('No firmware menu')
        assert log.tell() > 0
        log.flush()
        menu = Path(log.name).read_text()
        assert 'Tilanux Recovery' in menu and menu.count('Windows Boot Manager (Boot') == 1, menu[-900:]
        assert 'Boot00CA)' in menu
        # OVMF adds devices and prunes malformed options before invoking shim.
        # Compare with the actual order at selection, after firmware discovery.
        command(channel, 'stop')
        at_menu = autodetect.open_varstore('vars.fd').get_varlist()
        for name in ('Boot00CA', 'Boot00CB', 'Boot00CC', 'Boot00CD', 'Boot00CE'):
            assert at_menu[name].data == options[name].data
        scanout(channel).save(evidence / (stage + '-menu.png'))
        command(channel, 'cont')
        press(channel, 'w')
        guest.expect_exact('Boot00CA)')
        press(channel, 'ret')
        guest.expect(pexpect.EOF)

    updated = autodetect.open_varstore('vars.fd').get_varlist()
    assert updated['BootNext'].data == bytes.fromhex('ca00')
    assert updated['BootOrder'].data == at_menu['BootOrder'].data
    for var in ('Boot00CA', 'Boot00CB', 'Boot00CC', 'Boot00CD', 'Boot00CE', 'Boot00CF'):
        if var in at_menu:
            assert at_menu[var].data == updated[var].data
    print(stage, 'verified registered entry, deduplication, BootNext and unchanged order', flush=True)
    with launch(extra) as guest, monitor() as channel, (evidence / (stage + '-next.serial')).open('w') as log:
        guest.logfile_read = log
        guest.expect_exact('starting Boot00CA')
        guest.expect_exact('bootmgfw.efi')
        command(channel, 'quit')
        guest.expect(pexpect.EOF)
    assert 'BootNext' not in autodetect.open_varstore('vars.fd').get_varlist()

store.write_varstore('restore.fd', original)
Path('restore.fd').replace('vars.fd')
