# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from pathlib import Path
from PIL import Image
import pexpect
import socket
import shutil
import subprocess
import time
import json
import traceback

evidence = Path('/evidence')
ovmf = '/usr/share/OVMF/OVMF_'
cuts = {'deployment-cut': 'Deployment durable ', 'uki-cut': 'UKI durable tilanux-',
        'manager-cut': 'Manager durable manager-', 'registration-cut': 'Firmware registered manager-',
        'cut': 'Entry durable tilanux-'}


def capture(case):
    with socket.socket(socket.AF_UNIX) as monitor:
        monitor.settimeout(10)
        monitor.connect('monitor')
        with monitor.makefile('rb') as channel:
            def request(command, **arguments):
                body = json.dumps({'execute': command, 'arguments': arguments})
                monitor.sendall(body.encode() + b'\n')
                for _ in range(64):
                    reply = json.loads(channel.readline(65536))
                    if 'return' in reply:
                        return
                    if 'error' in reply:
                        raise RuntimeError(reply)
                raise RuntimeError('missing QMP response')
            request('qmp_capabilities')
            request('screendump', filename='/work/frame.ppm')
    with Image.open('frame.ppm') as image:
        image.save(evidence / (case + '.png'))


def guest(case, label='', action='', secure=True, disk='format=raw,file=target.raw', serial='G2Disposable'):
    args = ['-machine', 'q35,smm=on,accel=kvm:tcg', '-cpu', 'host' if Path('/dev/kvm').exists() else 'max',
            '-m', '5120', '-smp', '3', '-global', 'driver=cfi.pflash01,property=secure,value=on',
            '-device', 'i6300esb', '-action', 'watchdog=reset', '-display', 'none', '-vga', 'virtio',
            '-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait', '-no-reboot', '-nic', 'none',
            '-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}CODE_4M.secboot.fd',
            '-drive', 'if=pflash,format=raw,file=vars.fd',
            '-drive', f'if=none,id=target,{disk}',
            '-device', 'virtio-blk-pci,drive=target,serial=' + serial + (',bootindex=2' if not label else '')]
    if not label:
        args += ['-drive', 'if=virtio,format=raw,file=fixture.ext4',
                 '-drive', 'if=none,id=boot,format=raw,file=fixture.raw,readonly=on',
                 '-device', 'virtio-blk-pci,drive=boot,bootindex=1']
    elif action in ('stage', 'early', 'late', 'bad-signature', 'full-esp', *cuts):
        args += ['-drive', 'if=virtio,format=raw,file=update.ext4,readonly=on']
    start = time.monotonic()
    print('Booting', case, flush=True)
    with (evidence / (case + '.serial')).open('w') as log, pexpect.spawn(
            'qemu-system-x86_64', args, timeout=360, encoding='utf-8', codec_errors='replace', echo=False) as vm:
        vm.logfile_read = log
        try:
            if action == 'untrusted':
                vm.expect_exact(rf'Error loading \EFI\Tilanux\{rejected}: Access denied', timeout=30)
                assert 'G2 guest' not in vm.before
                vm.kill(9)
                vm.expect(pexpect.EOF)
                print('Untrusted UKI denied', flush=True)
                return
            if action == 'refuse':
                vm.expect_exact('Tilanux boot refused: ')
                vm.expect_exact('tilanux-')
            elif action == 'reject':
                vm.expect_exact('G2 guest 65 ' + Path(label + '.commit').read_text().strip())
                vm.expect(r' 1 ([0-9a-f-]{36})')
                rejected_boot = vm.match.group(1)
            elif not label:
                vm.expect_exact('G2 initialized')
            else:
                commit = Path(label + '.commit').read_text().strip()
                markers = [f'G2 guest 65 {commit} {int(secure)} ', 'No bootable option', 'Tilanux boot refused: ']
                if case == 'first':
                    for index in range(36):
                        failure = vm.expect_exact(markers + [pexpect.TIMEOUT], timeout=0.3)
                        if failure != 3:
                            break
                        capture(f'frame-{index:02}')
                    else:
                        failure = vm.expect_exact(markers, timeout=90)
                else:
                    failure = vm.expect_exact(markers, timeout=100)
                if failure:
                    vm.expect_exact('\n', timeout=5)
                    raise RuntimeError('firmware or root selection failed')
                if label.endswith('installed'):
                    vm.expect_exact('G2 waiting')
                    capture(case + '-startup')
                    sequence = json.loads((evidence / label[0] / 'release.json').read_text())['identity']['sequence']
                    for sample in range(4):
                        if vm.expect_exact([f'G2 ready {sequence}', 'Presentation sample ']) == 0:
                            break
                        capture(f'{case}-presentation-{sample}')
                    else:
                        raise RuntimeError('greeter did not become ready')
                    capture(case + '-login')
                    vm.sendline(action)
                    if action == 'locked':
                        vm.expect_exact('G2-locked-refused')
                    if action in cuts:
                        vm.expect_exact(cuts[action])
                        vm.kill(9)
                        vm.expect(pexpect.EOF)
                        return
                    if action == 'bad-signature':
                        vm.expect_exact('release signature rejected')
                    if action == 'full-esp':
                        vm.expect_exact('insufficient capacity on /run/tilanux/esp')
                elif serial == 'G3network':
                    vm.expect_exact('G3 network source required')
                    vm.expect_exact('G2 independent')
                else:
                    record = json.loads((evidence / label[0] / 'release.json').read_text())
                    verified = 'Offline release verified ' + record['identity']['id'] + ' ' + record['transport']['commit']
                    vm.expect_exact(verified)
                    for file in ('release.sig', 'recovery.runtime', 'system.full'):
                        vm.expect_exact('Rejected damaged ' + file)
                    vm.expect_exact(verified)
                    vm.expect_exact('G2 independent')
                vm.expect_exact('G2 complete')
            vm.expect(pexpect.EOF, timeout=60)
            vm.close()
            assert vm.exitstatus == 0
            if action == 'reject':
                assert 'Marked boot as' not in Path(log.name).read_text()
                return rejected_boot
        except Exception:
            if vm.isalive():
                capture(case + '-error')
            log.flush()
            print(Path(log.name).read_text()[-4000:])
            raise
    print('Passed', case, time.monotonic() - start, flush=True)


