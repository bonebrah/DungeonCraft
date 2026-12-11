# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Scan every LLVM shared libc input from the sealed corresponding-source ZIP.

Usage:
  python verify_libc_headers.py CORRESPONDING.zip scancode.exe askalono.exe results.json
  Set SCANCODE_CACHE to an existing scanner cache to reuse its rule index.
"""
import argparse
from collections import Counter
import hashlib
import io
import json
from pathlib import Path
import re
import subprocess
import tarfile
import tempfile
from time import monotonic
import zipfile


def checksum(data):
    return hashlib.sha256(data).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("package","scancode","askalono","output"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    versions={name:subprocess.check_output([getattr(args,name),"--version"],text=True).strip()
              for name in ("scancode","askalono")}
    name="Dependency-Source/llvm-23.1.7-libc-shared-headers.tar.gz"
    elapsed={}
    with zipfile.ZipFile(args.package) as z:
        data=z.read(name)
    records={}
    with tempfile.TemporaryDirectory(prefix="dc-llvm-terms-") as tmp:
        root=Path(tmp).resolve()
        units=root/"inputs"
        units.mkdir()
        with tarfile.open(fileobj=io.BytesIO(data)) as t:
            for m in t:
                if not m.isfile():
                    raise ValueError(m.name)
                raw=t.extractfile(m).read()
                fname=checksum(raw)+"__"+Path(m.name).name
                if fname in records:raise ValueError("unexpected duplicate input")
                # REUSE-IgnoreStart
                spdx=re.findall(r"^.*?SPDX-License-Identifier:\s*(.*?)\s*$",raw.decode(),re.M)
                # REUSE-IgnoreEnd
                records[fname]={"path":m.name,"sha256":checksum(raw),"declaredSPDX":spdx}
                (units/fname).write_bytes(raw)
        start=monotonic()
        subprocess.run([args.scancode,"--license","--copyright","--processes","2","--timeout","240","--json",root/"scan.json",units],
                       check=True,stdout=subprocess.DEVNULL)
        elapsed["scancode"]=round(monotonic()-start,2)
        first=json.loads((root/"scan.json").read_bytes())
        found=set()
        for f in first["files"]:
            if f["type"]!="file":continue
            key=Path(f["path"]).name
            if key in found:raise ValueError(key)
            found.add(key)
            rec=records[key]
            rec["scanCode"]=f.get("detected_license_expression_spdx")
            rec["scanErrors"]=f.get("scan_errors")
            rec["rules"]=[[m.get("rule_identifier"),m.get("start_line"),m.get("end_line")]
                for det in f.get("license_detections",[]) for m in det.get("matches",[])]
        if found!=set(records):raise ValueError("ScanCode inventory mismatch")
        start=monotonic()
        batch="\n".join(str(units/k) for k in records)+"\n"
        second=subprocess.check_output([args.askalono,"--format","json","identify","--batch"],input=batch.encode())
        elapsed["askalono"]=round(monotonic()-start,2)
        found.clear()
        for line in second.splitlines():
            entry=json.loads(line)
            key=Path(entry["path"].strip()).name
            if key in found:raise ValueError(key)
            found.add(key)
            result=entry.get("result",{})
            records[key]["askalono"]=(result.get("license") or {}).get("name")
            records[key]["askalonoScore"]=result.get("score")
            records[key]["askalonoStatus"]=entry.get("error") or "identified"
        if found!=set(records):raise ValueError("askalono inventory mismatch")
    rows=sorted(records.values(),key=lambda x:x["path"])
    counts={}
    for k in ("scanCode","askalono","askalonoStatus"):
        counts[k]=dict(Counter(str(r[k]) for r in rows))
    output={"packageSHA256":checksum(args.package.read_bytes()),"input":name,"inputSHA256":checksum(data),
            "tools":versions,"seconds":elapsed,"counts":counts,"files":rows}
    args.output.write_text(json.dumps(output,indent=2)+"\n",encoding="utf-8")
    if any(r["scanErrors"] for r in rows):raise RuntimeError("unresolved ScanCode file errors")
    print(json.dumps(counts))


if __name__=="__main__":
    main()
