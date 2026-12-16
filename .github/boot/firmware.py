# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from pathlib import Path
from PIL import Image
import pexpect
import socket
import time
import json

evidence = Path('/evidence')
ovmf = '/usr/share/OVMF/OVMF_'


def capture(case):
    with socket.socket(socket.AF_UNIX) as monitor:
        monitor.settimeout(10)
        monitor.connect('monitor')
        with monitor.makefile('rb') as channel:
            monitor.sendall(b'screendump /work/frame.ppm\ninfo status\n')
            while b'VM status:' not in channel.readline():
                if not vm.isalive():
                    raise RuntimeError('monitor disconnected')
    with Image.open('frame.ppm') as image:
        image.save(evidence / (case + '.png'))


def guest(case, label='', action='', secure=True):
    args = ['-machine', 'q35,smm=on,accel=kvm:tcg', '-cpu', 'host' if Path('/dev/kvm').exists() else 'max',
            '-m', '5120', '-smp', '3', '-global', 'driver=cfi.pflash01,property=secure,value=on',
            '-device', 'i6300esb', '-action', 'watchdog=reset', '-display', 'none', '-vga', 'virtio',
            '-serial', 'stdio', '-monitor', 'unix:monitor,server,nowait', '-no-reboot', '-nic', 'none',
            '-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}CODE_4M.secboot.fd',
            '-drive', 'if=pflash,format=raw,file=vars.fd',
            '-drive', 'if=none,id=target,format=raw,file=target.raw',
            '-device', 'virtio-blk-pci,drive=target,serial=G2Disposable,bootindex=2']
    if not label:
        args += ['-drive', 'if=virtio,format=raw,file=fixture.ext4',
                 '-drive', 'if=none,id=boot,format=raw,file=fixture.raw,readonly=on',
                 '-device', 'virtio-blk-pci,drive=boot,bootindex=1']
    elif action == 'stage':
        args += ['-drive', 'if=virtio,format=raw,file=update.ext4,readonly=on']
    start = time.monotonic()
    print('Booting', case, flush=True)
    with (evidence / (case + '.serial')).open('w') as log, pexpect.spawn(
            'qemu-system-x86_64', args, timeout=360, encoding='utf-8', codec_errors='replace', echo=False) as vm:
        vm.logfile_read = log
        try:
            if not label:
                vm.expect_exact('G2 initialized')
            else:
                commit = Path(label + '.commit').read_text().strip()
                vm.expect_exact(f'G2 guest 65 {commit} {int(secure)} ')
                if label.endswith('installed'):
                    vm.expect_exact('G2 waiting')
                    capture(case + '-startup')
                    sequence = json.loads((evidence / label[0] / 'release.json').read_text())['identity']['sequence']
                    vm.expect_exact(f'G2 ready {sequence}')
                    capture(case + '-login')
                    vm.sendline(action)
                else:
                    vm.expect_exact('G2 independent')
                vm.expect_exact('G2 complete')
            vm.expect(pexpect.EOF, timeout=60)
            vm.close()
            assert vm.exitstatus == 0
        except Exception:
            if vm.isalive():
                capture(case + '-error')
            log.flush()
            print(Path(log.name).read_text()[-4000:])
            raise
    print('Passed', case, time.monotonic() - start, flush=True)


guest('initialize')
guest('first', 'A-installed', 'seed')
guest('stage', 'A-installed', 'stage')
guest('trial', 'B-installed', 'previous')
guest('previous', 'A-installed', 'check')
guest('accepted', 'B-installed', 'recovery')
guest('rescue', 'A-recovery')