for kind in ('network', 'offline'):
    medium = kind + '.raw'
    for step, label in [('compose-', ''), ('external-', 'A-recovery')]:
        shutil.copyfile('secure.fd', 'vars.fd')
        guest(step + kind, label, disk='format=raw,file=' + medium, serial='G3' + kind)
    subprocess.run(['sfdisk', '--verify', medium], check=True)
    medium_esp = medium + '@@1048576'
    assert subprocess.check_output(['mtype', '-i', medium_esp, '::EFI/BOOT/BOOTX64.EFI']) == Path('manager.efi').read_bytes()
    Path(medium).unlink()

shutil.copyfile('secure.fd', 'vars.fd')
guest('initialize')
subprocess.run(['sfdisk', '--verify', 'target.raw'], check=True)
esp = 'target.raw@@1048576'
subprocess.run(['mdir', '-i', esp, '-s', '::'], check=True)
for path in ('EFI/BOOT/BOOTX64.EFI', 'EFI/Tilanux/manager.efi'):
    assert subprocess.check_output(['mtype', '-i', esp, '::' + path]) == Path('manager.efi').read_bytes()
guest('first', 'A-installed', 'seed')
shutil.copyfile('vars.fd', 'accepted.fd')
failures = []


def isolated(scenario):
    image = scenario + '.qcow2'
    subprocess.run(['qemu-img', 'create', '-f', 'qcow2', '-b', 'target.raw', '-F', 'raw', image], check=True)
    disk = 'format=qcow2,file=' + image
    shutil.copyfile('accepted.fd' if scenario != 'ordinary' else ovmf + 'VARS_4M.fd', 'vars.fd')
    if scenario == 'ordinary':
        guest(scenario, 'A-installed', 'check', False, disk)
    else:
        guest(scenario, 'A-installed', scenario, disk=disk)
    if scenario in ('early', 'late'):
        attempts = [guest(scenario + str(n), 'B-installed', 'refuse' if scenario == 'early' else 'reject',
                          disk=disk) for n in (1, 2)]
        guest(scenario + '-fallback', 'A-installed', 'fallback', disk=disk)
        if scenario == 'late':
            assert attempts[0] != attempts[1]
            records = (evidence / 'late-fallback.serial').read_text()
            for n, boot in enumerate(attempts, 1):
                assert f'Rejected {n} {boot} required unit accounts-daemon: /usr/bin/systemctl failed, wait status 768' in records
    if scenario in cuts and scenario != 'cut':
        guest('after-' + scenario, 'A-installed', 'check', disk=disk)
    if scenario == 'cut':
        guest('after-cut', 'B-installed', 'check', disk=disk)
    Path(image).unlink()

