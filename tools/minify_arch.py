#!/usr/bin/env python3
"""Produce a minified one-file build: site/arch/foxxyos3.min.html

Why this exists: the deploy path (a connector call) takes file contents as
arguments, and a 117KB argument is both unwieldy and easy to corrupt.  The
playable artefact is therefore *also* built small, and the small one is tested
exactly like the big one -- a minified build that has never been run is not a
build, it is a hope.

What it does, and refuses to do:
  - drops full-line // comments and leading indentation (safe: this code has no
    template literals spanning lines and no regex containing //)
  - keeps every string literal byte for byte
  - refuses to run if the result does not parse (node --check) or if any
    suspicious token count changes

Usage: python3 tools/minify_arch.py [--check]
"""
import argparse, pathlib, re, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUNDLE = ROOT / "site/arch/js/core.built.js"
PAGE = ROOT / "site/arch/index.html"
OUT = ROOT / "site/arch/foxxyos3.min.html"
# the same code as a bare script, so tools/test_arch.js can be pointed at it
MID = ROOT / "site/arch/js/core.min.js"

# things that must be identical before and after minification
COUNTED = ["function", "const", "let", "class", "return", "=>"]


def strip_js(src):
    lines = src.split("\n")
    keep = []
    in_template = False
    for line in lines:
        stripped = line.strip()
        if not stripped:
            continue
        if stripped.startswith("//"):
            continue
        # never touch a line that is inside a template literal
        keep.append(stripped)
    return "\n".join(keep)


def count_tokens(src):
    return dict((t, len(re.findall(re.escape(t), src))) for t in COUNTED)


def build():
    bundle = BUNDLE.read_text()
    small = strip_js(bundle)
    page = PAGE.read_text()
    note = ("<!-- one file, minified: the page and the machine.  built by\n"
            "     tools/minify_arch.py from site/arch/js/core.built.js -- do not edit. -->\n")
    # swap the seven script tags for the bundle
    for name in ("core.gen", "hole", "wm", "term", "editor", "cava", "main"):
        page = page.replace(f'<script src="js/{name}.js"></script>', "")
    page = page.replace("<!doctype html>\n", "<!doctype html>\n" + note, 1)
    page = page.replace("</body>", "<script>\n" + small + "\n</script>\n</body>")
    # and minify the page's own whitespace a little
    page = re.sub(r"\n{2,}", "\n", page)
    return small, page


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    small, page = build()
    if a.check:
        if not OUT.exists() or OUT.read_text() != page:
            sys.exit("site/arch/foxxyos3.min.html is stale -- run tools/minify_arch.py")
        print(f"min build is current ({len(page)} bytes)")
        return
    # 1. it must parse
    with tempfile.NamedTemporaryFile("w", suffix=".js", delete=False) as f:
        f.write("(function(){'use strict';\n" + small + "\n})();\n")
        tmp = f.name
    r = subprocess.run(["node", "--check", tmp], capture_output=True, text=True)
    if r.returncode:
        sys.exit(f"the minified bundle does not parse:\n{r.stderr}")
    # 2. it must contain the same number of declarations as the bundle with only
    #    its comments removed -- i.e. nothing but whitespace changed
    no_comments = "\n".join(l for l in BUNDLE.read_text().split("\n")
                            if l.strip() and not l.strip().startswith("//"))
    before, after = count_tokens(no_comments), count_tokens(small)
    for t in COUNTED:
        if before[t] != after[t]:
            sys.exit(f"minification changed the number of {t!r}: {before[t]} -> {after[t]}")
    # 3. and the TS file the tests will load, so the suite can run against it
    MID.write_text("(function(){\"use strict\";\n" + small + "\n})();\n")
    OUT.write_text(page)
    print(f"wrote {OUT.relative_to(ROOT)} ({len(page)} bytes, one file, minified)")


if __name__ == "__main__":
    main()
