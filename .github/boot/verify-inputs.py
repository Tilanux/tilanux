# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
from release import verify, Path, identifier
root = Path('/inputs')
revision, sequence = Path('/evidence/construction').read_text().split()
verify(root, root / 'verification.pem',
       dict(id=identifier('0.1.1', int(sequence)), architecture='amd64', channel='candidate',
            sequence=int(sequence), version='0.1.1', revision=revision), 'construction', 0)
