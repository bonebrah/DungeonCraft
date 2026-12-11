# SPDX-FileCopyrightText: 2026 Dungeon Craft contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Write compact, portable audit evidence from independent_scans.py output."""
import argparse
from collections import Counter
import gzip
import json
from pathlib import Path
import re

def read(path):
    return json.loads(path.read_text(encoding="utf-8"))
def write(path, data):
    path.write_bytes((json.dumps(data,indent=2,ensure_ascii=True,sort_keys=True)+"\n").encode())
def digest_of(path):
    digest = re.split(r"[/\\]", path.strip())[-1].split("__")[0]
    if not re.fullmatch(r"[0-9a-f]{64}", digest):
        raise ValueError(path)
    return digest

def summarize(work, out, source_label="Git source"):
    out.mkdir(parents=True, exist_ok=True)
    summary = {}
    for phase in ("outer", "nested"):
        dest = work / phase
        catalog = read(dest/"catalog.json")
        coverage = read(dest/"coverage.json")
        scanned = read(dest/"scancode.json")
        sc = {digest_of(f["path"]):f for f in scanned["files"] if f["type"]=="file"}
        encodings = read(dest/"askalono-encodings.json")
        aq = [json.loads(line) for line in (dest/"askalono.jsonl").read_text(encoding="utf-8").splitlines() if line]
        ask = {digest_of(f["path"]):f for f in aq}
        if sc.keys() != catalog.keys() or set(ask) != ({k for k,v in catalog.items() if v["utf8"]} | set(encodings)) or len(aq)!=len(ask):
            raise ValueError("Scanner inventory mismatch in "+phase)
        rows=[]
        by_subject = {}
        slicenses, alicenses, aissues, issues = Counter(), Counter(), Counter(), Counter()
        for key, obj in sorted(catalog.items()):
            found=sc[key]
            expression = found.get("detected_license_expression_spdx") or found.get("detected_license_expression")
            if expression:
                slicenses[expression]+=1
            errors = found.get("scan_errors") or []
            issues.update(" ".join(error.split())[:200] for error in errors)
            matches = []
            for detection in found.get("license_detections",[]):
                for match in detection.get("matches", []):
                    matches.append([match.get("rule_identifier"), match.get("license_expression_spdx"),
                                    match.get("start_line"),match.get("end_line"),match.get("score")])
            q=ask.get(key,{})
            result=q.get("result",{})
            a=result.get("license") or {}
            if a:
                alicenses[a["name"]]+=1
            if "error" in q:
                aissues[q["error"]]+=1
            for path in obj["paths"]:
                scopes = [path.split("/",1)[0]]
                if phase == "outer" and path.startswith("Corresponding-Source/Source/"):
                    scopes.append(source_label)
                for name in scopes:
                    totals = by_subject.setdefault(name, Counter())
                    totals["occurrences"] += 1
                    totals["scancode_with_license_expression"] += bool(expression)
                    totals["askalono_text_inputs"] += bool(q)
                    totals["askalono_with_template"] += bool(a)
            rows.append(dict(sha256=key, paths=obj["paths"], size=obj["size"], scancode=expression,
                             matches=matches, scan_errors=errors, holders=[h["holder"] for h in found.get("holders",[])],
                             askalono=a.get("name"), askalono_aliases=a.get("aliases",[]),
                             askalono_view_encoding=encodings.get(key), askalono_score=result.get("score"), askalono_status=("identified" if a else q.get("error", "outside UTF-8 text scope"))))
        summary[phase]=dict(coverage=coverage,by_subject=by_subject,scancode_version=scanned["headers"][0].get("tool_version"),unique_payloads=len(catalog),
                            scancode_files=len(sc),scancode_expressions=slicenses,scancode_errors=issues,
                            scancode_unclassified=len(sc)-sum(slicenses.values()),askalono_files=len(ask),askalono_transcoded_views=Counter(encodings.values()),askalono_expressions=alicenses,askalono_issues=aissues)
        with (out/(phase+"-scanner-ledger.jsonl.gz")).open("wb") as f:
            with gzip.GzipFile(fileobj=f,filename="",mtime=0,mode="wb") as z:
                for row in rows:
                    z.write((json.dumps(row,ensure_ascii=True,separators=(",",":"))+"\n").encode())
    write(out/"independent-scans.json", summary)
if __name__=="__main__":
    cli=argparse.ArgumentParser(description=__doc__)
    cli.add_argument("work",type=Path); cli.add_argument("output",type=Path)
    args=cli.parse_args()
    summarize(args.work,args.output)
