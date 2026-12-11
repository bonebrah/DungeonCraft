# SPDX-FileCopyrightText: 2026 Dungeon Craft continuation contributors
# SPDX-License-Identifier: GPL-2.0-or-later
"""Inspect an i386 PE image using the documented PE file structures."""
import struct


def require(ok, message):
    if not ok:
        raise ValueError(message)


def inspect_pe(data):
    # PE32 x86, RVA addressing, IMAGE_IMPORT_DESCRIPTOR and delay descriptors.
    def get(fmt, offset):
        return struct.unpack_from("<" + fmt, data, offset)[0]
    pe = get("I", 60)
    require(data[pe:pe+4] == b"PE\0\0" and get("H", pe+4) == 0x14c, "Expected i386 PE")
    opt = pe + 24
    require(get("H", opt) == 0x10b, "Expected PE32")
    base = get("I", opt+28)
    start = opt + get("H", pe+20)
    sections = [struct.unpack_from("<IIII", data, start+i*40+8)
                for i in range(get("H", pe+6))]
    def address(rva):
        for vsize, va, rawsize, raw in sections:
            if va <= rva < va + max(vsize, rawsize) and rva-va < rawsize:
                return raw + rva-va
        raise ValueError("Unmapped import RVA " + hex(rva))
    def imports(index, width):
        rva, size = struct.unpack_from("<II", data, opt+96+8*index)
        if not rva:
            return []
        pos = address(rva)
        names = []
        for offset in range(pos, pos+size, width):
            if not any(data[offset:offset+width]):
                return sorted(names)
            if index == 1:
                name = get("I", offset+12)
            else:
                name = get("I", offset+4)
                if not (get("I", offset) & 1):
                    name -= base
            addr = address(name)
            names.append(data[addr:data.index(b"\0", addr)].decode("ascii").lower())
        raise ValueError("Unterminated import table")
    return {"imports": imports(1, 20), "delayImports": imports(13, 32)}
