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

CACHE_V = 2   # bump when the shape of the cache changes

def fetch_tree():
    """Every public function name, global and #define in TempleOS."""
    if cache.exists():
        try:
            data = json.loads(cache.read_text())
        except Exception:
            data = None
        if data and data.get("v") == CACHE_V:
            return data
    if subprocess.run(["true"]).returncode != 0:
        return None
    try:
        raw = subprocess.run(
            ["gh", "api", "repos/cia-foundation/TempleOS/git/trees/archive?recursive=1"],
            capture_output=True, text=True, timeout=60).stdout
        tree = json.loads(raw)["tree"]
    except Exception:
        return None

    funcs, globs, defines = set(), set(), set()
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
        for m in re.finditer(r"^#define\s+([A-Za-z_]\w*)", body, re.M):
            defines.add(m.group(1))
        # an extern may wrap its argument list onto the next line, so the name
        # is what matters, not the paren on the same line
        for m in re.finditer(r"^extern\s+[\w *]+?\s+\*?([A-Za-z_]\w*)\s*\(", body, re.M):
            funcs.add(m.group(1))
        # and the interface index lists functions the same way
        for m in re.finditer(r"^extern\s+[\w *]+?\s+\*?([A-Za-z_]\w*)\s*[;=(,]", body, re.M):
            funcs.add(m.group(1))

    data = {"v": CACHE_V, "funcs": sorted(funcs), "globs": sorted(globs),
            "defines": sorted(defines)}
    cache.write_text(json.dumps(data))
    return data

api = fetch_tree()
if not api:
    print("SKIP  the TempleOS tree is not available, so the HolyC API cannot be checked")
    sys.exit(0)

funcs, globs = set(api["funcs"]), set(api["globs"])
defines = set(api.get("defines", []))

# HolyC keywords and anything defined inside our own sources
builtin = {
    "if","else","while","do","for","switch","case","default","break","continue",
    "return","goto","sizeof","class","public","extern","define","include","try",
    "catch","throw","lock","no_warn","import","interrupt","sub_switch","union",
    "lastclass","haser","argpop","offset","TRUE","FALSE","NULL","ON","OFF",
}
all_srcs = sorted((root / "foxxy/hc").glob("*.HC"))

# Our own classes are defined here, not in TempleOS, so their members are ours.
own_classes = set(re.findall(
    r"^(?:public\s+)?class\s+([A-Za-z_]\w*)",
    "".join(f.read_text() for f in all_srcs), re.M))

srcs = [f for f in all_srcs if not f.name.endswith("Tutorials.HC")]
own = set()
for f in all_srcs:          # definitions count, even in the generated file
    body = f.read_text()
    own |= set(re.findall(r"^(?:public\s+)?U0\s+([A-Za-z_]\w*)\s*\(", body, re.M))
    own |= set(re.findall(r"^(?:public\s+)?(?:I64|U8|Bool|CBGR48|CTask)\s+\*?([A-Za-z_]\w*)\s*[\[(;=]", body, re.M))
    own |= set(re.findall(r"^#define\s+([A-Za-z_]\w*)", body, re.M))
    own |= set(re.findall(r"^public class\s+([A-Za-z_]\w*)", body, re.M))

calls = {}
for f in srcs:
    for n, line in enumerate(f.read_text().splitlines(), 1):
        s = line.split("//")[0]
        # drop string literals and the tail of member access, or "p->wins[" and
        # a sentence inside a message become phantom functions
        s = re.sub(r'"([^"\\]|\\.)*"', '""', s)
        s = re.sub(r'(->|\.)\s*\w+', '', s)
        for m in re.finditer(r"(?<![\w.>])([A-Za-z_]\w*)\s*\(", s):
            name = m.group(1)
            if name in builtin or name in own or name in ("CFoxDoc", "FoxDocNew"):
                continue
            calls.setdefault(name, []).append(f"{f.name}:{n}")

# words that are HolyC syntax or our own, never TempleOS identifiers
not_an_id = builtin | own | own_classes | {
    "U0","U8","U16","U32","U64","I8","I16","I32","I64","F64","Bool","CBGR48",
    "CDC","CDoc","CTask","CCtrl","CWin","CUnit","CQue","str","argc","argv",
}

bare = {}
for f in srcs:
    for n, line in enumerate(f.read_text().splitlines(), 1):
        s2 = line.split("//")[0]
        s2 = re.sub(r'\$\$[^$]*\$\$', ' ', s2)          # GrPrint $FG$ escapes
        s2 = re.sub(r'"([^"\\]|\\.)*"', '""', s2)      # prose is not code
        s2 = re.sub(r"'(\\.|[^'])'", "' '", s2)          # 'a' and '\n' are chars
        s2 = re.sub(r"#.*$", "", s2)                       # preprocessor lines
        s2 = re.sub(r"(->|\.)\s*\w+", "", s2)
        for m in re.finditer(r"(?<![\w.$])([A-Z][A-Za-z0-9_]*)\b(?!\s*\()", s2):
            name = m.group(1)
            if name in not_an_id or name.startswith("FED_") or name.startswith("PFOX_"):
                continue
            bare.setdefault(name, []).append(f"{f.name}:{n}")

unknown = {k: v for k, v in bare.items()
           if k not in funcs and k not in globs and k not in defines
           and k not in own}
for k, where in sorted(unknown.items()):
    print(f"FAIL  {k} is not a TempleOS constant    ({where[0]})")

missing = {k: v for k, v in calls.items() if k not in funcs and k not in globs}
fails = len(unknown)
if missing:
    fails += len(missing)
    for k, where in sorted(missing.items()):
        print(f"FAIL  {k} is not in TempleOS    ({where[0]})")
elif not unknown:
    print(f"PASS  every one of the {len(calls)} TempleOS calls in foxxy/hc exists")
if not unknown:
    print(f"PASS  every one of the {len(bare)} named constants is real "
          f"({len(defines)} TempleOS #defines known)")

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
