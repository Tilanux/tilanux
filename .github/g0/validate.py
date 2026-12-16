# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from contextlib import contextmanager
from pathlib import Path
from shutil import copyfile
from subprocess import check_output, run
import os
import ssl
import signal
import time
import uuid
import threading
from functools import partial
from http.server import HTTPServer, SimpleHTTPRequestHandler
import pexpect

evidence = Path('/evidence')
a = Path('A.commit').read_text().strip()
b = Path('B.commit').read_text().strip()
mib = 1024 * 1024
ovmf = '/usr/share/OVMF/OVMF_'
media = Path('offline')
media.mkdir()
for item in ['A.full', 'A.release', 'A.sig', 'BOOTX64.EFI', 'A.efi', 'R.efi']:
    copyfile('transport/' + item, media / item)


def command(*args, **kwargs):
    run(args, check=True, **kwargs)


def disk(name, external=False):
    command('truncate', '-s', '3072M', name)
    layout = """label: gpt
start=1MiB, size=384MiB, type=U
start=385MiB, size=2048MiB, type=L, name=Tilanux
start=2433MiB, size=632MiB, type=L, name=Recovery
"""
    command('sfdisk', name, input=layout, text=True)
    (evidence / (name + '.json')).write_bytes(check_output(['sfdisk', '--json', name]))
    command('mkfs.fat', '-F32', '--offset=2048', name, str(384 * 1024))
    if external:
        esp = name + '@@1048576'
        command('mmd', '-i', esp, '::EFI', '::EFI/BOOT', '::EFI/Tilanux', '::loader', '::loader/entries')
        command('mcopy', '-i', esp, 'transport/BOOTX64.EFI', '::EFI/BOOT/')
        command('mcopy', '-i', esp, 'transport/R.efi', '::EFI/Tilanux/')
        Path('recovery.conf').write_text('title Offline recovery\nefi /EFI/Tilanux/R.efi\n')
        command('mcopy', '-i', esp, 'recovery.conf', '::loader/entries/')
    else:
        command('mkfs.ext4', '-qF', '-O', 'verity', '-E', f'offset={385*mib}', name, '2048M')
    command('mkfs.ext4', '-qF', '-E', f'offset={2433*mib}', *(['-d', media] if external else []), name, '632M')


@contextmanager
def guest(case, *, external=False, secure=True, network=False, kill=False, clone=False):
    # Same capable firmware for both profiles. The ordinary case has its
    # own never-enrolled variables and must explicitly report SecureBoot=0.
    args = ['-machine', 'q35,smm=on,accel=kvm:tcg', '-cpu', 'host' if Path('/dev/kvm').exists() else 'max', '-m', '3072', '-smp', '2',
            '-global', 'driver=cfi.pflash01,property=secure,value=on',
            '-device', 'i6300esb', '-action', 'watchdog=reset',
            '-display', 'none', '-serial', 'stdio', '-monitor', 'none', '-no-reboot', '-nic', 'user,model=virtio-net-pci' if network else 'none',
            '-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}CODE_4M.secboot.fd',
            '-drive', 'if=pflash,format=raw,file=vars.fd',
            '-drive', 'if=none,id=target,format=raw,file=target.raw',
            '-device', 'virtio-blk-pci,drive=target,serial=G0Disposable,bootindex=2']
    if external:
        args += ['-drive', 'if=none,id=media,format=raw,file=external.raw,readonly=on',
                 '-device', 'virtio-blk-pci,drive=media,bootindex=1']
    if clone:
        args += ['-drive', 'if=none,id=clone,format=raw,file=known.target.raw,readonly=on',
                 '-device', 'virtio-blk-pci,drive=clone,bootindex=3']
    print('G0 scenario', case)
    start = time.monotonic()
    with (evidence / (case + '.serial')).open('w') as log, pexpect.spawn(
            'qemu-system-x86_64', args, encoding='utf-8', codec_errors='replace',
            timeout=100, echo=False) as vm:
        vm.logfile_read = log
        try:
            yield vm
            if kill:
                vm.kill(signal.SIGKILL)
            vm.expect(pexpect.EOF)
            vm.close()
            if kill:
                assert vm.signalstatus == signal.SIGKILL
            else:
                assert vm.exitstatus == 0
            with (evidence / 'times').open('a') as times:
                print(case, round(time.monotonic() - start, 3), file=times)
        finally:
            log.flush()
            print(Path(log.name).read_text()[-3500:])


