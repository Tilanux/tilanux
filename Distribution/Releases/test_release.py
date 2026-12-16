#!/usr/bin/python3
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Exercise schema boundaries on the actual signed construction record."""
import copy
import json
from pathlib import Path
import subprocess
import tempfile
import unittest

import jsonschema

from release import identity, validate, verify


class ReleaseTest(unittest.TestCase):
    def setUp(self):
        self.record = json.loads(Path("/out/release.json").read_bytes())
        self.key = Path("/public.pem")

    def reject(self):
        with self.assertRaises((jsonschema.ValidationError, ValueError)):
            validate(self.record)

    def test_signed_identity(self):
        for key, value in (("revision", "0" * 40), ("channel", "stable"), ("architecture", "arm64")):
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "unexpected publication"):
                verify(Path("/out"), self.key, {**identity(), key: value}, "construction", 0)

    def test_stale(self):
        with self.assertRaisesRegex(ValueError, "stale sequence"):
            verify(Path("/out"), self.key, identity(), "construction", identity()["sequence"])

    def test_wrong_signature(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp)
            (path / "release.json").write_bytes(Path("/out/release.json").read_bytes() + b" ")
            (path / "release.sig").write_bytes(Path("/out/release.sig").read_bytes())
            with self.assertRaises(subprocess.CalledProcessError):
                verify(path, self.key, identity(), "construction", 0)

    def test_construction_is_not_boot_authority(self):
        with self.assertRaisesRegex(ValueError, "unexpected publication"):
            verify(Path("/out"), self.key, identity(), "release", 0)
        self.record["kind"] = "release"
        self.reject()

    def test_bad_references(self):
        original = self.record
        for change in [
            {"../escape": {"size": 10, "sha256": "0" * 64}},
            {"bad": {"size": 2**64, "sha256": "0" * 64}},
            {"recovery.modules": {"size": 10, "sha256": "0" * 64}},
            {"recovery.packages": original["artifacts"]["installed.packages"]},
        ]:
            self.record = copy.deepcopy(original)
            self.record["artifacts"].update(change)
            self.reject()

    def test_kernel_mismatch(self):
        self.record["kernel"]["abi"] = "6.12.121-tilanux999-amd64"
        self.reject()

    def test_transport_schema(self):
        # Exercise cross-references with test-only digest values. Never sign this fixture.
        self.record["kind"] = "release"
        base, target = "a" * 64, "b" * 64
        self.record["transport"] = dict(commit=target, recoveryCommit="c" * 64, payloadFor=target, recoveryFor=identity()["id"],
                                        efiSigner="e" * 64, state=1, stateMin=1, stateMax=2,
                                        installedBytes=4 << 30, recoveryBytes=3 << 30,
                                        fromSequence=0, expires=self.record["built"] + 100,
                                        deltas={base: target})
        for i, name in enumerate(("installed.efi", "recovery.efi", "manager.efi", "system.full",
                                  "recovery.runtime", base + ".delta")):
            self.record["artifacts"][name] = {"size": 1, "sha256": str(i) * 64}
        validate(self.record)
        original = self.record
        for change in [dict(payloadFor=base), dict(recoveryFor="other"), dict(deltas={base: base}),
                       dict(installedBytes=0), dict(recoveryBytes=4097), dict(installedBytes=1 << 37),
                       dict(stateMax=0), dict(fromSequence=identity()["sequence"]), dict(expires=1)]:
            self.record = copy.deepcopy(original)
            self.record["transport"].update(change)
            self.reject()


if __name__ == "__main__":
    unittest.main(verbosity=2)
