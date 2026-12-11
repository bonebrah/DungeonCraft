"""Verify the initial Dungeon Craft release assets against the tagged public source and packaging recipes."""
# SPDX-License-Identifier: GPL-2.0-or-later
import argparse
from contextlib import ExitStack
from hashlib import sha256
import json
from pathlib import Path, PurePosixPath
import subprocess
from zipfile import ZipFile


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(data):
    return sha256(data).hexdigest()


def parse_manifest(data):
    rows = {}
    for line in data.decode("utf-8-sig").splitlines():
        expected, name = line.split("  ", 1)
        require(name not in rows, f"Duplicate checksum: {name}")
        rows[name] = expected
    return rows


def check_zip(z, stamp, manifest):
    hashes = {}
    names = set()
    require(not z.comment, "Unexpected ZIP comment")
    for entry in z.infolist():
        name = entry.filename
        key = name.rstrip("/").casefold()
        parts = PurePosixPath(name).parts
        require(key not in names and not name.startswith("/") and ".." not in parts
                and ":" not in name and "\\" not in name and "." not in name.split("/")
                and "//" not in name, f"Duplicate or unsafe path: {name}")
        names.add(key)
        require(entry.date_time == stamp and not entry.extra and not entry.comment
                and entry.create_system == 0 and entry.internal_attr == 0
                and entry.external_attr == (16 if entry.is_dir() else 32), f"ZIP metadata: {name}")
        if not entry.is_dir():
            hashes[name] = digest(z.read(entry))
    require(manifest in hashes, f"Missing internal checksum manifest: {manifest}")
    require(parse_manifest(z.read(manifest)) == {k: v for k, v in hashes.items() if k != manifest},
            f"Member hashes differ: {z.filename}")
    return hashes


def check_launchers(archive, members, kind, binaries):
    game = "DungeonCraftOpen.exe"
    targets = {f"Play Hollow Crypt {edition}.cmd": (f"Games/{edition}/HollowCrypt.exe", game)
               for edition in ("Classic", "Expanded")}
    if kind == "Portable":
        targets["Open Editor.cmd"] = ("Editor/DungeonCraftEditor.exe", "DungeonCraftEditorOpen.exe")
    root = {name for name in members if "/" not in name}
    require(root == {"README.txt", *targets}, f"Unexpected root files in {kind}: {sorted(root)}")
    require({p for p in members if p.lower().endswith(".cmd")} == set(targets),
            f"Unexpected or missing launcher in {kind}")
    for name, (target, binary) in targets.items():
        cmd = archive.read(name)
        require(b"\r\n" in cmd and b"\n" not in cmd.replace(b"\r\n", b""),
                f"CMD must use Windows line endings: {name}")
        script = cmd.decode("ascii").casefold()
        require("%~dp0" in script and PurePosixPath(target).name.casefold() in script,
                f"Launcher does not reference its package and executable: {name}")
        runtime = str(PurePosixPath(target).with_name("SDL3.dll"))
        require(members.get(target) == binaries[binary] and members.get(runtime) == binaries["SDL3.dll"],
                f"Missing or incorrect executable or runtime beside {name}")


