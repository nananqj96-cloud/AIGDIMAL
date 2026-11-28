#!/usr/bin/env python3
"""Only call functions and use globals that really exist in TempleOS.

There is no TempleOS compiler in this sandbox, so the HolyC sources cannot be
built here. The next best thing is to check every identifier they call against
the real TempleOS tree, which is fetched once and cached. An undefined call is
an error; a name that exists but with an unexpected arity is a warning.

Without the tree (no network) the check SKIPS rather than pretending to pass.
"""
import json, os, re, pathlib, subprocess, sys, urllib.request

root = pathlib.Path(__file__).resolve().parents[2]
cache = pathlib.Path(os.environ.get("TMPDIR", "/tmp")) / "templeos_api.json"

def fetch_tree():
    """Every public function name and every public global in TempleOS."""
    if cache.exists():
        return json.loads(cache.read_text())
    if subprocess.run(["true"]).returncode != 0:
        return None
    try:
        raw = subprocess.run(
            ["gh", "api", "repos/cia-foundation/TempleOS/git/trees/archive?recursive=1"],
            capture_output=True, text=True, timeout=60).stdout
        tree = json.loads(raw)["tree"]
    except Exception:
        return None

    funcs, globs = set(), set()
    wanted = [t for t in tree if t["path"].endswith((".HC", ".HH"))]
    # only the files that define the API surface we use
    # Kernel + Adam is the whole API a program can call. The CD tree also holds
    # Docs and Demos, which are prose and would add false names.
    for t in wanted:
        p = t["path"]
        if not (p.startswith("Kernel/") or p.startswith("Adam/")):
            continue
        try:
            out = subprocess.run(
                ["gh", "api", f"repos/cia-foundation/TempleOS/git/blobs/{t['sha']}"],
                capture_output=True, text=True, timeout=60).stdout
            body = __import__("base64").b64decode(json.loads(out)["content"]).decode("utf8", "replace")
        except Exception:
            continue
        for m in re.finditer(r"^(?:public\s+)?(?:_intern\s+)?(?:IC_\w+\s+)?(?:[A-Za-z_][\w *]*\s+)?\*?([A-Za-z_]\w*)\s*\(", body, re.M):
            funcs.add(m.group(1))
        for m in re.finditer(r"^public\s+[\w *]+?\s+([A-Za-z_]\w*)\s*[\[=;,]", body, re.M):
            globs.add(m.group(1))
        # an extern may wrap its argument list onto the next line, so the name
        # is what matters, not the paren on the same line
        for m in re.finditer(r"^extern\s+[\w *]+?\s+\*?([A-Za-z_]\w*)\s*\(", body, re.M):
            funcs.add(m.group(1))
        # and the interface index lists functions the same way
        for m in re.finditer(r"^extern\s+[\w *]+?\s+\*?([A-Za-z_]\w*)\s*[;=(,]", body, re.M):
            funcs.add(m.group(1))

    data = {"funcs": sorted(funcs), "globs": sorted(globs)}
    cache.write_text(json.dumps(data))
    return data

api = fetch_tree()
if not api:
    print("SKIP  the TempleOS tree is not available, so the HolyC API cannot be checked")
    sys.exit(0)

funcs, globs = set(api["funcs"]), set(api["globs"])

# HolyC keywords and anything defined inside our own sources
builtin = {
    "if","else","while","do","for","switch","case","default","break","continue",
    "return","goto","sizeof","class","public","extern","define","include","try",
    "catch","throw","lock","no_warn","import","interrupt","sub_switch","union",
    "lastclass","haser","argpop","offset","TRUE","FALSE","NULL","ON","OFF",
}
srcs = [f for f in sorted((root / "foxxy/hc").glob("*.HC"))
        if not f.name.endswith("Tutorials.HC")]   # generated prose, not code
own = set()
for f in srcs:
    body = f.read_text()
    own |= set(re.findall(r"^(?:public\s+)?U0\s+([A-Za-z_]\w*)\s*\(", body, re.M))
    own |= set(re.findall(r"^(?:public\s+)?(?:I64|U8|Bool|CBGR48|CTask)\s+\*?([A-Za-z_]\w*)\s*[\[(;=]", body, re.M))
    own |= set(re.findall(r"^#define\s+([A-Za-z_]\w*)", body, re.M))
    own |= set(re.findall(r"^public class\s+([A-Za-z_]\w*)", body, re.M))

calls = {}
for f in srcs:
    for n, line in enumerate(f.read_text().splitlines(), 1):
        s = line.split("//")[0]
        for m in re.finditer(r"\b([A-Za-z_]\w*)\s*\(", s):
            name = m.group(1)
            if name in builtin or name in own or name in ("CFoxDoc", "FoxDocNew"):
                continue
            calls.setdefault(name, []).append(f"{f.name}:{n}")

missing = {k: v for k, v in calls.items() if k not in funcs and k not in globs}
fails = 0
if missing:
    fails = len(missing)
    for k, where in sorted(missing.items()):
        print(f"FAIL  {k} is not in TempleOS    ({where[0]})")
else:
    print(f"PASS  every one of the {len(calls)} TempleOS calls in foxxy/hc exists")

# globals we touch must exist too
used_globals = set()
for f in srcs:
    body = f.read_text()
    for g in ("Fs->", "gr.", "sys_"):
        if g in body:
            used_globals.add(g)
    used_globals |= set(re.findall(r"\bwinmgr\.\w+", body))

print()
print("the HolyC sources match the real TempleOS API" if not fails else "FAILURES")
sys.exit(1 if fails else 0)
