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
    deploy = record["installation"]
    require(deploy["image"] == "tilanux-recovery-image-" + content["id"]
            and deploy["version"] == str(content["sequence"]), "Recovery package")
    kernel = record["kernel"]
    require(kernel["abi"].split("+")[0] == kernel["package"].split("-")[0], "package ABI")
    files = record["artifacts"]
    for name in files:
        require(re.fullmatch(r"[a-zA-Z0-9][a-zA-Z0-9_.-]{0,126}", name), "unsafe filename")
    for name in ("components.tsv", "sources.tsv", "packages.tsv", "indexes", "versions",
                 "construction.InRelease", "construction.gpg", "closure.InRelease", "closure.gpg",
                 "Packages", "packages.builder", "builder", "kernel.deb", "abi"):
        require(name in files, name)
    for suffix in ("packages", "modules", "initramfs", "licenses", "identity"):
        for role in ROLES:
            require(f"{role}.{suffix}" in files, suffix)
    require(files["installed.modules"] == files["recovery.modules"], "different base module sets")
    require(files["installed.packages"] != files["recovery.packages"], "identical roots")
    require({"system.tar.zst", "recovery.deb", "coordinator.deb", "tilanux.der", "stock.kernel", "installation.gpg", "recovery.squashfs", "recovery.binding", "recovery.compression"} <= files.keys(),
            "incomplete runtime")
    require("recovery.tar.zst" not in files, "alternate runtime")
    require({n for n in files if n.endswith(".efi")} ==
            {"shim.efi", "mokmanager.efi", "external.efi", "installed.efi"}, "EFI closure")
    require(files["installed.efi"] != files["external.efi"], "stock installed loader")
    require(not any(n.endswith((".delta", ".full")) for n in files), "unexpected transport")


def verify(directory, public, expected, kind, minimum_sequence):
    manifest = directory / "release.json"
    signature = directory / "release.sig"
    for path, limit in ((manifest, MAX_METADATA), (signature, 1024)):
        info = path.lstat()
        require(stat.S_ISREG(info.st_mode) and 0 < info.st_size <= limit, path)
    raw = manifest.read_bytes()
    subprocess.run(["gpgv", "--keyring", public, signature, "-"], input=raw, check=True, timeout=10)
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
        name = "linux-image-" + kernel["abi"]
        with (directory / f"{role}.packages").open() as packages:
            matches = [line.split("\t")[:3] for line in packages if re.match(r"linux-image-[0-9]", line)]
        require(matches == [[name, kernel["package"], expected["architecture"]]], "root kernel")
    return record


def compose(out):
    abi = (out / "abi").read_text().strip()
    version = subprocess.check_output(["dpkg-deb", "-f", out / "kernel.deb", "Version"], text=True).strip()
    files = {p.name: artifact(p) for p in out.iterdir() if p.is_file() and p.stat().st_size}
    content = identity()
    expanded = int((out / "expanded").read_text())
    installation = dict(layout=1, runtime=1, expanded=expanded,
                        workspace=files["recovery.deb"]["size"] + files["coordinator.deb"]["size"] + 2 * 1024**3,
                        image="tilanux-recovery-image-" + content["id"], version=str(content["sequence"]))
    record = dict(schema=2, installation=installation, kind="construction", identity=identity(), built=int(os.environ["SOURCE_DATE_EPOCH"]),
                  environment="trixie-amd64-uefi-gpt", boot="systemd-boot-type1",
                  kernel={"abi": abi, "package": version}, artifacts=files,
                  notes="Isolated installation candidate with disposable signing and stock Type 1 boot.")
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
