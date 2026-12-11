# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Verify the reviewed x86 SDL runtime, its source/ABI and its complete build evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tarfile
import zipfile

from pe_info import inspect_pe

RELEASE = "60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de"
VENDOR = "7edca2cb5de04f788dff650791f28d2f47c3e9dd55a8eaf847254a0a3dbbb13c"
SELECTED = "bf0f862bc5b00287b6a8c13bab27c5e7cd35c0cea0adecf31c1eba9e63c22b90"
ARCHIVE = "SDL3-3.4.22-Windows-source.tar.gz"
FORBIDDEN = re.compile(r"(?<![a-z])(cbrt[lf]?|coshl|erfl|hypotl|lgamma[lf]?|sinhl|tanhl|tgamma[lf]?|cephes_mconf)\.(?:c|h|o|obj)\b", re.I)


def check(condition, reason):
    if not condition:
        raise ValueError(reason)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def parse_exports(tool, path):
    text = subprocess.check_output([tool, "--coff-exports", path]).decode()
    items = re.findall(r"Ordinal: (\d+)\s+Name: (\S+)", text)
    check(bool(items), "DLL missing named exports")
    return {name: int(ordinal) for ordinal, name in items}


def record(args):
    work, tools = args.build.resolve(), args.tools.resolve()
    project = Path(__file__).resolve().parents[2]
    roots = {"$SDL": work / "source-bf0f862bc5b0/SDL3-3.4.22",
             "$BUILD": work / "build", "$TOOLS": tools, "$PROJECT": project}
    log_paths = {"configure.log": work / "trace/configure.log", "compile-link.log": work / "trace/build.log",
                 "compiler-dependencies.txt": work / "trace/compiler-dependencies.txt",
                 "compile_commands.json": work / "build/compile_commands.json", "SDL3.map": work / "build/SDL3.map"}
    root_pairs = sorted(roots.items(), key=lambda t: len(str(t[1])), reverse=True)

    def normalize(text):
        for token, root in root_pairs:
            for name in (root.as_posix(), str(root).replace("\\", "\\\\"), str(root)):
                text = re.sub(re.escape(name), lambda _: token, text, flags=re.I)
        check(not re.search(r"(?i)[a-z]:[/\\]+Users[/\\]|/home/|/Users/", text), "Unmapped personal build path")
        return text.replace("\r\n", "\n")

    logs = {n: normalize(p.read_text(encoding="utf-8-sig")) for n, p in log_paths.items()}
    deps = sorted({line.strip().replace("\\", "/") for line in logs["compiler-dependencies.txt"].splitlines()
                   if line.startswith("    ")})
    archive = args.archive.resolve()
    check(sha(archive.read_bytes()) == SELECTED, "Unexpected SDL source tarball")
    with tarfile.open(archive) as t:
        files = {m.name.split("/", 1)[1]: sha(t.extractfile(m).read()) for m in t if m.isfile()}
    for name in deps:
        if name.startswith("$SDL/"):
            rel = name[5:]
            check(files.get(rel) == sha((roots["$SDL"]/rel).read_bytes()), "Source dependency differs: " + rel)
        else:
            check(name.startswith(("$TOOLS/llvm/", "$BUILD/")) or name.startswith("CMakeFiles/"), name)
    compiled = json.loads(logs["compile_commands.json"])
    for obj in compiled:
        name = obj["file"].replace("\\", "/")
        if name.startswith("$SDL/"):
            rel = name[5:]
            check(files.get(rel) == sha((roots["$SDL"]/rel).read_bytes()), "Translation unit differs: " + rel)
        else:
            check(name.startswith("$BUILD/"), "Unexpected translation unit: " + name)
    link = logs["compile-link.log"]
    check("lld-link -lldmingw" in link and "-out:SDL3.dll" in link and "--verbose" in link,
          "Supply the full link log from a build that actually linked the DLL")
    members = sorted(set(re.findall(r"^ld\.lld: Loaded ([^(\s]+)\(([^)]+)\) for ", link, flags=re.M)))
    check(members and not FORBIDDEN.search("\n".join(deps) + "\n" + link + "\n" + logs["SDL3.map"]),
          "Missing linker inputs or disputed implementation in trace")
    startup = sorted(set(re.findall(r"^ld\.lld: Reading .*?/([^/()\r\n]+\.o)$", link, re.M)))
    named = sorted(set(re.findall(r"^ld\.lld: Reading (?:.*/)?([^/()\r\n]+\.a)$", link, re.M)))
    binary = work / "build/SDL3.dll"
    old = tools / "sdl/SDL3-3.4.22/i686-w64-mingw32/bin/SDL3.dll"
    check(sha(binary.read_bytes()) == RELEASE and sha(old.read_bytes()) == VENDOR, "Unexpected DLL hash")
    readobj = tools / "llvm/llvm-mingw-20261202-ucrt-x86_64/bin/llvm-readobj.exe"
    exp = parse_exports(readobj, binary)
    check(exp == parse_exports(readobj, old), "Vendor and rebuilt DLL export tables differ")
    member_list = {}
    for lib, member in members:
        member_list.setdefault(lib, []).append(member)
    receipt = {"sha256": RELEASE, "comparisonVendorSHA256": VENDOR, "selectedSourceSHA256": SELECTED,
               "sdlSourceAndHeaderInputsVerifiedBySHA256": sum(p.startswith("$SDL/") for p in deps),
               "compiledCommands": len(compiled), "issuedCompilerDependencies": len(deps),
               "allNamedExportsAndOrdinalsMatched": len(exp),
               "exportTableSHA256": sha(json.dumps(exp, sort_keys=True).encode()),
               "pe": inspect_pe(binary.read_bytes()), "startupObjects": startup,
               "archivesRead": named, "loadedArchiveMembers": member_list, "runtimeMemberCount": len(members),
               "disputedInputMatchesInDependencyLinkAndMap": 0,
               "normalizedEvidenceSHA256": {n: sha(text.encode()) for n,text in logs.items()}}
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(receipt, indent=2) + "\n", encoding="utf-8")
    args.evidence.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.evidence, "w") as z:
        for n, text in sorted(logs.items()):
            z.writestr(zipfile.ZipInfo(n), text.encode(), compress_type=zipfile.ZIP_DEFLATED)


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    for arg in ("build", "tools", "archive", "output", "evidence"):
        p.add_argument(arg, type=Path)
    record(p.parse_args())
