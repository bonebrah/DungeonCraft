# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Run the pinned offline license detectors on sealed RC3 inputs. Use a short fresh scratch path."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import zipfile

from release_inputs import AUDIT, files
sys.path.insert(0,str(AUDIT))
from summarize_scans import summarize


def run(a):
    release, paths = files(a.packages)
    a.scratch.mkdir(parents=True,exist_ok=False)
    a.output.mkdir(parents=True,exist_ok=True)
    inputs = a.scratch/"inputs"
    raw = a.scratch/"raw"
    env = os.environ.copy()
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    for key in ("SCANCODE_TEMP","SCANCODE_CACHE"):
        d=a.scratch/key
        d.mkdir()
        env[key]=str(d)
    tools = {}
    for name, exe in (("scancode",a.scancode),("askalono",a.askalono)):
        version=subprocess.check_output([exe,"--version"],encoding="utf8",env=env).strip()
        if ("33.0.0" if name=="scancode" else "0.5.0") not in version:
            raise ValueError(version)
        tools[name]=version
    for k,p in paths.items():
        with zipfile.ZipFile(p) as z:
            z.extractall(inputs/k)
    script = AUDIT/"independent_scans.py"
    for phase in ("nested","outer"):
        subprocess.run([sys.executable,"-B",str(script),"prepare",phase,str(raw),"--inputs",str(inputs)],env=env,check=True)
        for engine,exe in (("askalono",a.askalono),("scancode",a.scancode)):
            subprocess.run([sys.executable,"-B",str(script),"scan",phase,str(raw),"--engine",engine,
                            "--tool",str(exe),"--jobs",str(a.jobs)],env=env,check=True)
    summarize(raw,a.output,"Git root "+release["publicCommit"])
    result = json.loads((a.output/"independent-scans.json").read_bytes())
    for phase in ("outer","nested"):
        if result[phase]["scancode_errors"]:
            raise ValueError("Unresolved file scan errors in "+phase)
    (a.output/"scanner-subjects.json").write_bytes((json.dumps({"release":release,"tools":tools},indent=2)+"\n").encode())


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("packages","scratch","output","scancode","askalono"):
        p.add_argument("--"+name,type=Path,required=True)
    p.add_argument("--jobs",type=int,default=4)
    a=p.parse_args()
    for k in ("packages","scratch","output","scancode","askalono"):
        setattr(a,k,getattr(a,k).resolve())
    run(a)
