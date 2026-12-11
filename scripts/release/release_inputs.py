# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Read and authenticate the package set passed to the release verification tools."""
import hashlib
import json
from pathlib import Path

AUDIT = Path(__file__).resolve().parents[1] / "license-audit"
LABELS = ("Player", "Portable", "Public-Source", "Corresponding-Source")
PLAYER = "63b66ec52634b6109b2f4b76301cbb73ffcb14956eed61c584a2bb7b78282355"
SDL = "60ca56ab31709c5f764ca5fe722be09300f1c3f592679826566144b479e581de"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def files(directory):
    receipt = json.loads((directory/"release-artifacts.json").read_bytes())
    require(receipt["candidate"] == "RC3" and receipt["releaseTag"] == "v1.0.0", "Wrong release")
    paths = {label: directory/("DungeonCraft-FOSS-RC3-"+label+".zip") for label in LABELS}
    require(set(receipt["archives"]) == {p.name for p in paths.values()}, "Release inventory")
    for path in paths.values():
        with path.open("rb") as f:
            require(hashlib.file_digest(f, "sha256").hexdigest() == receipt["archives"][path.name], path.name)
    require(receipt["binaries"].get("DungeonCraftOpen.exe") == PLAYER and receipt["binaries"].get("SDL3.dll") == SDL, "Runtime pins")
    return receipt, paths
