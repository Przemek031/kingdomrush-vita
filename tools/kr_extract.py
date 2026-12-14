#!/usr/bin/env python3
"""Kingdom Rush (PS Vita port) - game data extractor.

Takes YOUR OWN copy of the Android game (Kingdom Rush 6.4.18 by Ironhide
Games) and lays its files out the way the Vita port expects them.

Usage:
    python kr_extract.py <file> [<file> ...] [-o OUTPUT_DIR]

<file> can be:
  * the .xapk bundle (one file with all parts inside), or
  * the split .apk files: kr1_gc32.apk and kr1_assets.apk
    (the other parts, e.g. the base apk or config.*.apk, are not needed).

Result: a folder  KingdomRush/game/lovegame/  (inside OUTPUT_DIR, default:
the current folder). Copy the whole "KingdomRush" folder to ux0:data/ on
the Vita, so that ux0:data/KingdomRush/game/lovegame/main.lua exists.

Needs only Python 3.6+ (no extra packages).
"""
import argparse
import io
import json
import os
import sys
import zipfile

EXPECTED_VERSION = "6.4.18"

# path inside an apk  ->  path inside lovegame/
MAPPING = [
    ("assets/gc32/", ""),                      # game scripts (32-bit LuaJIT)
    ("assets/kr1-phone/", "_assets/kr1-phone/"),
    ("assets/all-phone/", "_assets/all-phone/"),
]


def safe_rel(path):
    parts = [p for p in path.split("/") if p not in ("", ".")]
    if any(p == ".." for p in parts) or ":" in path or path.startswith("/"):
        return None
    return "/".join(parts)


def iter_apks(path):
    """Yield (name, ZipFile) for every apk found in path (apk or xapk)."""
    z = zipfile.ZipFile(path)
    names = z.namelist()
    inner = [n for n in names if n.lower().endswith(".apk")]
    if inner:  # xapk / apks bundle
        if "manifest.json" in names:
            try:
                m = json.loads(z.read("manifest.json").decode("utf-8"))
                ver = m.get("version_name")
                if ver and ver != EXPECTED_VERSION:
                    print("WARNING: this bundle is version %s, the port was made for %s."
                          % (ver, EXPECTED_VERSION))
            except Exception:
                pass
        for n in inner:
            yield n, zipfile.ZipFile(io.BytesIO(z.read(n)))
    else:
        yield os.path.basename(path), z


def main():
    ap = argparse.ArgumentParser(description="Extract Kingdom Rush data for the PS Vita port.")
    ap.add_argument("files", nargs="+", help=".xapk, or kr1_gc32.apk + kr1_assets.apk")
    ap.add_argument("-o", "--output", default=".", help="where to create the KingdomRush folder")
    args = ap.parse_args()

    out_root = os.path.join(args.output, "KingdomRush", "game", "lovegame")
    counts = {src: 0 for src, _ in MAPPING}
    saw_gc64 = False

    for f in args.files:
        if not os.path.isfile(f):
            sys.exit("File not found: %s" % f)
        for apk_name, apk in iter_apks(f):
            for info in apk.infolist():
                name = info.filename
                if name.endswith("/"):
                    continue
                if name.startswith("assets/gc64/"):
                    saw_gc64 = True
                for src, dst in MAPPING:
                    if not name.startswith(src):
                        continue
                    rel = safe_rel(dst + name[len(src):])
                    if rel is None:
                        print("skipping suspicious path: %s" % name)
                        break
                    target = os.path.join(out_root, *rel.split("/"))
                    os.makedirs(os.path.dirname(target), exist_ok=True)
                    with apk.open(info) as s, open(target, "wb") as d:
                        while True:
                            chunk = s.read(1 << 20)
                            if not chunk:
                                break
                            d.write(chunk)
                    counts[src] += 1
                    break
            print("read %s" % apk_name)

    print("files: scripts %d, kr1-phone %d, all-phone %d"
          % (counts["assets/gc32/"], counts["assets/kr1-phone/"], counts["assets/all-phone/"]))

    problems = []
    if counts["assets/gc32/"] == 0:
        problems.append("game scripts (assets/gc32, in kr1_gc32.apk) not found"
                        + (" - only the 64-bit version was found, the Vita needs gc32" if saw_gc64 else ""))
    if counts["assets/kr1-phone/"] == 0 or counts["assets/all-phone/"] == 0:
        problems.append("game graphics/sounds (assets/kr1-phone + all-phone, in kr1_assets.apk) not found")
    if not os.path.isfile(os.path.join(out_root, "main.lua")):
        problems.append("main.lua missing")
    if problems:
        print("\nNOT COMPLETE:")
        for p in problems:
            print("  - " + p)
        sys.exit(1)

    print("\nDone. Copy the folder\n  %s\nto ux0:data/ on your Vita (so you get ux0:data/KingdomRush/game/lovegame/main.lua)."
          % os.path.abspath(os.path.join(args.output, "KingdomRush")))


if __name__ == "__main__":
    main()
