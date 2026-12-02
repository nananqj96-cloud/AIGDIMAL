#!/usr/bin/env python3
"""Build the small, deployed one-file page: site/arch/foxxyos3.min.html

Two things matter here and they pull in opposite directions:

  * the page must be *small*, because the deploy path hands file contents
    through a tool argument and a 117KB argument is both unwieldy and easy to
    corrupt by hand; and
  * the page must be *the same program*, because a minified build that has
    never been run is not a build, it is a hope.

So the small build is not a separate artefact that drifts: tools/test_arch.js
runs its whole suite against it (via FOXY_BUNDLE), and this script refuses to
write anything that fails to parse.

Pipeline:  core.built.js  --terser-->  core.min.js  --gzip+base64-->  inline
The page carries the *gzip* bytes as base64 and expands them in the browser
with the platform's own DecompressionStream.  Base64 is the transport only:
it costs 33% but survives being copied around, where raw gzip does not.

Usage: python3 tools/minify_arch.py [--check]
"""
import argparse, base64, gzip, pathlib, re, subprocess, sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUNDLE = ROOT / "site/arch/js/core.built.js"
PAGE = ROOT / "site/arch/index.html"
OUT = ROOT / "site/arch/foxxyos3.min.html"
MID = ROOT / "site/arch/js/core.min.js"       # plain terser output, for tests
LOADER = ROOT / "site/arch/js/loader.js"
# Every previously shared entry must contain the actual current machine.
# Do not depend on iframe navigation, redirects, or which directory is served.
ENTRY_POINTS = [ROOT / name for name in (
    "index.html", "site/index.html", "site/tos/index.html", "site/tos/foxxyos.html",
)]

def terser(src_path, dst_path):
    """Shrink with a real minifier.  No --toplevel: the modules share one
    scope and silently breaking that is exactly the kind of change that
    passes a byte count and fails a machine."""
    r = subprocess.run(
        ["npx", "--yes", "terser@5.51.4", str(src_path),
         "-c", "passes=2", "-m", "--format", "quote_style=1",
         "-o", str(dst_path)],
        capture_output=True, text=True, cwd=str(ROOT))
    if r.returncode:
        sys.exit("terser failed:\n" + r.stderr[-2000:])


def build():
    # 1. minify
    terser(BUNDLE, MID)
    small = MID.read_text()

    # Textual counts are not invariant under real minification. Execute both
    # machines and compare their state and rendered pixels instead.
    subprocess.run(["node", "--check", str(MID)], cwd=ROOT, check=True)
    subprocess.run(["node", "tools/equiv_arch.js"], cwd=ROOT, check=True)

    # 3. compress and encode
    gz = gzip.compress(small.encode(), compresslevel=9, mtime=0)
    b64 = base64.b64encode(gz).decode()
    # round-trip before it goes anywhere near the page
    if gzip.decompress(base64.b64decode(b64)).decode() != small:
        sys.exit("the compressed bundle does not round-trip")

    loader = LOADER.read_text().replace("__B64__", b64)
    page = PAGE.read_text()
    note = ("<!-- one file: the page and the machine, terser-minified and gzip+\n"
            "     base64 inlined.  built by tools/minify_arch.py -- do not edit. -->\n")
    for name in ("core.gen", "hole", "wm", "term", "editor", "cava", "main"):
        page = page.replace(f'<script src="js/{name}.js"></script>', "")
    page = page.replace("<!doctype html>\n", "<!doctype html>\n" + note, 1)
    page = page.replace("</body>", "<script>\n" + loader + "\n</script>\n</body>")
    page = re.sub(r"\n{2,}", "\n", page)
    return small, page, len(gz), len(b64)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    small, page, gzlen, b64len = build()
    if a.check:
        stale = [p.relative_to(ROOT).as_posix() for p in [OUT, *ENTRY_POINTS]
                 if not p.exists() or p.read_text() != page]
        if stale:
            sys.exit("stale entry pages: " + ", ".join(stale) +
                     " -- run tools/minify_arch.py")
        print(f"min build is current ({len(page)} bytes, "
              f"{gzlen} gzipped, {b64len} base64)")
        return
    for destination in [OUT, *ENTRY_POINTS]:
        destination.write_text(page)
    print(f"wrote {OUT.relative_to(ROOT)} ({len(page)} bytes: "
          f"bundle {len(small)} terser, {gzlen} gzip, {b64len} base64)")


if __name__ == "__main__":
    main()