disk('external.raw', True)
disk('target.raw')
copyfile('secure.fd', 'vars.fd')
with guest('install', external=True) as vm:
    vm.expect_exact('G0 kernel R secure=1')
    vm.expect_exact('G0 recovery ' + a)
    vm.sendline('install')
    vm.expect_exact('G0 installed ' + a)

def boot(vm, role, operation, secure=True):
    commit = a if role == 'A' else b
    kernel = '6.12.117' if role == 'A' else '6.12.121'
    vm.expect_exact(f'G0 kernel {role} secure={int(secure)} {kernel}+deb13-amd64')
    vm.expect_exact('Validated commit signature')
    vm.expect_exact('mounted successfully (verity=true)')
    vm.expect_exact(f'G0 booted {role} {commit}')
    vm.sendline(operation)


with guest('first') as vm:
    boot(vm, 'A', 'seed')
    vm.expect_exact('G0 finished seed')

def fixture(name, restore=False):
    for file in ('target.raw', 'vars.fd'):
        pair = (file, name + '.' + file)
        command('cp', '--sparse=always', *(pair[::-1] if restore else pair))


def healthy(case, role, operation='check', secure=True):
    with guest(case, secure=secure) as vm:
        boot(vm, role, operation, secure)
        vm.expect_exact('G0 finished ' + operation)


def esp_write(path, contents):
    command('mcopy', '-o', '-i', 'target.raw@@1048576', '-', '::' + path, input=contents)


def select(role):
    esp_write('/loader/loader.conf', f'editor no\ndefault tilanux-{role}.conf\n'.encode())


def stage(case, operation='delta', cut=None):
    with guest(case, network=True, kill=cut is not None) as vm:
        boot(vm, 'A', operation)
        for phase in boundaries:
            vm.expect_exact('G0 boundary ' + phase)
            if phase == cut:
                return
            vm.sendline('next')
        vm.expect_exact('G0 staged ' + b)
        vm.expect_exact('G0 finished ' + operation)


boundaries = ['before-deploy', 'after-deploy', 'before-uki', 'after-uki', 'before-publish', 'published']
fixture('known')
fixture('known', True)
copyfile(ovmf + 'VARS_4M.fd', 'vars.fd')
healthy('uefi', 'A', secure=False)

fixture('known', True)
command('sfdisk', '--part-uuid', 'target.raw', '1', str(uuid.uuid4()))
healthy('different-esp', 'A')

fixture('known', True)
with guest('clone', clone=True) as vm:
    vm.expect_exact('G0 refusal ambiguous ESP')
    vm.expect_exact('G0 init refused')

fixture('known', True)
esp_write('/loader/entries/tilanux-a.conf', b'title Override\nsort-key tilanux\nversion 1\n'
          b'efi /EFI/Tilanux/A.efi\noptions init=/bin/false root=/dev/null ostree=/wrong ostree.prepare-root.composefs=0\n')
healthy('refuse-options', 'A')
assert 'init=/bin/false' not in (evidence / 'refuse-options.serial').read_text()

fixture('known', True)
healthy('break-locator', 'A', 'break')
select('r')
with guest('local', external=False) as vm:
    vm.expect_exact('G0 kernel R secure=1')
    vm.expect_exact('G0 recovery ' + a)
    vm.sendline('reinstall')
    vm.expect_exact('G0 reinstalled ' + a)
select('a')
healthy('reinstalled', 'A')

