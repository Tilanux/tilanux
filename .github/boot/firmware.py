# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from pathlib import Path
from PIL import Image
import pexpect
import secrets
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


def monitor_command(command, **parameters):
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
            request(command, **parameters)


def capture(case):
    monitor_command('screendump', filename='/work/frame.ppm')
    with Image.open('frame.ppm') as image:
        image.save(evidence / (case + '.png'))


def key(name):
    # Press and release are distinct events, including for repeated characters.
    monitor_command('input-send-event', events=[
        {'type': 'key', 'data': {'down': down, 'key': {'type': 'qcode', 'data': name}}}
        for down in (True, False)])


def visible(case):
    # Wait for the compositor to finish a page change before operating on it.
    until = time.monotonic() + 10
    previous = None
    while time.monotonic() < until:
        capture(case)
        with Image.open(evidence / (case + '.png')) as frame:
            pixels = frame.convert('L')
            # A stationary wallpaper and bar can precede the first client frame.
            # Require a fully opaque light recovery surface on the guest.
            bright = sum(pixels.histogram()[247:])
            if bright > 90000 and pixels.tobytes() == previous:
                return
            previous = pixels.tobytes()
        time.sleep(.2)
    raise RuntimeError(f'{case} failed to settle')


def click(x, y, width, height):
    monitor_command('input-send-event', events=[
        dict(type='abs', data=dict(axis='x', value=round(x * 32767 / (width - 1)))),
        dict(type='abs', data=dict(axis='y', value=round(y * 32767 / (height - 1)))),
        dict(type='btn', data=dict(button='left', down=True)),
        dict(type='btn', data=dict(button='left', down=False))])


