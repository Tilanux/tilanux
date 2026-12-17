# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from pathlib import Path
import subprocess
import tarfile

for case in ['absolute', 'parent', 'symlink', 'hardlink', 'device', 'replace', 'cross-volume']:
    path = Path('unsafe') / case
    path.mkdir(parents=True)
    with tarfile.open(path / 'bad.tar', 'w') as archive:
        def entry(name, kind=tarfile.REGTYPE, link=''):
            item = tarfile.TarInfo(name)
            item.type = kind
            item.linkname = link
            archive.addfile(item)

        for directory in ['.', './var', './var/lib', './var/lib/dpkg', './usr', './usr/lib',
                          './usr/lib/tilanux', './home']:
            entry(directory, tarfile.DIRTYPE)
        entry('./var/lib/dpkg/status')
        entry('./usr/lib/tilanux/release.json')
        if case == 'absolute':
            entry('/outside')
        if case == 'parent':
            entry('./../outside')
        if case == 'symlink':
            entry('./alias', tarfile.SYMTYPE, '/tmp')
            entry('./alias/escape')
        if case == 'hardlink':
            entry('./alias', tarfile.LNKTYPE, './../outside')
        if case == 'device':
            entry('./device', tarfile.CHRTYPE)
        if case == 'replace':
            entry('./file')
            entry('./file', tarfile.DIRTYPE)
        if case == 'cross-volume':
            entry('./home/personal')
    subprocess.run(['zstd', '-q', path / 'bad.tar', '-o', path / 'system.tar.zst'], check=True)
