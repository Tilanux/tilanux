# Copyright (c) 2026 Asaad Khan.
# All rights reserved.
#
# Part of Tilanux. See LICENSE and NOTICE at the repository root.

"""Require the signed suite to contain exactly the planned source and binary versions."""

import sys
from email import message_from_string
from pathlib import Path


def records(path):
    for paragraph in path.read_text().strip().split("\n\n"):
        yield message_from_string(paragraph)


def check(path, expected):
    remaining = expected.copy()
    for record in records(path):
        name = record["Package"]
        actual = (record.get("Source", name), record["Version"])
        if remaining.pop(name, None) != actual:
            sys.exit(f"{path}: unexpected or duplicate {name} {actual}")
    if remaining:
        sys.exit(f"{path}: missing {', '.join(remaining)}")


suite = Path(sys.argv[1])
sources = {}
binaries = {}
for row in (suite / "manifest.tsv").read_text().splitlines():
    if row.startswith("#"):
        continue
    project, source, version, _ = row.split("\t")
    control = Path(__file__).parent / project / "debian/control"
    header, *packages = records(control)
    if header["Source"] != source or source in sources:
        sys.exit(f"{control}: inconsistent source {source}")
    sources[source] = (source, version)
    for package in packages:
        name = package["Package"]
        if not name or name in binaries:
            sys.exit(f"{control}: invalid or duplicate binary {name}")
        binaries[name] = (source, version)

check(suite / "main/source/Sources", sources)
check(suite / "main/binary-amd64/Packages", binaries)
print(f"Verified {len(sources)} sources and {len(binaries)} binaries")
