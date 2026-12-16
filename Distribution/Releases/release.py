#!/usr/bin/python3
# Copyright (c) 2026 Asaad Khan. All rights reserved.
# Part of Tilanux. See LICENSE and NOTICE at the repository root.
"""Construction and offline verification of Tilanux release metadata."""
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys

import jsonschema

MAX_METADATA = 1024 * 1024
MAX_ARTIFACT = 64 * 1024**3
ROLES = ("installed", "recovery")


def require(condition, detail):
    if not condition:
        raise ValueError(detail)


def encode(value):
    return (json.dumps(value, sort_keys=True, separators=(",", ":"), allow_nan=False) + "\n").encode()


def identifier(version, sequence):
    return f"tilanux-{version}-candidate.{sequence}-amd64"


def identity():
    version = Path("/src/Debian/debian/tilanux-release/os-release.d/usr/lib/os-release")
    product = re.search(r'^VERSION_ID="([0-9.]+)"$', version.read_text(), re.M)[1]
    sequence = int(os.environ["SEQUENCE"])
    return dict(id=identifier(product, sequence), version=product, sequence=sequence,
                channel="candidate", architecture="amd64", revision=os.environ["GITHUB_SHA"])


def artifact(path):
    info = path.lstat()
    require(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= MAX_ARTIFACT, path)
    with path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    return {"size": info.st_size, "sha256": digest}


def validate(record):
    schema = json.loads(Path(__file__).with_name("release.schema.json").read_bytes())
    jsonschema.Draft202012Validator(schema).validate(record)
    content = record["identity"]
    require(content["id"] == identifier(content["version"], content["sequence"]), "release ID")
    kernel = record["kernel"]
    upstream, revision = kernel["package"].split("-")
    suffix = revision.split("+")[1]
    require(kernel["abi"] == f"{upstream}-{suffix}-amd64", "package ABI")
    files = record["artifacts"]
    for name in files:
        require(re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]{0,126}", name), "unsafe filename")
    for name in ("components.tsv", "sources.tsv", "packages.tsv", "indexes", "versions",
                 "final.config", "config.diff", "signing_key.x509", "construction.InRelease",
                 "kernel.builder", "packages.builder", "tree.builder", "builder", "kernel.deb",
                 "headers.deb", "kernel.SHA256SUMS", "tree.SHA256SUMS"):
        require(name in files, name)
    for suffix in ("packages", "modules", "initramfs", "tar.zst", "licenses", "identity"):
        for role in ROLES:
            require(f"{role}.{suffix}" in files, suffix)
    require(files["installed.modules"] == files["recovery.modules"], "different module sets")
    for suffix in ("packages", "tar.zst"):
        require(files[f"installed.{suffix}"] != files[f"recovery.{suffix}"], "identical roots")
    if record["kind"] == "construction":
        require(not any(n.endswith((".efi", ".delta", ".full")) for n in files), "premature transport")
        return
    transport = record["transport"]
    commit = transport["commit"]
    require(transport["payloadFor"] == commit, "offline endpoint")
    require(transport["recoveryCommit"] != commit, "recovery commit")
    require(transport["recoveryFor"] == content["id"], "recovery mismatch")
    require(transport["stateMin"] <= transport["state"] <= transport["stateMax"], "state range")
    require(transport["fromSequence"] < content["sequence"], "invalid transition")
    require(transport["expires"] > record["built"], "expiry")
    for name in ("installed.efi", "recovery.efi", "manager.efi", "system.full", "recovery.runtime"):
        require(name in files, name)
    require(files["installed.efi"] != files["recovery.efi"], "boot roles")
    for base, target in transport["deltas"].items():
        require(base != commit and target == commit and f"{base}.delta" in files, "wrong delta")
    require({n for n in files if n.endswith(".delta")} ==
            {base + ".delta" for base in transport["deltas"]}, "unbound delta")


def verify(directory, public, expected, kind, minimum_sequence):
    manifest = directory / "release.json"
    signature = directory / "release.sig"
    for path, limit in ((manifest, MAX_METADATA), (signature, 1024)):
        info = path.lstat()
        require(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= limit, path)
    raw = manifest.read_bytes()
    subprocess.run(["openssl", "dgst", "-sha256", "-verify", public, "-signature", signature],
                   input=raw, check=True, timeout=10)
    record = json.loads(raw)
    require(encode(record) == raw, "noncanonical metadata")
    validate(record)
    require(record["identity"] == expected and record["kind"] == kind, "unexpected publication")
    require(record["identity"]["sequence"] > minimum_sequence, "stale sequence")
    for name, wanted in record["artifacts"].items():
        require(artifact(directory / name) == wanted, f"artifact mismatch: {name}")
    for role in ROLES:
        require((directory / f"{role}.identity").read_bytes() == encode(expected), "root identity")
        kernel = record["kernel"]
        name = "tilanux-linux-image-" + kernel["abi"]
        with (directory / f"{role}.packages").open() as packages:
            matches = [line.split("\t")[:3] for line in packages if line.startswith("tilanux-linux-image-")]
        require(matches == [[name, kernel["package"], expected["architecture"]]], "root kernel")
    return record


def compose(out):
    abi = (out / "abi").read_text().strip()
    version = subprocess.check_output(["dpkg-deb", "-f", out / "kernel.deb", "Version"], text=True).strip()
    files = {p.name: artifact(p) for p in out.iterdir() if p.is_file() and p.stat().st_size}
    record = dict(schema=1, kind="construction", identity=identity(), built=int(os.environ["SOURCE_DATE_EPOCH"]),
                  environment="trixie-amd64-uefi-gpt", boot="systemd-boot-uki-composefs",
                  kernel={"abi": abi, "package": version}, artifacts=files,
                  notes="Construction candidate for package and root verification only.")
    validate(record)
    (out / "release.json").write_bytes(encode(record))


if __name__ == "__main__":
    out = Path("/out")
    if sys.argv[1] == "identity":
        sys.stdout.buffer.write(encode(identity()))
    elif sys.argv[1] == "compose":
        compose(out)
    elif sys.argv[1] == "verify":
        print(verify(out, Path(sys.argv[2]), identity(), "construction", 0)["identity"])
    else:
        raise SystemExit("expected identity, compose or verify")
