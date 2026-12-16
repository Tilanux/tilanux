# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from pathlib import Path
import json
import os
import stat
import sys
import time

from release import artifact, encode, identity, validate


def expanded_bytes(root):
    # Bound a non-sparse checkout with no hard-link credits. Include an
    # extra filesystem block per entry for directories, xattrs and metadata.
    total = 0
    for directory, folders, names in os.walk(root, onerror=fail):
        for name in folders + names:
            entry = os.lstat(os.path.join(directory, name))
            total += 4096
            if stat.S_ISREG(entry.st_mode) or stat.S_ISLNK(entry.st_mode):
                total += ((entry.st_size + 4095) // 4096) * 4096
    return total


def fail(error):
    raise error


label = sys.argv[1]
out = Path(label)
record = json.loads(Path('/inputs/release.json').read_bytes())
content = identity()
commit = Path(label + '-installed.commit').read_text().strip()
files = record['artifacts']
files['construction.json'] = artifact(Path('/inputs/release.json'))
files['deployment.builder'] = artifact(Path('/evidence/builder'))
for path in out.iterdir():
    files[path.name] = artifact(path)
now = int(time.time())
record.update(kind='release', identity=content, built=now, notes='UEFI verification candidate with isolated test trust.',
              transport=dict(commit=commit, recoveryCommit=Path(label + '-recovery.commit').read_text().strip(),
                             installedBytes=expanded_bytes('installed'), recoveryBytes=expanded_bytes('recovery'),
                             payloadFor=commit, recoveryFor=content['id'], stateMin=1, stateMax=1, state=1,
                             efiSigner=artifact(Path('trust/boot.pem'))['sha256'], fromSequence=0,
                             expires=now + 86400, deltas={p.stem: commit for p in out.glob('*.delta')}))
validate(record)
(out / 'release.json').write_bytes(encode(record))
