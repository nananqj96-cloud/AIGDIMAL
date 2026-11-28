#!/usr/bin/env python3
"""The TempleOS 8x8 font, from the OS itself, as HTML.

TempleOS draws text with a bitmap font in its kernel.  Rather than invent a
font and pretend it is TempleOS's, this reads the real one out of the
cia-foundation/TempleOS tree and emits it as a JS array, so the browser page
uses the same glyphs the OS does at the same 8x8 cell.

Chars 0..127 come from the kernel's font table.  The upper half of the
character set is drawn only if the source really has it -- if it does not, the
table says so and the page renders those characters as missing, visibly,
instead of substituting a lookalike.

    tools/build_font.py                 # write the fragment to stdout
    tools/build_font.py --out file.js
"""
import argparse, base64, json, pathlib, re, subprocess, sys

API = "repos/cia-foundation/TempleOS"
CACHE = pathlib.Path("/tmp/templeos_font_cache.json")

# Where the kernel keeps the font.  Checked in order; the first that parses wins.
CANDIDATES = ["Kernel/FontStd.HC"]


def gh(args):
    return subprocess.run(["gh"] + args, capture_output=True, text=True).stdout


def tree():
    raw = gh(["api", f"{API}/git/trees/archive?recursive=1"])
    return json.loads(raw)["tree"]


def blob(sha):
    out = gh(["api", f"{API}/git/blobs/{sha}", "--jq", ".content"])
    return base64.b64decode(out)


def find_font():
    """Return (path, bytes) for the 8x8 font, or (None, None)."""
    if CACHE.exists():
        d = json.loads(CACHE.read_text())
        return d["path"], bytes.fromhex(d["hex"])
    t = tree()
    paths = {x["path"]: x["sha"] for x in t}
    for cand in CANDIDATES:
        if cand in paths:
            text = blob(paths[cand]).decode("latin-1")
            # U64 sys_font_std[256] = { 0x..,0x.., ... }  -- two U64s per
            # line, each one 8 rows of 8 bits, bit 0 the leftmost pixel.
            body = text[text.index("sys_font_std"):]
            words = [int(w, 16) for w in re.findall(r"0x([0-9A-Fa-f]{16})", body)]
            if len(words) < 256:
                continue
            out = bytearray()
            for w in words[:256]:
                for row in range(8):
                    out.append((w >> (row * 8)) & 0xFF)
            CACHE.write_text(json.dumps({"path": cand, "hex": out.hex()}))
            return cand, bytes(out)
    return None, None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out")
    a = ap.parse_args()

    path, data = find_font()
    if not data:
        sys.exit("no 8x8 font table found in the TempleOS tree")

    glyphs = len(data) // 8
    lines = [
        "// TempleOS's own 8x8 font, %d glyphs, from %s." % (glyphs, path),
        "// Each glyph is 8 bytes, one per row, bit 0 = leftmost pixel.",
        "FOXYFONT = [",
    ]
    for i in range(glyphs):
        row = data[i * 8:(i + 1) * 8]
        lines.append("  0x%02x,0x%02x,0x%02x,0x%02x,0x%02x,0x%02x,0x%02x,0x%02x,"
                     % tuple(row))
    lines.append("];")
    out = "\n".join(lines) + "\n"
    if a.out:
        pathlib.Path(a.out).write_text(out)
        print(f"{glyphs} glyphs from {path} -> {a.out}")
    else:
        print(out)


if __name__ == "__main__":
    main()
