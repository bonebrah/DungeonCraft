# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Measure the LGPL-bearing MinGW headers present in a sealed corresponding-source archive."""
import argparse
import hashlib
import io
import json
from pathlib import Path
import re
import tarfile
import zipfile


def digest(data):
    return hashlib.sha256(data).hexdigest()


def inspect(path, output):
    rows=[]
    with zipfile.ZipFile(path) as package:
        license_bytes=package.read("Dependency-Source/LGPL-2.1-or-later.txt")
        objects=json.loads(package.read("Dependency-Source/runtime-rebuild.json"))["objects"]
        receipt=json.loads(package.read("Dependency-Source/target-runtime-closure.json"))
        installed={h["path"]:h["sha256"] for h in receipt["installedHeaders"]}
        source=package.read("Dependency-Source/mingw-i686-linked-source.tar.gz")
    native_grants=[]
    with tarfile.open(fileobj=io.BytesIO(source)) as tree:
        for entry in tree:
            if not entry.isfile() or "/configured-headers/" not in entry.name:
                continue
            name=entry.name.split("/configured-headers/",1)[1]
            header=tree.extractfile(entry).read()
            if installed[name] != digest(header):
                raise ValueError(name)
            content=header.decode("latin1")
            prefix=" ".join(re.sub(r"/\*|\*/|\*|//"," ",content[:17000]).lower().split())
            if "lesser general public license" not in prefix:
                continue
            lines=content.splitlines()
            inline=[n for n,line in enumerate(lines,1) if re.search(
                r"\b(static|inline|__inline|__forceinline|FORCEINLINE|FORCE_INLINE|FORCEINLINEAPI|__CRT_INLINE)\b",line)]
            longest=0
            start=0
            current=0
            for n,line in enumerate(lines,1):
                if current:
                    current+=1
                elif re.match(r"^\s*#\s*define\b",line):
                    current=1
                if line.rstrip().endswith(chr(92)):
                    continue
                if current>longest:
                    longest=current
                    start=n-current+1
                current=0
            rows.append({"header":name,"sha256":digest(header),"lines":len(lines),
                         "inlineOrStaticTokenLines":inline,"longestMacroLines":longest,"macroStartLine":start})
        for obj in objects:
            data=tree.extractfile("mingw-i686/"+obj["path"]).read()
            prefix=b" ".join(re.sub(rb"/\*|\*/|\*|//", b" ",data).lower().split())
            if re.search(rb"gnu (?:lesser|library) general public license",prefix):
                native_grants.append(obj["path"])
    result={"correspondingSourceSHA256":digest(path.read_bytes()),"licenseFile":"Dependency-Source/LGPL-2.1-or-later.txt",
            "licenseBytes":len(license_bytes),"licenseSHA256":digest(license_bytes),
            "expectedCanonicalSHA256":"5749785c8bdefafcb5d798270ed0a967036fe2ca63dcedade1627565dfef81d2",
            "sourceArchiveSHA256":digest(source),"nativeObjectsInspected":len(objects),
            "nativeSourceBearingLesserOrLibraryGPL":native_grants,"configuredHeadersWithLesserGPL":rows}
    output.write_text(json.dumps(result,indent=2)+"\n",encoding="utf-8")
    if result["licenseSHA256"]!=result["expectedCanonicalSHA256"]:
        raise ValueError("LGPL source attachment hash mismatch")


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("package",type=Path)
    p.add_argument("output",type=Path)
    args=p.parse_args()
    inspect(args.package,args.output)
