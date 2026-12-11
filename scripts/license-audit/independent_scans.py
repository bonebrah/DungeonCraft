# SPDX-FileCopyrightText: 2026 Dungeon Craft contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Prepare deduplicated licensing inputs and execute two independent read-only scanners.

Input: four extracted, verified package trees named Public-Source, Portable, Player
and Corresponding-Source. Keep the working directory outside all four trees.
Archive member names are evidence only and are never used as extraction targets.
"""
import argparse
import collections
import gzip
import hashlib
import io
import json
import lzma
import os
from pathlib import Path
import re
import subprocess
import tarfile
import zipfile

OUTER = ("Public-Source", "Portable", "Player", "Corresponding-Source")
ARCHIVE = (".zip", ".tar", ".tgz", ".tar.gz", ".tar.xz", ".tar.bz2", ".gz", ".xz")
NOTICE = re.compile(r"(?:copying|licen[cs]e|copyright|exception|disclaimer|attribution|legal|permission|patents|notice|authors|credits|readme|contribut)", re.I)
RESTRICT = re.compile(rb"(?:non[- ]commercial use|noncommercial use|may not be used commercially|not for commercial (?:use|purposes)|non[- ]?military use|all commercial uses? (?:are|is) prohibited|commons clause|server side public license|business source license|source available license|do not distribute|not for redistribution)", re.I)
CODE = {".c",".h",".cpp",".hpp",".cxx",".cc",".s",".inc",".inl",".rc",".def",".py",".cmake",".sh"}
MAX_FILE = 512 * 1024 * 1024
LIMIT = 12 * 1024**3

def save(path, data):
    path.write_text(json.dumps(data, ensure_ascii=True, sort_keys=True, indent=1)+"\n", encoding="utf-8")

def eligible(path, data):
    name = path.rsplit("/", 1)[-1]
    if NOTICE.search(name):
        return "notice/readme name"
    if b"\0" not in data[:8192] and RESTRICT.search(data):
        return "restriction phrase"
    path = path.lower()
    archive, inner = path.split("!", 1)
    if archive.endswith("mingw-i686-linked-source.tar.gz"):
        return "positively selected Windows runtime source and build inputs"
    if archive.endswith("denzi_gui_tileset.zip"):
        return "game artwork archive"
    if Path(name.lower()).suffix not in CODE:
        return None
    if any(s in inner for s in ("/test/", "/tests/", "/testsuite/", "/examples/", "/benchmarks/")):
        return None
    if any(s in archive for s in ("libpng-", "zlib-", "llvm-mingw-")):
        return "library or build recipe"
    if ("sdl3-" in archive and "/src/" in inner) or any(s in inner for s in ("/compiler-rt/lib/builtins/", "/libcxx/src/", "/libcxxabi/src/", "/libunwind/src/", "/mingw-w64-crt/crt/", "/mingw-w64-crt/misc/", "/libgcc/config/i386/", "/libgcc/unwind", "/libgcc/emutls")):
        return "runtime implementation"
    return None

def prepare(args):
    root = args.inputs.resolve()
    work = args.work.resolve()
    if work == root or root in work.parents or work in root.parents:
        raise ValueError("Use separate scanner inputs and outputs")
    dest = work / args.pass_name
    dest.mkdir(parents=True, exist_ok=False)
    units = dest / "units"
    units.mkdir()
    catalog = {}
    counters = collections.Counter()
    selected = collections.Counter()
    unreadable = []
    links = []
    origins = collections.Counter()
    selected_origins = collections.Counter()
    def add(path, data, reason):
        digest = hashlib.sha256(data).hexdigest()
        if digest not in catalog:
            basename = re.sub(r"[^A-Za-z0-9_.-]", "_", path.split("!")[-1].split("/")[-1])[-45:] or "unnamed"
            unit_name = digest + "__" + basename
            (units / unit_name).write_bytes(data)
            try:
                data.decode("utf-8")
                text = b"\0" not in data[:8192]
            except UnicodeDecodeError:
                text = False
            catalog[digest] = dict(file=unit_name, utf8=text, size=len(data), paths=[])
        catalog[digest]["paths"].append(path)
        selected[reason] += 1
        selected_origins[path.split("!")[0].split("/")[-1] if "!" in path else path.split("/")[0]] += 1
    def visit(path, data, depth):
        try:
            unpack(path, data, depth)
        except (tarfile.ReadError, zipfile.BadZipFile, gzip.BadGzipFile, lzma.LZMAError, EOFError) as error:
            if not depth:
                raise RuntimeError("Failed to read distributed container: "+path) from error
            unreadable.append([path, type(error).__name__, str(error)])
            add(path, data, "opaque nested input")

    def unpack(path, data, depth):
        if depth > 6 or len(data) > MAX_FILE:
            raise ValueError("Archive safety limit: " + path)
        counters["expanded_bytes"] += len(data)
        if counters["expanded_bytes"] > LIMIT:
            raise ValueError("Archive expansion budget exceeded")
        if depth:
            counters["regular_nested_members"] += 1
            origins[path.split("!")[0].split("/")[-1]] += 1
        low = path.lower()
        if depth and low.endswith(ARCHIVE) and "/testdata/" in low:
            # Vendor archive-reader tests include intentionally corrupt archives and a 16 GiB sparse member.
            unreadable.append([path, "upstream test fixture", "opaque; safety limit"])
            add(path, data, "opaque nested input")
            return
        if low.endswith(ARCHIVE):
            counters["containers"] += 1
            if low.endswith(".zip"):
                with zipfile.ZipFile(io.BytesIO(data)) as z:
                    for m in z.infolist():
                        if not m.is_dir():
                            if m.file_size > MAX_FILE:
                                raise ValueError(m.filename)
                            visit(path+"!/"+m.filename, z.read(m), depth+1)
            elif low.endswith((".tar", ".tgz", ".tar.gz", ".tar.xz", ".tar.bz2")):
                with tarfile.open(fileobj=io.BytesIO(data), mode="r:*") as t:
                    for m in t:
                        if m.isreg():
                            if m.size > MAX_FILE:
                                raise ValueError(m.name)
                            visit(path+"!/"+m.name, t.extractfile(m).read(), depth+1)
                        elif not m.isdir():
                            links.append([path+"!/"+m.name, m.linkname])
            else:
                # Some source records are plain compressed diffs, rather than tar containers.
                opener = gzip.open if low.endswith(".gz") else lzma.open
                with opener(io.BytesIO(data)) as f:
                    payload = f.read(MAX_FILE+1)
                visit(path+"!/"+path.rsplit("/",1)[-1].rsplit(".",1)[0], payload, depth+1)
        else:
            reason = eligible(path, data)
            if reason:
                add(path, data, reason)
    for area in OUTER:
        if not (root / area).is_dir():
            raise ValueError(area)
        for p in sorted((root/area).rglob("*")):
            if not p.is_file():
                continue
            path = p.relative_to(root).as_posix()
            if args.pass_name == "outer":
                counters["outer_paths"] += 1
                if not p.name.lower().endswith(ARCHIVE):
                    add(path, p.read_bytes(), "outer payload")
                else:
                    counters["deferred_containers"] += 1
            elif p.name.lower().endswith(ARCHIVE):
                visit(path, p.read_bytes(), 0)
    save(dest/"catalog.json",catalog)
    save(dest/"coverage.json",dict(counts=dict(counters),selected=dict(selected),origins=dict(origins),
                                  selected_origins=dict(selected_origins),nonregular=links,unreadable=unreadable))
    print(args.pass_name, len(catalog), dict(counters), flush=True)

def run(args):
    dest = args.work.resolve() / args.pass_name
    catalog = json.loads((dest/"catalog.json").read_text(encoding="utf-8"))
    units = dest/"units"
    if args.engine == "askalono":
        views = dest / "askalono-text-views"
        encodings = {}
        paths = []
        for key, record in catalog.items():
            raw = units / record["file"]
            if record["utf8"]:
                paths.append(str(raw))
                continue
            data = raw.read_bytes()
            name = record["file"].split("__", 1)[1]
            label = None
            if data.startswith((b"\xff\xfe", b"\xfe\xff")):
                label = "utf-16"
            elif (raw.suffix.lower() in CODE | {".txt",".md",".rst",".cmd",".tsv"} or NOTICE.search(name)) and b"\0" not in data and all(b >= 32 or b in (9,10,12,13) for b in data[:8192]):
                label = "windows-1252"
            if label:
                try:
                    converted = data.decode(label)
                except UnicodeDecodeError:
                    if label != "windows-1252":
                        continue
                    label = "iso-8859-1"
                    converted = data.decode(label)
                views.mkdir(exist_ok=True)
                view = views / record["file"]
                view.write_bytes(converted.encode("utf-8"))
                paths.append(str(view))
                encodings[key] = label
        save(dest/"askalono-encodings.json", encodings)
        with (dest/"askalono.jsonl").open("wb") as out, (dest/"askalono.log").open("wb") as err:
            result=subprocess.run([args.tool,"--format","json","identify","--batch"],input=("\n".join(paths)+"\n").encode(),stdout=out,stderr=err)
    else:
        with (dest/"scancode.log").open("wb") as log:
            result=subprocess.run([args.tool,"--license","--copyright","--processes",str(args.jobs),"--timeout","240","--json",str(dest/"scancode.json"),str(units)], stdout=log,stderr=subprocess.STDOUT)
    print(args.pass_name, args.engine, "exit",result.returncode, flush=True)
    raise SystemExit(result.returncode)

if __name__ == "__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("action", choices=["prepare","scan"])
    cli.add_argument("pass_name", choices=["outer","nested"])
    cli.add_argument("work", type=Path)
    cli.add_argument("--inputs", type=Path)
    cli.add_argument("--engine", choices=["askalono","scancode"])
    cli.add_argument("--tool")
    cli.add_argument("--jobs", type=int, default=4)
    args=cli.parse_args()
    (prepare if args.action=="prepare" else run)(args)
