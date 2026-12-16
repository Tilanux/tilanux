#!/usr/bin/python3
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Map each selected binary to the exact source in the authenticated indexes."""
from pathlib import Path
import re
import subprocess

import apt_pkg

apt_pkg.init()
required = set()
with open("dists/trixie/main/binary-amd64/Packages", "rb") as index, open("packages.tsv", "w") as out:
    for package in apt_pkg.TagFile(index):
        name, version = package["Package"], package["Version"]
        source, _, revision = package.get("Source", name).partition(" ")
        revision = revision.strip("()") or version
        print(name, version, package["Architecture"], package["SHA256"], package["Size"],
              source, revision, sep="\t", file=out)
        if source not in {"tilanux-linux", "composefs", "ostree"}:
            required.add((source, revision))

records = {}
indexes = [Path("/packages/dists/trixie-candidate/main/source/Sources")]
indexes.extend(sorted(Path("/var/lib/apt/lists").glob("*_Sources*")))
for path in indexes:
    if path.is_relative_to("/packages"):
        origin = "construction"
    elif "debian-security" in path.name:
        origin = "debian-security"
    else:
        origin = "debian"
    with subprocess.Popen(["/usr/lib/apt/apt-helper", "cat-file", path],
                          stdout=subprocess.PIPE) as stream:
        for entry in apt_pkg.TagFile(stream.stdout):
            key = entry["Package"], entry["Version"]
            if key not in required:
                continue
            files = []
            for row in entry["Checksums-Sha256"].splitlines():
                if not row.strip():
                    continue
                digest, size, filename = row.split()
                if not re.fullmatch("[a-f0-9]{64}", digest) or not size.isdecimal():
                    raise ValueError(row)
                files.append((origin, entry["Directory"] + "/" + filename, size, digest))
            if not any(item[1].endswith(".dsc") for item in files):
                raise ValueError(key)
            records[key] = files
        if stream.wait():
            raise RuntimeError(path)
if missing := required.difference(records):
    raise ValueError(f"Missing signed source records for {sorted(missing)}")
with open("sources.tsv", "w") as out:
    for key in sorted(records):
        for item in sorted(records[key]):
            print(*key, *item, file=out, sep="\t")
