#!/usr/bin/env python3
"""Assemble site/tos/tos.js from its parts, and never ship a placeholder.

The page is one file of plain JavaScript so it can be served from anywhere with
no build step at run time.  Three things in it are not written by hand:

  * FOXYFONT, TempleOS's 8x8 font, read out of Kernel/FontStd.HC by
    tools/build_font.py;
  * TUTORIAL_PFOX / TUTORIAL_HOLYC, the same text the real foxxyOS shows,
    printed from foxxy/pfox/tutorial*.cpp by the same generators the OS build
    uses;
  * the palette, which must equal foxxy/hc/FoxxyTheme.HC and the site's own
    table -- tools/check_tos.py checks all three agree.

    tools/build_tos.py            # write site/tos/tos.js
    tools/build_tos.py --check    # fail if the committed file is stale
"""
import argparse, json, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
SRC = ROOT / "site/tos/tos.src.js"      # the template
OUT = ROOT / "site/tos/tos.js"          # the script, for reading and for tests
PAGE = ROOT / "site/tos/legacy.html"     # the page shell
SINGLE = ROOT / "site/tos/legacy-single.html" # page and script in one file, for hosting
FONT_JS = ROOT / "build/tos/font.js"
TUT_PFOX = ROOT / "build/tos/tutorial_pfox.txt"
TUT_HOLYC = ROOT / "build/tos/tutorial_holyc.txt"


def sh(cmd):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"failed: {' '.join(cmd)}\n{r.stdout}\n{r.stderr}")
    return r.stdout


def make_parts():
    """Font from the TempleOS tree; tutorials from the C++ tests' own dump."""
    (ROOT / "build/tos").mkdir(parents=True, exist_ok=True)
    sh([sys.executable, "tools/build_font.py", "--out", str(FONT_JS)])

    # The tutorial text lives in foxxy/pfox/tutorial*.cpp and is printed by
    # foxxy/tools/dump_tutorial.cpp.  Same binary the OS's HolyC is generated
    # from, so the browser cannot drift from the machine.
    exe = ROOT / "build/tos/dump"
    sh(["g++", "-std=c++17", "-O1", "-Ifoxxy/pfox",
        "foxxy/pfox/compile.cpp", "foxxy/pfox/tutorial.cpp",
        "foxxy/pfox/tutorial_holyc.cpp", "foxxy/pfox/editor.cpp",
        "foxxy/tools/dump_tutorial.cpp", "-o", str(exe)])
    raw = subprocess.run([str(exe)], cwd=ROOT, capture_output=True, text=True)
    if raw.returncode:
        sys.exit("dump_tutorial failed")
    pf, hc = [], []
    for line in raw.stdout.splitlines():
        if not line.startswith("@@"):
            continue
        bits = line[2:].split("|")
        which = bits[0]
        if len(bits) == 3:                      # a tab: which|name|intro
            (pf if which == "PF" else hc).append("")
            (pf if which == "PF" else hc).append("# " + bits[1])
            (pf if which == "PF" else hc).append(bits[2].replace("\\n", "\n"))
        elif len(bits) == 4:                    # an entry
            (pf if which == "PF" else hc).append("## " + bits[1])
            (pf if which == "PF" else hc).append(bits[3].replace("\\n", "\n"))
    TUT_PFOX.write_text("\n".join(pf).strip() + "\n")
    TUT_HOLYC.write_text("\n".join(hc).strip() + "\n")


def theme_palette():
    """The sixteen colours, read out of foxxy/hc/FoxxyTheme.HC.

    The HolyC file is the definition of the dark edition: each index is set by
    name.  Reading it here means the browser cannot have its own idea of what
    "PURPLE" is -- which it did, before this existed.
    """
    text = (ROOT / "foxxy/hc/FoxxyTheme.HC").read_text()
    order = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN", "LTGRAY",
             "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED", "LTPURPLE",
             "YELLOW", "WHITE"]
    found = {}
    for name, r, g, b in re.findall(
            r"FoxxySet\(\s*([A-Z]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)"
            r"\s*,\s*0x([0-9A-Fa-f]+)\s*\)", text):
        found[name] = "#%02X%02X%02X" % (int(r, 16), int(g, 16), int(b, 16))
    missing = [n for n in order if n not in found]
    if missing:
        sys.exit(f"FoxxyTheme.HC does not set: {missing}")
    return [(n, found[n]) for n in order]