for scenario in ('ordinary', 'bad-signature', 'full-esp', *cuts, 'early', 'late'):
    try:
        isolated(scenario)
    except Exception:
        failures.append(scenario)
        traceback.print_exc()

shutil.copyfile('accepted.fd', 'vars.fd')
guest('stage', 'A-installed', 'stage')
guest('trial', 'B-installed', 'previous')
guest('previous', 'A-installed', 'check')
guest('set-default', 'B-installed', 'rollback')
guest('rollback', 'A-installed', 'default')
guest('locked', 'B-installed', 'locked')
try:
    guest('authorization', 'B-installed', 'deny')
except Exception:
    failures.append('authorization')
    traceback.print_exc()
guest('retention', 'B-installed', 'inspect')
guest('accepted', 'B-installed', 'recovery')
# Hide the main pool on this disposable image after requesting recovery.
# Restore its role for the subsequent independent UKI rejection check.
pool_type = json.loads((evidence / 'layout.json').read_text())['partitiontable']['partitions'][1]['type']
subprocess.run(['sfdisk', '--part-type', 'target.raw', '2', '0FC63DAF-8483-4772-8E79-3D69D8477DE4'], check=True)
try:
    guest('rescue', 'A-recovery')
finally:
    subprocess.run(['sfdisk', '--part-type', 'target.raw', '2', pool_type], check=True)
for path in ('EFI/BOOT/BOOTX64.EFI', 'EFI/Tilanux/manager.efi'):
    assert subprocess.check_output(['mtype', '-i', esp, '::' + path]) == Path('manager.efi').read_bytes()
assert subprocess.check_output(['mtype', '-i', esp, '::EFI/Foreign/boot.efi']) == b'preserve\n'

# After the successful sequence, replace only B on the disposable disk.
version = json.loads((evidence / 'B/release.json').read_bytes())['identity']['sequence']
rejected = f'tilanux-{version}.efi'
shutil.copyfile('B/installed.efi', 'unsigned.efi')
subprocess.run(['sbattach', '--remove', 'unsigned.efi'], check=True)
subprocess.run(['sbsign', '--key', 'keys/release', '--cert', 'trust/release.pem',
                '--output', 'untrusted.efi', 'unsigned.efi'], check=True)
subprocess.run(['sbverify', '--cert', 'trust/release.pem', 'untrusted.efi'], check=True)
assert subprocess.run(['sbverify', '--cert', 'trust/boot.pem', 'untrusted.efi']).returncode != 0
subprocess.run(['mcopy', '-o', '-i', esp, 'untrusted.efi', '::EFI/Tilanux/' + rejected], check=True)
guest('untrusted', 'B-installed', 'untrusted')
if failures:
    raise RuntimeError(f'failed scenarios {failures}')
for path in evidence.glob('*-login.png'):
    with Image.open(path) as frame:
        low, high = frame.convert('L').getextrema()
        if high - low < 32:
            raise RuntimeError(f'missing graphical handoff in {path.name}')