fixture('known', True)
copyfile('transport/A.efi', 'unsigned.efi')
command('sbattach', '--remove', 'unsigned.efi')
command('sbsign', '--key', 'keys/release', '--cert', 'release.pem', '--output', 'untrusted.efi', 'unsigned.efi')
command('sbverify', '--cert', 'release.pem', 'untrusted.efi')
assert run(['sbverify', '--cert', 'boot.pem', 'untrusted.efi']).returncode != 0
esp_write('/EFI/Tilanux/A.efi', Path('untrusted.efi').read_bytes())
with guest('untrusted', kill=True) as vm:
    vm.expect_exact(r'Error loading \EFI\Tilanux\A.efi: Access denied', timeout=25)
    assert 'G0 kernel' not in vm.before

fixture('known', True)
command('truncate', '-s', '64M', 'encrypted.img')
command('cryptsetup', 'luksFormat', '--type', 'luks2', '--batch-mode', '--key-file=-',
        'encrypted.img', input=os.urandom(32))
command('dd', 'if=encrypted.img', 'of=target.raw', 'bs=1M', 'seek=385', 'conv=notrunc')
with guest('encrypted') as vm:
    vm.expect_exact('G0 unsupported pool crypto_LUKS')
    vm.expect_exact('G0 init refused')
select('r')
with guest('recovery-independent') as vm:
    vm.expect_exact('G0 kernel R secure=1')
    vm.expect_exact('G0 recovery ' + a)
    vm.sendline('inspect')
    vm.expect_exact('G0 independent recovery')

fixture('known', True)
tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
tls.load_cert_chain('tls.pem', 'keys/tls')
with HTTPServer(('127.0.0.1', 9443), partial(SimpleHTTPRequestHandler, directory='transport')) as server:
    server.socket = tls.wrap_socket(server.socket, server_side=True)
    worker = threading.Thread(target=server.serve_forever)
    worker.start()
    try:
        stage('update')
        fixture('staged')
        healthy('trial', 'B', 'accept')
        healthy('accepted', 'B')
        select('a')
        healthy('rollback', 'A', 'rollback')
        fixture('known', True)
        stage('full', 'fallback')
        healthy('from-full', 'B')
        for case, file in [('metadata', 'B.release'), ('payload', 'AB.delta')]:
            fixture('known', True)
            path = Path('transport') / file
            original = path.read_bytes()
            try:
                path.write_bytes(original[:-1])
                with guest('invalid-' + case, network=True) as vm:
                    boot(vm, 'A', 'delta')
                    vm.expect_exact('Verification failure' if case == 'metadata' else 'AB.delta: FAILED')
                    vm.expect_exact('G0 transaction failed at acquire')
            finally:
                path.write_bytes(original)
            healthy('after-invalid-' + case, 'A')
        for mode, reason in [('early', 'exhausted'), ('late', 'incompatible-schema'),
                             ('hang', 'watchdog-armed'), ('corrupt', 'integrity')]:
            fixture('known', True)
            stage('stage-' + mode, mode)
            for attempt in (1, 2):
                with guest(f'{mode}-{attempt}') as vm:
                    if mode == 'early':
                        vm.expect_exact('G0 kernel B secure=1')
                        vm.expect_exact('G0 wrong deployment')
                    else:
                        boot(vm, 'B', mode)
                        if mode == 'corrupt':
                            vm.expect_exact("'/usr/share/probe': Input/output error")
                        vm.expect_exact({'hang': 'G0 watchdog armed', 'late': 'G0 rejected incompatible-schema',
                                         'corrupt': 'G0 integrity refusal'}[mode])
            with guest('fallback-' + mode) as vm:
                boot(vm, 'A', 'failed')
                vm.expect_exact('G0 fallback ' + reason)
                vm.expect_exact('G0 finished failed')
        for cut in boundaries:
            fixture('known', True)
            stage('cut-' + cut, cut=cut)
            healthy('resume-' + cut, 'B' if cut == 'published' else 'A')
    finally:
        server.shutdown()
        worker.join()

fixture('staged', True)
esp_write('/EFI/Tilanux/B.efi', Path('transport/A.efi').read_bytes())
with guest('wrong-uki') as vm:
    vm.expect_exact('G0 refusal entry and UKI disagree')
    vm.expect_exact('G0 init refused')
