# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Read identities from the actual disk between powered-off guest runs."""
import json
from pathlib import Path
import subprocess
import sys

mode, baseline, changes, logical = sys.argv[1:]
disk = Path('target.raw')
table = json.loads(subprocess.check_output(['sfdisk', '--sector-size', logical, '--json', disk]))['partitiontable']
parts = table['partitions']
assert len(parts) == (4 if logical == '4096' else 5)
assert table['sectorsize'] == int(logical)
records = {}
for name, part in zip(('efi', 'system', 'data', 'recovery'), parts[-4:], strict=True):
    offset = int(logical) * part['start']
    length = int(logical) * part['size']
    assert not offset % 1048576 and not length % 1048576
    identifier = subprocess.check_output(['blkid', '-p', '-O', str(offset), '-S', str(length),
                                          '-s', 'UUID', '-o', 'value', disk], text=True).strip()
    assert identifier
    records[name] = identifier
out = Path('/evidence')
if baseline != '-':
    prior = json.loads((out / (baseline + '.roles')).read_text())
    assert table == prior['table']
    for name in records:
        assert (records[name] != prior['ids'][name]) == (name in changes.split(',')), name
(out / (mode + '.roles')).write_text(json.dumps(dict(table=table, ids=records), indent=2))
print(mode, records)