def palette_literal():
    rows = theme_palette()
    out = ["[", "  // from foxxy/hc/FoxxyTheme.HC, in TempleOS's index order"]
    for i in range(0, 16, 4):
        chunk = rows[i:i + 4]
        out.append("  " + " ".join(f'"{c}",' for _, c in chunk) +
                   "   // " + ", ".join(n for n, _ in chunk))
    out.append("]")
    return "\n".join(out)


def font_literal():
    """The font as a JS array of numbers, one line per glyph."""
    text = FONT_JS.read_text()
    body = text[text.index("["):text.rindex("]") + 1]
    vals = [int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{2})", body)]
    if len(vals) != 256 * 8:
        sys.exit(f"font is {len(vals)} bytes, expected {256*8}")
    out = ["["]
    for i in range(0, len(vals), 8):
        out.append("  " + ",".join(f"0x{v:02x}" for v in vals[i:i + 8]) + ",")
    out.append("]")
    return "\n".join(out)


def js_lines_literal(path):
    """A whole text as a JS expression: an array of lines, joined.

    Writing it this way means the only characters that need escaping are the
    backslash and the quote, and neither appears in the tutorial text -- so a
    line cannot silently lose its meaning on the way in.
    """
    lines = pathlib.Path(path).read_text().split("\n")
    parts = []
    for line in lines:
        safe = line.replace("\\", "\\\\").replace('"', '\\"').replace("\r", "")
        parts.append(f'  "{safe}"')
    return "[\n" + ",\n".join(parts) + "\n].join(\"\\n\")"


def build():
    make_parts()
    src = SRC.read_text()
    src = src.replace("__FONT__", font_literal())
    src = src.replace("__PALETTE__", palette_literal())

    # Each tutorial is one long JS string, assembled from the text file line by
    # line so no escape has to survive being written by hand.
    src = src.replace('"__TUT_PFOX__"',
                      js_lines_literal(TUT_PFOX))
    src = src.replace('"__TUT_HOLYC__"',
                      js_lines_literal(TUT_HOLYC))
    if "__" in src:
        left = set(re.findall(r"__[A-Z_]+__", src))
        if left:
            sys.exit(f"placeholders left: {sorted(left)}")
    return src


def build_single(script):
    """The page and its script as one file.

    Vercel's deploy-from-files path cannot carry a second file, and a single
    HTML file can be opened from disk, mailed, or served from anywhere.  The
    script goes in a script tag; it contains no "</script" of its own, which
    is checked rather than assumed.
    """
    if "</script" in script.lower():
        sys.exit("tos.js contains </script; inlining it would break the page")
    page = PAGE.read_text()
    tag = '<script src="tos.js"></script>'
    if tag not in page:
        sys.exit(f"the page no longer loads tos.js with {tag!r}")
    note = ("<!-- one file: the page and the machine.  built by tools/build_tos.py\n"
            "     from site/tos/legacy.html + site/tos/tos.js -- do not edit. -->\n")
    return page.replace(tag, "<script>\n" + script + "\n</script>") \
               .replace("<!doctype html>\n", "<!doctype html>\n" + note, 1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    new = build()
    single = build_single(new)
    if a.check:
        stale = [p for p, want in ((OUT, new), (SINGLE, single))
                 if (p.read_text() if p.exists() else "") != want]
        if stale:
            names = ", ".join(str(p.relative_to(ROOT)) for p in stale)
            sys.exit(f"{names} stale -- run tools/build_tos.py")
        print("tos.js and legacy-single.html are current")
    else:
        OUT.write_text(new)
        SINGLE.write_text(single)
        print(f"wrote {OUT.relative_to(ROOT)} ({len(new)} bytes) and "
              f"{SINGLE.relative_to(ROOT)} ({len(single)} bytes, one file)")


if __name__ == "__main__":
    main()
