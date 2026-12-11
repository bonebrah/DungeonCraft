# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Produce five Syft SBOMs and a curated component graph for the exact RC3 Git source and distribution archives."""
import argparse
from collections import Counter
import hashlib
import json
import os
from pathlib import Path
import platform
import subprocess
import tempfile
import zipfile

from release_inputs import files as release_files


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(stream):
    return hashlib.file_digest(stream, "sha256").hexdigest()


def dump(path, value):
    path.write_text(json.dumps(value, indent=2, ensure_ascii=True) + "\n", encoding="utf-8")


def prepare(args, inputs, paths, commit):
    """Validate shared extracted inputs if provided; otherwise extract only hash-pinned ZIPs."""
    for key, package in paths.items():
        target = inputs / key
        with zipfile.ZipFile(package) as archive:
            if not args.inputs:
                archive.extractall(target)
            members = {n.filename for n in archive.infolist() if not n.is_dir()}
            files = {p.relative_to(target).as_posix() for p in target.rglob("*") if p.is_file()}
            require(members == files, f"Extracted file set mismatch: {key}")
            for name in sorted(members):
                with archive.open(name) as one, (target / name).open("rb") as other:
                    require(digest(one) == digest(other), f"Extracted bytes differ: {key}/{name}")
    source = inputs / "Corresponding-Source/Source"
    objects = subprocess.check_output(["git", "-C", str(args.repo), "ls-tree", "-rz", commit])
    entries = [line.split(b"\t", 1) for line in objects.rstrip(b"\0").split(b"\0")]
    files = {p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file()}
    require({name.decode() for _, name in entries} == files, "Git source path mismatch")
    for meta, name in entries:
        _, kind, sha1 = meta.split()
        data = (source / name.decode()).read_bytes()
        blob = b"blob " + str(len(data)).encode() + b"\0" + data
        require(kind == b"blob" and hashlib.sha1(blob).hexdigest() == sha1.decode(), f"Git mismatch: {name}")
    return len(files)


def run_scans(args, inputs, tmp, release, paths):
    version = subprocess.check_output([args.syft, "version"], text=True)
    require("Version:       1.57.2\n" in version, "Expected Syft 1.57.2")
    validator = subprocess.check_output([args.validator, "--version"], text=True).strip()
    require(validator.split("+")[0] == "0.33.1", "Expected CycloneDX CLI 0.33.1")
    receipt = {"git": release["publicCommit"], "archives": release["archives"], "syftVersion": version.splitlines(),
               "validatorVersion": validator, "python": platform.python_version(), "scans": {}}
    env = os.environ.copy()
    env.update(SYFT_CHECK_FOR_APP_UPDATE="false", SYFT_PACKAGE_NESTED_ARCHIVE_MAX_DEPTH="2",
               SYFT_PACKAGE_NESTED_ARCHIVE_MAX_DISK_BYTES="6442450944",
               SYFT_PACKAGE_NESTED_ARCHIVE_MAX_MEMORY_BYTES="134217728",
               SYFT_JAVA_USE_NETWORK="false", SYFT_GOLANG_SEARCH_REMOTE_LICENSES="false",
               SYFT_JAVASCRIPT_SEARCH_REMOTE_LICENSES="false", SYFT_PYTHON_SEARCH_REMOTE_LICENSES="false")
    for label, path in [("Git", "Corresponding-Source/Source"), *((k, k) for k in paths)]:
        cdx = args.output / (label + ".cdx.json")
        details = tmp / (label + ".syft.json")
        subprocess.run([args.syft, "dir:" + path, "--source-name", "DungeonCraft-RC3-" + label,
                        "--source-version", "RC3", "-o", "cyclonedx-json=" + str(cdx),
                        "-o", "syft-json=" + str(details)], check=True, cwd=inputs, env=env)
        report = json.loads(details.read_bytes())
        unknown = [{"path": f["location"].get("fullPath") or f["location"]["path"],
                    "reasons": f["unknowns"]} for f in report.get("files", []) if f.get("unknowns")]
        receipt["scans"][label] = {
            "components": len(report["artifacts"]), "unknownLocations": len(unknown),
            "catalogers": dict(sorted(Counter(a["foundBy"] for a in report["artifacts"]).items())),
            "unknowns": unknown,
        }
    return receipt


