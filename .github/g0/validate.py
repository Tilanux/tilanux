# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from contextlib import contextmanager
from pathlib import Path
from shutil import copyfile
from subprocess import check_output, run
import ssl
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
def guest(case, *, external=False, secure=True, network=False):
    suffix = '.secboot' if secure else ''
    args = ['-machine', 'q35,smm=on,accel=kvm:tcg', '-cpu', 'host' if Path('/dev/kvm').exists() else 'max', '-m', '3072', '-smp', '2',
            '-global', 'driver=cfi.pflash01,property=secure,value=on',
            '-display', 'none', '-serial', 'stdio', '-monitor', 'none', '-no-reboot', '-nic', 'user,model=virtio-net-pci' if network else 'none',
            '-drive', f'if=pflash,format=raw,readonly=on,file={ovmf}CODE_4M{suffix}.fd',
            '-drive', 'if=pflash,format=raw,file=vars.fd',
            '-drive', 'if=none,id=target,format=raw,file=target.raw',
            '-device', 'virtio-blk-pci,drive=target,serial=G0Disposable,bootindex=2']
    if external:
        args += ['-drive', 'if=none,id=media,format=raw,file=external.raw,readonly=on',
                 '-device', 'virtio-blk-pci,drive=media,bootindex=1']
    print('G0 scenario', case)
    with (evidence / (case + '.serial')).open('w') as log, pexpect.spawn(
            'qemu-system-x86_64', args, encoding='utf-8', codec_errors='replace',
            timeout=100, echo=False) as vm:
        vm.logfile_read = log
        try:
            yield vm
            vm.expect(pexpect.EOF)
            vm.close()
            assert vm.exitstatus == 0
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

tls = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
tls.load_cert_chain('tls.pem', 'keys/tls')
with HTTPServer(('127.0.0.1', 9443), partial(SimpleHTTPRequestHandler, directory='transport')) as server:
    server.socket = tls.wrap_socket(server.socket, server_side=True)
    worker = threading.Thread(target=server.serve_forever)
    worker.start()
    try:
        with guest('update', network=True) as vm:
            boot(vm, 'A', 'delta')
            for phase in ['before-deploy', 'after-deploy', 'before-uki', 'after-uki', 'before-publish', 'published']:
                vm.expect_exact('G0 boundary ' + phase)
                vm.sendline('next')
            vm.expect_exact('G0 staged ' + b)
            vm.expect_exact('G0 finished delta')
    finally:
        server.shutdown()
        worker.join()

with guest('trial') as vm:
    boot(vm, 'B', 'accept')
    vm.expect_exact('G0 finished accept')
