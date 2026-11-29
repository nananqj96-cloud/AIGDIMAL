#!/usr/bin/env python3
"""Build foxxyOS 3.0 in the browser.

Two outputs, both generated, both checked:

  site/arch/js/core.js    -- the page's scripts with the font and palette pasted
                             in, so the palette has one source (FoxxyTheme.HC)
  site/arch/foxxyos3.html -- the whole machine as ONE file, for hosting or
                             mailing.  index.html is copied verbatim: it loads
                             js/*.js for development, and the one-file build
                             inlines those same scripts in the same order, so
                             there is no second page to drift.

  tools/check_arch.py     -- the palette/font/text-colour gates, unchanged in
                             intent from the 2.x build.
  tools/test_arch.js      -- headless checks for the tiling maths, the shell,
                             the editor subtabs and the one-file boot.

Usage:  python3 tools/build_arch.py [--check]
"""
import argparse, json, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
ARCH = ROOT / "site/arch"
SRC = ARCH / "js/core.js"                 # only this file takes __FONT__/__PALETTE__
OUT_SRC = ARCH / "js/core.built.js"
PAGE = ARCH / "index.html"
SINGLE = ARCH / "foxxyos3.html"
BUILD = ROOT / "build/tos"
FONT_JS = BUILD / "font.js"

ORDER = ["core", "hole", "wm", "term", "editor", "cava", "main"]
INJECT = {"core"}                          # which scripts get the placeholders


def sh(cmd):
    r = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"failed: {' '.join(map(str, cmd))}\n{r.stdout}\n{r.stderr}")
    return r.stdout


def theme_palette():
    """The sixteen colours, in TempleOS index order, from FoxxyTheme.HC."""
    theme = (ROOT / "foxxy/hc/FoxxyTheme.HC").read_text()
    order = ["BLACK", "BLUE", "GREEN", "CYAN", "RED", "PURPLE", "BROWN", "LTGRAY",
             "DKGRAY", "LTBLUE", "LTGREEN", "LTCYAN", "LTRED", "LTPURPLE",
             "YELLOW", "WHITE"]
    calls = dict((n, "#%02X%02X%02X" % (int(r, 16), int(g, 16), int(b, 16)))
                 for n, r, g, b in re.findall(
                     r"FoxxySet\(\s*([A-Z]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,"
                     r"\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*\)", theme))
    missing = [n for n in order if n not in calls]
    if missing:
        sys.exit(f"FoxxyTheme.HC is missing {missing}")
    return [calls[n] for n in order]


def font_literal():
    (BUILD).mkdir(parents=True, exist_ok=True)
    sh([sys.executable, "tools/build_font.py", "--out", str(FONT_JS)])
    body = FONT_JS.read_text()
    # font.js is "FOXYFONT = [ ... ];" -- reuse the array verbatim
    m = re.search(r"\[(.*?)\];", body, re.S)
    if not m:
        sys.exit("build_font.py produced no array")
    return "[" + m.group(1) + "]"


def build():
    font = font_literal()
    pal = json.dumps(theme_palette())
    parts = []
    for name in ORDER:
        p = ARCH / "js" / f"{name}.js"
        src = p.read_text()
        if name in INJECT:
            src = src.replace("__FONT__", font).replace("__PALETTE__", pal)
        elif "__FONT__" in src or "__PALETTE__" in src:
            sys.exit(f"{p.name} uses a build placeholder but is not in INJECT")
        left = set(re.findall(r"__[A-Z_]+__", src))
        if left:
            sys.exit(f"{p.name} still has placeholders after the build: {sorted(left)}")
        if "</script" in src.lower():
            sys.exit(f"{p.name} contains '</script' and cannot be inlined")
        parts.append(f"// ---- {name}.js " + "-" * 60 + "\n" + src)
    bundle = "(function(){\n\"use strict\";\n" + "\n".join(parts) + "\n})();\n"

    page = PAGE.read_text()
    tags = re.findall(r'<script src="js/([a-z]+)\.js"></script>', page)
    if tags != ORDER:
        sys.exit(f"index.html loads {tags}, build expects {ORDER}")
    for name in ORDER:
        page = page.replace(f'<script src="js/{name}.js"></script>', f"@@{name}@@")
    # the dev page keeps its scripts; the one-file page gets the bundle
    single = page
    for name in ORDER:
        single = single.replace(f"@@{name}@@", "")
    note = ("<!-- one file: the page and the machine.  built by tools/build_arch.py\n"
            "     from site/arch/index.html + site/arch/js/*.js -- do not edit. -->\n")
    single = single.replace("<!doctype html>\n", "<!doctype html>\n" + note, 1)
    single = single.replace("</body>", "<script>\n" + bundle + "</script>\n</body>")
    return bundle, single


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    bundle, single = build()
    if a.check:
        stale = [name for name, path, want in (
            ("site/arch/js/core.built.js", OUT_SRC, bundle),
            ("site/arch/foxxyos3.html", SINGLE, single),
        ) if not path.exists() or path.read_text() != want]
        if stale:
            sys.exit(", ".join(stale) + " stale -- run tools/build_arch.py")
        print("foxxyos3.html is current")
    else:
        # Write the single source of truth first, and never read it back with
        # open(): build() has already been called twice by the time both files
        # are needed, and reading a half-written file is how the bundle got
        # truncated to 19KB once.  Both strings come from the same build().
        OUT_SRC.write_text(bundle)          # a syntax-checkable copy of everything
        SINGLE.write_text(single)
        print(f"wrote {OUT_SRC.relative_to(ROOT)} ({len(bundle)} bytes)")
        print(f"wrote {SINGLE.relative_to(ROOT)} ({len(single)} bytes, one file)")


if __name__ == "__main__":
    main()