def curated(inputs, binary_hashes):
    """Record primary grants and scoped roles. Detailed embedded terms remain in the cited files."""
    graph = json.loads(Path(__file__).with_name("components.json").read_bytes())
    components = []
    edges = []
    for entry in graph:
        ref, kind, name, ver, role, license_value, evidence, deps = entry
        for path in evidence:
            require((inputs / path).is_file(), f"Evidence missing: {path}")
        part = {"bom-ref": ref, "type": kind, "name": name,
                "properties": [{"name": "dungeoncraft:role", "value": role}] +
                              [{"name": "dungeoncraft:evidence", "value": p} for p in evidence]}
        if ver:
            part["version"] = ver
        if license_value:
            part["licenses"] = [{"expression": license_value}]
        if ref in binary_hashes:
            actuals = []
            for path in (inputs / "Portable").rglob("*"):
                if path.suffix.lower() in (".exe", ".dll"):
                    with path.open("rb") as binary:
                        if digest(binary) == binary_hashes[ref]:
                            actuals.append(path.relative_to(inputs).as_posix())
            require(actuals, "Missing accepted binary: " + ref)
            part["hashes"] = [{"alg": "SHA-256", "content": binary_hashes[ref]}]
            part["properties"] += [{"name": "dungeoncraft:shippedPath", "value": p} for p in sorted(actuals)]
        components.append(part)
        edges.append({"ref": ref, "dependsOn": deps})
    refs = {p["bom-ref"] for p in components}
    require(len(refs) == len(components) and all(set(e["dependsOn"]) <= refs for e in edges),
            "Duplicate or dangling component reference")
    return {"bomFormat": "CycloneDX", "specVersion": "1.6", "version": 1,
            "metadata": {"component": {"type": "application", "bom-ref": "rc3",
                                       "name": "Dungeon Craft release materials", "version": "RC3"}},
            "components": components, "dependencies": [
                {"ref": "rc3", "dependsOn": ["editor", "player", "build", "media", "vendor-source"]}, *edges],
            "compositions": [{"aggregate": "incomplete", "assemblies": ["rc3"]}]}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("repo", "packages", "syft", "validator", "output"):
        parser.add_argument("--" + key, type=Path, required=True)
    parser.add_argument("--inputs", type=Path, help="Existing outer ZIP extractions, one directory per suffix")
    args = parser.parse_args()
    for key, value in vars(args).items():
        if value is not None:
            setattr(args, key, value.resolve())
    args.output.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="dc-sbom-") as work:
        tmp = Path(work)
        inputs = args.inputs or tmp / "inputs"
        release, paths = release_files(args.packages)
        subjects = prepare(args, inputs, paths, release["publicCommit"])
        receipt = run_scans(args, inputs, tmp, release, paths)
        receipt["gitFilesVerified"] = subjects
        binary_names = {"editor": "DungeonCraftEditorOpen.exe", "player": "DungeonCraftOpen.exe", "sdl": "SDL3.dll"}
        binary_hashes = {ref: release["binaries"][name] for ref, name in binary_names.items()}
        dump(args.output / "RC3-reviewed.cdx.json", curated(inputs, binary_hashes))
        for name in ["Git", *paths, "RC3-reviewed"]:
            path = args.output / (name + ".cdx.json")
            ver = json.loads(path.read_bytes())["specVersion"]
            subprocess.run([args.validator, "validate", "--input-file", str(path), "--input-version",
                            "v" + ver.replace(".", "_"), "--fail-on-errors"], check=True)
        receipt["validated"] = ["Git", *paths, "RC3-reviewed"]
        dump(args.output / "scan-receipt.json", receipt)


if __name__ == "__main__":
    main()