def wireless(vm):
    vm.sendline('wireless')
    vm.expect_exact('G3 radio setup', timeout=45)
    password = secrets.token_hex(8)
    # A throwaway simulated AP, with terminal echo disabled in the guest.
    log_file = vm.logfile_read
    vm.logfile_read = None
    try:
        vm.sendline(password)
        vm.expect_exact('G3 radio configured', timeout=10)
    finally:
        vm.logfile_read = log_file
    vm.expect_exact('G3 WPA2 available', timeout=60)
    visible('wifi-bar')
    with Image.open(evidence / 'wifi-bar.png') as frame:
        width, height = frame.size
        # Wi-Fi is the leftmost indicator in the status area on a VM
        # without a battery. Detect the glyph independently of clock width.
        row = frame.convert('L').crop((0, 3, width, 21))
        ink = [x for x in range(width * 2 // 3, width)
               if max(row.getpixel((x, y)) for y in range(row.height))
               - min(row.getpixel((x, y)) for y in range(row.height)) > 65]
        assert ink
        click(ink[0] + 7, 12, width, height)
    visible('wifi-networks')
    click(width - 158, 122, width, height)
    visible('wifi-password')
    for char in password:
        key(char)
    key('ret')
    vm.expect_exact('G3 Wi-Fi DHCP', timeout=70)
    visible('wifi-connected')


def install(vm, case, network, local):
    def status(wanted):
        deadline = time.monotonic() + (540 if wanted in (3, 6, 8) else 30)
        while time.monotonic() < deadline:
            which = vm.expect([r'G3 status (\[[^\r\n]+\])\r*\n', 'G2-failed', 'Recovery request Status refused'], timeout=deadline-time.monotonic())
            if which:
                raise RuntimeError('guest failure')
            result = json.loads(vm.match.group(1))
            if result[1] == wanted:
                return result
            if result[1] == 9:
                raise RuntimeError(result[3])
        raise RuntimeError('status deadline')

    visible(case + '-home')
    key('tab')
    if network:
        key('tab')
    key('spc')
    progress = status(1)
    visible(case + '-acquire')
    choices = status(3)
    assert choices[0] == progress[0]
    shared = case == 'shared-esp'
    assert len(choices[4]) == (2 if shared else 1), choices
    expected = 'Free space at ' if shared else 'Reinstall and keep data' if local else 'Erase entire disk'
    assert expected in choices[4][0], choices
    if not local and not shared:
        # The sparse file has no allocated blocks until the user confirms.
        assert not Path('blank.raw').stat().st_blocks
        assert 'G3Target' in choices[4][0]
    visible(case + '-choice')
    key('tab')
    key('spc')
    review = status(4)
    assert review[0] == progress[0] and len(review[-2]) == 8 and review[-1] == local
    visible(case + '-review')
    if shared:
        assert 'Preserve every listed partition' in review[3] and 'Reuse EFI without formatting' in review[3]
    if not local and not shared:
        assert not Path('blank.raw').stat().st_blocks
    key('tab')
    if local:
        for char in 'tester':
            key(char)
        key('tab')
        for char in admin_password:
            key(char)
        key('tab')
    for char in review[-2]:
        key(char)
    key('tab')
    key('spc')
    status(5)
    capture(case + '-prepare')
    status(6)
    visible(case + '-deploy')
    result = status(8)
    assert result[0] == review[0]
    visible(case + '-complete')
    vm.sendline('installed')
    vm.expect_exact('G3 installer verified')
    print('Verified through native installer', case, flush=True)


def guest(case, label='', action='', secure=True, disk='format=raw,file=target.raw', serial='G2Disposable'):
    args = ['-machine', 'q35,smm=on,accel=kvm:tcg', '-cpu', 'host' if Path('/dev/kvm').exists() else 'max',
            '-m', '5120', '-smp', '3', '-global', 'driver=cfi.pflash01,property=secure,value=on',
            '-device', 'i6300esb', '-action', 'watchdog=reset', '-display', 'none', '-vga', 'virtio',
            '-serial', 'stdio', '-qmp', 'unix:monitor,server,nowait', '-no-reboot', '-nic', 'none',
            '-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}CODE_4M.secboot.fd',
            '-drive', 'if=pflash,format=raw,file=vars.fd',
            '-drive', f'if=none,id=target,{disk}',
            '-device', 'virtio-blk-pci,drive=target,serial=' + serial + (',bootindex=2' if not label else '')]
    if case == 'wireless':
        args += ['-device', 'qemu-xhci', '-device', 'usb-tablet']
    if action == 'install':
        args += ['-drive', 'if=none,id=blank,format=raw,file=blank.raw',
                 '-device', 'virtio-blk-pci,drive=blank,serial=G3Target']
        if serial == 'G3network':
            args[args.index('5120')] = '9216'
            args[args.index('none', args.index('-nic'))] = 'user,model=virtio-net-pci'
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
            elif action in ('proof', 'preserved'):
                commit = Path('A-installed.commit').read_text().strip()
                vm.expect_exact('G3 installed ' + commit + ' 1 ')
                if action == 'proof':
                    vm.expect_exact('G3 seed administrator')
                    vm.sendline(admin_password)
                vm.expect_exact('G3 healthy' if action == 'proof' else 'G3 preserved ' + commit + '.1')
                capture(case + '-login')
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
                if label.endswith('recovery'):
                    if vm.expect_exact(['G3 controller ready', 'G2-failed'], timeout=130):
                        vm.expect([pexpect.EOF, pexpect.TIMEOUT], timeout=15)
                        raise RuntimeError('recovery controller failed')
                    if action in ('install', 'reinstall'):
                        install(vm, case, serial == 'G3network', action == 'reinstall')
                        vm.expect(pexpect.EOF, timeout=60)
                        vm.close()
                        assert vm.exitstatus == 0
                        return
                    visible(case + '-home')
                    key('f10')
                    visible(case + '-menu')
                    key('esc')
                    if case == 'wireless':
                        wireless(vm)
                    vm.sendline('inspect')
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


def shared_esp():
    import hashlib
    # One Windows-style ESP, a sentinel partition and unallocated space.
    image = Path('blank.raw')
    with image.open('xb') as file:
        file.truncate(64 * 1024**3)
    subprocess.run(['sfdisk', image], check=True, text=True, input="""label: gpt
start=1MiB, size=1536MiB, type=U
start=1537MiB, size=32MiB, type=EBD0A0A2-B9E5-4433-87C0-68B6B72699C7
""")
    def layout():
        return json.loads(subprocess.check_output(['sfdisk', '--json', image]))['partitiontable']

    before = layout()
    with image.open('r+b') as file:
        file.seek(1537 << 20)
        file.write(secrets.token_bytes(32 << 20))
    subprocess.run(['dd', 'if=esp.fat', 'of=blank.raw', 'bs=1M', 'seek=1', 'conv=sparse,notrunc', 'status=none'], check=True)
    fat = 'blank.raw@@1048576'
    subprocess.run(['mmd', '-i', fat, '::EFI', '::EFI/BOOT', '::EFI/Foreign'], check=True)
    foreign = ['::EFI/BOOT/BOOTX64.EFI', '::EFI/Foreign/boot.efi']
    for path in foreign:
        subprocess.run(['mcopy', '-i', fat, 'trust/boot.pem', path], check=True)

    def protect():
        with image.open('rb') as file:
            file.seek(1537 << 20)
            digest = hashlib.sha256(file.read(32 << 20)).hexdigest()
        for path in foreign:
            assert subprocess.check_output(['mtype', '-i', fat, path]) == Path('trust/boot.pem').read_bytes()
        return digest

    expected = protect()
    shutil.copyfile('secure.fd', 'vars.fd')
    guest('shared-esp', 'A-recovery', 'install', disk='format=raw,file=offline.raw', serial='G3offline')
    after = layout()
    assert before['id'] == after['id'] and before['partitions'] == after['partitions'][:2]
    assert len(after['partitions']) == 4 and expected == protect()
    (evidence / 'shared.json').write_text(json.dumps(dict(before=before, after=after, preserved=expected)))
    guest('shared-boot', 'A-installed', 'proof', disk='format=raw,file=blank.raw', serial='G3Target')
    image.unlink()


failures = []
for kind in ('network', 'offline'):
    medium = kind + '.raw'
    for step, label in [('compose-', ''), ('external-', 'A-recovery')]:
        shutil.copyfile('secure.fd', 'vars.fd')
        guest(step + kind, label, disk='format=raw,file=' + medium, serial='G3' + kind)
    subprocess.run(['sfdisk', '--verify', medium], check=True)
    medium_esp = medium + '@@1048576'
    assert subprocess.check_output(['mtype', '-i', medium_esp, '::EFI/BOOT/BOOTX64.EFI']) == Path('manager.efi').read_bytes()
    if kind == 'network':
        shutil.copyfile('secure.fd', 'vars.fd')
        try:
            guest('wireless', 'A-recovery', disk='format=raw,file=' + medium, serial='G3network')
        except Exception:
            failures.append('wireless')
            traceback.print_exc()
    with open('blank.raw', 'wb') as target:
        target.truncate(64 * 1024**3)
    shutil.copyfile('secure.fd', 'vars.fd')
    if kind == 'network':
        import channel
        import threading
        server = channel.serve()
        sender = threading.Thread(target=server.serve_forever)
        sender.start()
    try:
        guest('install-' + kind, 'A-recovery', 'install', disk='format=raw,file=' + medium, serial='G3' + kind)
    finally:
        if kind == 'network':
            server.shutdown()
            server.server_close()
            sender.join()
    subprocess.run(['sfdisk', '--verify', 'blank.raw'], check=True)
    machine = dict(disk='format=raw,file=blank.raw', serial='G3Target')
    admin_password = secrets.token_hex(12)
    guest('installed-' + kind, 'A-installed', 'proof', **machine)
    guest('reinstall-' + kind, 'A-recovery', 'reinstall', **machine)
    guest('preserved-' + kind, 'A-installed', 'preserved', **machine)
    Path('blank.raw').unlink()
    if kind == 'offline':
        shared_esp()
    Path(medium).unlink()

if failures:
    raise RuntimeError(f'failed recovery scenarios {failures}')
shutil.copyfile('secure.fd', 'vars.fd')
guest('initialize')
subprocess.run(['sfdisk', '--verify', 'target.raw'], check=True)
esp = 'target.raw@@1048576'
subprocess.run(['mdir', '-i', esp, '-s', '::'], check=True)
for path in ('EFI/BOOT/BOOTX64.EFI', 'EFI/Tilanux/manager.efi'):
    assert subprocess.check_output(['mtype', '-i', esp, '::' + path]) == Path('manager.efi').read_bytes()
guest('first', 'A-installed', 'seed')
shutil.copyfile('vars.fd', 'accepted.fd')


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
