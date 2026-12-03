#!/usr/bin/env python3
"""Checks a built .qmod before you install it. Usage: python3 scripts/check_qmod.py CustomHitSounds.qmod"""
import json, sys, zipfile
from pathlib import Path
root = Path(__file__).resolve().parent.parent
bad = []
with zipfile.ZipFile(sys.argv[1]) as z:
    names = set(z.namelist())
    mod = json.loads(z.read("mod.json"))
    if mod.get("packageVersion") != "1.45.3_30054": bad.append("wrong game version: " + str(mod.get("packageVersion")))
    if mod.get("modloader") != "Scotland2": bad.append("wrong mod loader")
    libs = mod.get("modFiles", []) + mod.get("lateModFiles", [])
    if "libCustomHitSounds.so" not in libs: bad.append("mod library not listed")
    for lib in libs + mod.get("libraryFiles", []):
        if lib not in names: bad.append("missing " + lib); continue
        head = z.read(lib)[:20]
        if head[:4] != b"\x7fELF" or head[18:20] != b"\xb7\x00": bad.append(lib + " is not an arm64 library")
    copies = mod.get("fileCopies", [])
    if len(copies) != 8: bad.append("expected 8 sounds")
    for c in copies:
        if c["name"] not in names or z.read(c["name"]) != (root / "sounds" / c["name"]).read_bytes():
            bad.append("sound missing or different: " + c["name"])
    deps = {d["id"] for d in mod.get("dependencies", [])}
    if "bsml" not in deps: bad.append("BSML dependency missing (has: %s)" % ", ".join(sorted(deps)))
print("\n".join("FAIL " + b for b in bad) or "PASS package layout looks right (this does not test it in game)")
sys.exit(1 if bad else 0)
