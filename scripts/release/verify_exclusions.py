# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify reviewed historical and disputed source exclusions in all release archives."""
import argparse
import gzip
import hashlib
import io
import json
from pathlib import Path
import tarfile
import zipfile

from release_inputs import files, require


def walk(zip_path, known, disputed_names):
    report = {"files": 0, "bytes": 0, "nestedContainers": [], "nonregularMembers": 0, "matches": []}
    def visit(name, data):
        report["files"] += 1
        report["bytes"] += len(data)
        if report["bytes"] > 5*1024**3 or len(data) > 500*1024**2:
            raise ValueError("Archive expansion limit: "+name)
        sig = hashlib.sha256(data).hexdigest()
        if sig in known or ("mingw-w64-crt/math/" in name.lower() and name.split("/")[-1].lower() in disputed_names):
            report["matches"].append(name)
        low = name.lower()
        if low.endswith(".zip"):
            report["nestedContainers"].append(name)
            with zipfile.ZipFile(io.BytesIO(data)) as z:
                for m in z.infolist():
                    if not m.is_dir():
                        visit(name+"!/"+m.filename, z.read(m))
        elif low.endswith((".tar.gz", ".tgz", ".tar.xz", ".tar.bz2", ".tar")):
            report["nestedContainers"].append(name)
            with tarfile.open(fileobj=io.BytesIO(data),mode="r:*") as t:
                for m in t:
                    if m.isfile():
                        if m.size > 500*1024**2:
                            raise ValueError(m.name)
                        visit(name+"!/"+m.name, t.extractfile(m).read())
                    elif not m.isdir():
                        report["nonregularMembers"] += 1
        elif low.endswith(".gz"):
            report["nestedContainers"].append(name)
            with gzip.GzipFile(fileobj=io.BytesIO(data)) as f:
                visit(name+"!/"+name.rsplit("/",1)[-1][:-3], f.read(500*1024**2+1))
    with zipfile.ZipFile(zip_path) as z:
        for m in z.infolist():
            if not m.is_dir():
                visit(m.filename, z.read(m))
    require(not report["matches"], str(report["matches"]))
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("packages", type=Path)
    args = parser.parse_args()
    _, packages = files(args.packages)
    controls = json.loads(Path(__file__).with_name("excluded-inputs.json").read_bytes())
    hashes = set(controls["historicalBlobHashes"]) | set(controls["disputedSourceHashes"])
    for label, path in packages.items():
        result = walk(path, hashes, set(controls["disputedSourceNames"]))
        print(f"{label}: {result['files']} files, {len(result['nestedContainers'])} nested containers, zero excluded matches")