def check(repo, directory):
    record = json.loads((directory / "release-artifacts.json").read_bytes())
    sums = parse_manifest((directory / "SHA256SUMS.txt").read_bytes())
    tag = "v1.0.0"
    require(record["releaseTag"] == tag and record["candidate"] == "RC3"
            and record["packagingRevision"] == "1.0.0", "Unexpected release identity")
    extra = record["additionalAssets"]
    evidence_name, sboms_name = "DungeonCraft-Licensing-Evidence.zip", "DungeonCraft-SBOMs.zip"
    require(set(extra) == {evidence_name, sboms_name, "RELEASE-NOTES.md"}, "Unexpected additional assets")
    declared = {**record["archives"], **extra,
                "release-artifacts.json": digest((directory / "release-artifacts.json").read_bytes())}
    require(sums == declared, "Release checksums disagree with the artifact manifest")
    revision = subprocess.check_output(["git", "-C", repo, "rev-parse", tag + "^{commit}"]).decode().strip()
    require(revision == record["publicCommit"], "Tag and artifact manifest point to different commits")
    timestamp = (2026, 12, 10, 12, 0, 0)
    prefix = "DungeonCraft-FOSS-RC3-"
    kinds = ("Portable", "Player", "Public-Source", "Corresponding-Source")
    require(set(record["archives"]) == {f"{prefix}{k}.zip" for k in kinds}, "Unexpected archive set")
    with ExitStack() as resources:
        zips = {}
        members = {}
        for kind in kinds:
            name = f"{prefix}{kind}.zip"
            path = directory / name
            require(digest(path.read_bytes()) == sums[name], f"Incorrect archive hash: {name}")
            zips[kind] = resources.enter_context(ZipFile(path))
            manifest = ("Documentation/SHA256SUMS.txt" if kind in ("Player", "Portable")
                        else "ARCHIVE-SHA256SUMS.txt")
            members[kind] = check_zip(zips[kind], timestamp, manifest)
            if kind in ("Player", "Portable"):
                check_launchers(zips[kind], members[kind], kind, record["binaries"])

        source = zips["Public-Source"]
        public = dict(members["Public-Source"])
        del public["ARCHIVE-SHA256SUMS.txt"]
        ccs = members["Corresponding-Source"]
        require(public == {n[7:]: h for n, h in ccs.items() if n.startswith("Source/")},
                "Public source snapshots disagree")
        expanded_config = public["demos/HollowCrypt/expanded/config.txt"]
        require(all(members[kind]["Games/Expanded/Data/config.txt"] == expanded_config
                    for kind in ("Portable", "Player"))
                and ccs["Game-Source/Accepted-Editions/Expanded/Data/config.txt"] == expanded_config,
                "Expanded configuration differs between the public source, corresponding source and games")
        entries = subprocess.check_output(["git", "-C", repo, "ls-tree", "-r", "-z", revision])
        names = set()
        from hashlib import new
        algorithm = subprocess.check_output(["git", "-C", repo, "rev-parse", "--show-object-format"]).decode().strip()
        for item in entries.split(b"\0"):
            if not item:
                continue
            head, path = item.split(b"\t", 1)
            mode, kind, oid = head.decode().split()
            name = path.decode()
            names.add(name)
            require(mode in ("100644", "100755") and kind == "blob", f"Unsupported Git entry: {name}")
            data = source.read(name)
            raw = b"blob " + str(len(data)).encode() + b"\0" + data
            require(new(algorithm, raw).hexdigest() == oid, f"Git blob differs: {name}")
        require(names == set(public), "Source ZIP and Git file lists disagree")

        source_sboms = {n for n in public if n.startswith("docs/sbom/") and n.endswith(".cdx.json")}
        require(len(source_sboms) == 3, "Expected the two runtime SBOMs and reviewed component graph")
        source_evidence = {n for n in public if n.startswith(("docs/license-audit/", "docs/foss/", "docs/audit/"))}
        source_evidence |= source_sboms | {"LICENSE", "docs/BUILD.md", "docs/LICENSING-AUDIT.md", "docs/RELEASE-NOTES.md"}
        dep_evidence = {n for n in ccs if n.startswith("Dependency-Source/") and n.endswith((".json", ".md"))}
        expected_evidence = {n: public[n] for n in source_evidence}
        expected_evidence.update({n: ccs[n] for n in dep_evidence})
        for name, expected in [(sboms_name, {n: public[n] for n in source_sboms | {"LICENSE"}}),
                               (evidence_name, expected_evidence)]:
            path = directory / name
            require(digest(path.read_bytes()) == extra[name], f"Incorrect audit archive: {name}")
            with ZipFile(path) as audit:
                actual = check_zip(audit, timestamp, "ARCHIVE-SHA256SUMS.txt")
                del actual["ARCHIVE-SHA256SUMS.txt"]
                require(actual == expected, f"Audit downloads differ from the public tag or corresponding source: {name}")
        notes = (directory / "RELEASE-NOTES.md").read_bytes()
        require(digest(notes) == extra["RELEASE-NOTES.md"] == public["docs/RELEASE-NOTES.md"],
                "Release notes differ from the public tag")


        layouts = json.loads(zips["Corresponding-Source"].read("Packaging/layouts.json"))
        require(sorted(layout["archive"] for layout in layouts) ==
                sorted(f"{prefix}{k}.zip" for k in ("Player", "Portable")), "Missing reconstruction recipe")
        for layout in layouts:
            kind = "Portable" if layout["archive"].endswith("-Portable.zip") else "Player"
            z = zips[kind]
            require(layout["sha256"] == sums[layout["archive"]], "Wrong reconstruction target")
            rows = layout["members"]
            require([r["member"] for r in rows] == z.namelist(), f"Recipe ordering differs: {kind}")
            for r, entry in zip(rows, z.infolist()):
                name = entry.filename
                expected = members[kind].get(name, digest(b""))
                require((tuple(r["date"]), r["method"], r["createSystem"], r["attributes"], r["internal"]) ==
                        (entry.date_time, entry.compress_type, entry.create_system, entry.external_attr, entry.internal_attr),
                        f"Recipe ZIP metadata differs: {name}")
                require(r["sha256"] == expected, f"Recipe content differs: {name}")
                if r["input"] is None:
                    require(entry.is_dir(), f"Recipe omits input: {name}")
                else:
                    family, path = r["input"].split("/", 1)
                    require(family in ("build", "src"), f"Unknown recipe source: {family}")
                    inputs = record["binaries"] if family == "build" else ccs
                    require(inputs[path] == expected, f"Missing or incorrect reconstruction input: {name}")
            for edition in ("Classic", "Expanded"):
                base = f"Games/{edition}/"
                manifest = json.loads(z.read(base + "ExportManifest.json"))
                for row in manifest["files"]:
                    name = base + row["path"]
                    require(members[kind][name] == row["sha256"] and z.getinfo(name).file_size == row["size"],
                            f"Export manifest differs: {name}")
    print(f"Verified six archives, release notes, corresponding sources and both runtime recipes at {revision}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, required=True)
    parser.add_argument("--packages", type=Path, required=True)
    args = parser.parse_args()
    check(args.repo, args.packages)
