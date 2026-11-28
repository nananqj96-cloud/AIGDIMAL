#!/usr/bin/env python3
"""Put foxxyOS on the TempleOS distro CD, so it is one bootable .iso.

The distro CD does not store its files in ISO9660.  It is a RedSea filesystem
-- TempleOS's own -- inside the ISO9660/El Torito shell a BIOS needs:

     0..15         zero
    16..19         ISO9660 PVD / boot record / supplementary / terminator
    20             El Torito catalog
    21             stage 1: reads the RedSea block, jumps into it
    67..           RedSea, at 512-block 88

Doc/RedSea.DD and Kernel/BlkDev/FileSysRedSea.HC define RedSea.  The parts
that cost time to get right, and that this file had to measure rather than
assume, are recorded here where the code needs them:

  * CRedSeaBoot has `U8 reserved[4]` after the signature, so the five I64s
    start at offset 8 and not 4.  The last 0xAA55 sits at 506 in the real
    image (the struct pads to 520; 510 is accepted too).
  * A directory's size is held in its '.' entry, in bytes.  The root keeps
    '.' first, then '..', then its entries.
  * Subdirectories on the distro CD hold a *forwarding* entry named after
    themselves, whose size is in blocks -- a different convention from the
    root.  so this tool does not build directories: it adds files to the root,
    the one directory whose convention is proven by the image itself.

Because of that last point the tool only ever moves data into blocks the
allocation bitmap already calls free.  Nothing is relocated, no boot code is
touched, and the image keeps its original size -- which is what makes the
"nothing else changed" check in `verify` meaningful.

    tools/mk_iso.py report   TOS_Distro.ISO
    tools/mk_iso.py dump     TOS_Distro.ISO --blk 98 --count 12
    tools/mk_iso.py add      TOS_Distro.ISO --src foxxy/hc --out foxxyOS.iso
    tools/mk_iso.py verify   TOS_Distro.ISO foxxyOS.iso --expect foxxy/hc
    tools/mk_iso.py selftest
"""
import argparse, hashlib, struct, sys, pathlib

BLK = 512
CDIR = 64
NAME_LEN = 38
DVD = 2048

ATTR_DIR = 0x10
ATTR_ARCHIVE = 0x20
ATTR_DELETED = 0x100
ATTR_CONTIGUOUS = 0x800

REDSEA_SIG = 0x88
BOOT_SIZE = 512
ELTORITO_SECTOR = 20
STAGE1_SECTOR = 21


class Boot:
    """CRedSeaBoot.  Only the numbers are ours to change; the code is kept."""

    RAW_AT = 8

    def __init__(self, raw):
        self.raw = bytearray(bytes(raw)[:BOOT_SIZE].ljust(BOOT_SIZE, b"\0"))
        self.drv_offset, self.sects, self.root_blk, self.bitmap_sects, \
            self.unique_id = struct.unpack_from("<5q", self.raw, self.RAW_AT)
        self.signature = self.raw[3]
        if self.raw[506:508] == b"\x55\xaa":
            self.sig2_at = 506
        elif self.raw[510:512] == b"\x55\xaa":
            self.sig2_at = 510
        else:
            self.sig2_at = 506
        self.signature2 = struct.unpack_from("<H", self.raw, self.sig2_at)[0]

    @property
    def ok(self):
        return self.signature == REDSEA_SIG and self.signature2 == 0xAA55

    def tobytes(self):
        raw = bytearray(self.raw)
        raw[3] = REDSEA_SIG
        struct.pack_into("<5q", raw, self.RAW_AT, self.drv_offset, self.sects,
                         self.root_blk, self.bitmap_sects, self.unique_id)
        raw[self.sig2_at:self.sig2_at + 2] = b"\x55\xaa"
        return bytes(raw)


class Entry:
    __slots__ = ("attr", "name", "blk", "size", "time", "date")

    def __init__(self, attr, name, blk, size, time=0, date=0):
        self.attr, self.name, self.blk, self.size = attr, name, blk, size
        self.time, self.date = time, date

    @classmethod
    def parse(cls, raw):
        attr, = struct.unpack_from("<H", raw, 0)
        name = raw[2:2 + NAME_LEN].split(b"\0")[0].decode("latin-1")
        blk, size = struct.unpack_from("<qq", raw, 40)
        time, date = struct.unpack_from("<Ii", raw, 56)
        return cls(attr, name, blk, size, time, date)

    def tobytes(self):
        raw = bytearray(CDIR)
        struct.pack_into("<H", raw, 0, self.attr)
        n = self.name.encode("latin-1")[:NAME_LEN - 1]
        raw[2:2 + len(n)] = n
        struct.pack_into("<qq", raw, 40, self.blk, self.size)
        struct.pack_into("<Ii", raw, 56, self.time, self.date)
        return bytes(raw)

    @property
    def is_dir(self):
        return bool(self.attr & ATTR_DIR)

    @property
    def is_deleted(self):
        return bool(self.attr & ATTR_DELETED)

    def blocks(self):
        if self.is_dir:
            return max(1, self.size // BLK)
        return max(1, (self.size + BLK - 1) // BLK)


def cdate(y, mo, d, h=0, mi=0, s=0):
    """CDate as Kernel/KDate.HC Struct2Date builds it."""
    month_days = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    if (y % 4 == 0 and y % 100 != 0) or y % 400 == 0:
        month_days[1] = 29
    days = 366 + 365 * (y - 1) + (y - 1) // 4 - (y // 100) + y // 400 \
        + sum(month_days[:mo - 1]) + d - 1
    time = (s + 60 * (mi + 60 * h)) << 21 // (15 * 15 * 3 * 625)
    return days, time


DATE = cdate(2026, 11, 28, 12, 0, 0)


class RedSea:
    def __init__(self, img):
        self.img = bytearray(img)
        self.boot = self._find_boot()
        b = self.boot
        self.data_area = b.drv_offset + b.bitmap_sects
        self.total = b.sects + b.drv_offset
        self.bitmap_at = b.drv_offset + 1

    def _find_boot(self):
        for off in range(0, min(len(self.img), 8 << 20), BLK):
            if len(self.img) < off + BOOT_SIZE:
                break
            if self.img[off + 3] != REDSEA_SIG:
                continue
            bo = Boot(self.img[off:off + BOOT_SIZE])
            if bo.ok and bo.drv_offset == off // BLK:
                return bo
        raise SystemExit("no RedSea boot block in the first 8 MiB")

    # -- bitmap -----------------------------------------------------------
    def block_used(self, blk):
        i = blk - self.data_area
        if i < 0:
            return True
        return bool(self.img[self.bitmap_at * BLK + (i >> 3)] & (1 << (i & 7)))

    def set_block(self, blk, used=True):
        i = blk - self.data_area
        at = self.bitmap_at * BLK + (i >> 3)
        if used:
            self.img[at] |= 1 << (i & 7)
        else:
            self.img[at] &= ~(1 << (i & 7)) & 0xFF

    def free_runs(self):
        runs, start, n = [], None, 0
        for blk in range(self.data_area, self.total):
            if self.block_used(blk):
                if start is not None:
                    runs.append((start, n))
                    start, n = None, 0
            else:
                if start is None:
                    start = blk
                n += 1
        if start is not None:
            runs.append((start, n))
        return runs

    # -- reading ----------------------------------------------------------
    def block(self, blk, count=1):
        return self.img[blk * BLK:(blk + count) * BLK]

    def entries(self, blk, size):
        raw = self.block(blk, max(1, (size + BLK - 1) // BLK))
        out = []
        for i in range(0, len(raw), CDIR):
            e = Entry.parse(raw[i:i + CDIR])
            if not e.name or e.is_deleted:
                continue
            out.append(e)
        return out

    def root_entries(self):
        """The root's size comes from its '.' entry, in bytes."""
        first = Entry.parse(self.block(self.boot.root_blk, 1)[:CDIR])
        if first.name != ".":
            raise SystemExit(f"root block {self.boot.root_blk} does not start "
                             f"with '.' (found {first.name!r})")
        return self.entries(self.boot.root_blk, first.size), first

    def walk(self, root=None, max_depth=4):
        """{path: entry} using the *parent's* size for each directory."""
        out = {}

        def rec(blk, size, prefix, depth=0):
            if depth > max_depth:
                return
            for e in self.entries(blk, size):
                if e.name in (".", ".."):
                    continue
                path = f"{prefix}/{e.name}" if prefix else e.name
                out[path] = e
                if e.is_dir and e.size:
                    try:
                        rec(e.blk, e.size, path, depth + 1)
                    except Exception:
                        pass
        if root is None:
            ents, dot = self.root_entries()
            for e in ents:
                if e.name in (".", ".."):
                    continue
                out[e.name] = e
                if e.is_dir and e.size:
                    try:
                        rec(e.blk, e.size, e.name, 1)
                    except Exception:
                        pass
        else:
            rec(root[0], root[1], "")
        return out

    def read(self, e):
        return bytes(self.block(e.blk, e.blocks()))[:e.size]


def name_ok(n):
    """FileNameChk's rule: Kernel/BlkDev/DskStrA.HC against char_bmp_filename.

    The bitmap is the one in Kernel/StrA.HC (16 words, not the 8 Doc/RedSea.DD
    prints), and the length cut-off is >= 38.  Note that a space is legal:
    the bitmap sets it, and FileNameChk only asks the bitmap.
    """
    if not n or len(n) >= NAME_LEN:
        return False
    if n in (".", ".."):
        return True
    bitmap = [0x0000000, 0x03FF73FB, 0xEFFFFFFF, 0x6FFFFFFF,
              0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF, 0xFFFFFFFF,
              0, 0, 0, 0, 0, 0, 0, 0]
    for ch in n:
        c = ord(ch) & 0x7F
        if not (bitmap[c >> 5] >> (c & 31)) & 1:
            return False
    return True


def src_files(src):
    src = pathlib.Path(src)
    out = {}
    for p in sorted(src.iterdir()):
        if p.is_file() and p.suffix.upper() == ".HC":
            n = p.name.upper()
            if not name_ok(n):
                raise SystemExit(f"not a legal RedSea name: {n}")
            out[n] = p.read_bytes()
    return out


# -- commands --------------------------------------------------------------
def cmd_report(a):
    fs = RedSea(pathlib.Path(a.iso).read_bytes())
    b = fs.boot
    print(f"file          {len(fs.img)} bytes = {len(fs.img)//BLK} blocks "
          f"= {len(fs.img)//DVD} x 2048")
    print(f"drv_offset    {b.drv_offset} blocks = sector {b.drv_offset//4}")
    print(f"sects         {b.sects}  total {fs.total}  unique_id {b.unique_id}")
    print(f"root_blk      {b.root_blk}  bitmap_sects {b.bitmap_sects} "
          f"(so data_area {fs.data_area})")
    ents, dot = fs.root_entries()
    print(f"root          '.' says {dot.size} bytes = {dot.size//CDIR} entries; "
          f"{len(ents)} present")
    print("  " + ", ".join(e.name for e in ents))
    used = sum(1 for b2 in range(fs.data_area, fs.total) if fs.block_used(b2))
    runs = fs.free_runs()
    print(f"used data     {used} of {fs.total - fs.data_area} blocks; "
          f"{len(runs)} free runs, largest {max([n for _, n in runs] or [0])}")
    if a.tree:
        t = fs.walk()
        print(f"tree          {len(t)} entries within 4 levels "
              f"({sum(1 for e in t.values() if not e.is_dir)} files)")
    else:
        print("tree          not walked (use --tree); the block comparison in "
              "verify is the real check")
    t = {}
    for pat in a.show or []:
        for path, e in t.items():
            if path.upper().endswith(pat.upper()):
                print(f"\n===== {path} ({e.size} bytes)")
                print(fs.read(e).decode("latin-1")[:2000])


def cmd_dump(a):
    img = pathlib.Path(a.iso).read_bytes()
    fs = RedSea(img)
    blk = a.blk or fs.boot.root_blk
    raw = fs.block(blk, 1)
    print(f"block {blk}: " + raw[:32].hex())
    if Entry.parse(raw[:CDIR]).name == ".":
        print(f"  '.' size {Entry.parse(raw[:CDIR]).size}")
    print(f"next block starts with {Entry.parse(fs.block(blk + 1)[:CDIR]).name!r}")
    for i in range(a.count):
        e = Entry.parse(raw[i * CDIR:(i + 1) * CDIR])
        print(f"  [{i:2d}] attr={e.attr:#06x} {e.name!r:20} blk={e.blk:6} "
              f"size={e.size:8} {'DIR' if e.is_dir else ''}")


def cmd_add(a):
    src = pathlib.Path(a.iso).read_bytes()
    fs = RedSea(src)
    files = src_files(a.src)
    if not files:
        raise SystemExit(f"no .HC files in {a.src}")

    old, dot = fs.root_entries()
    keep = [e for e in old if e.name not in (".", "..")]
    taken = {e.name.upper() for e in keep}
    for n in files:
        if n in taken:
            raise SystemExit(f"{n} is already on the CD")

    def need(nbytes):
        return max(1, (nbytes + BLK - 1) // BLK)

    want_root = need((2 + len(keep) + len(files)) * CDIR)
    want_files = {n: need(len(d)) for n, d in files.items()}

    runs = sorted(fs.free_runs(), key=lambda r: -r[1])
    if not runs or runs[0][1] < want_root:
        raise SystemExit(f"no free run of {want_root} blocks for the root "
                         f"(largest is {runs[0][1] if runs else 0})")
    root_at = runs[0][0]
    fs.set_block(root_at)                        # reserve, so it is not reused
    # the rest from any run with room, largest first
    pool = []
    for start, n in fs.free_runs():
        pool.append([start, n])
    pool.sort(key=lambda r: -r[1])
    where = {}
    for n in sorted(want_files, key=lambda k: -want_files[k]):
        for r in pool:
            if r[1] >= want_files[n]:
                where[n] = r[0]
                r[0] += want_files[n]
                r[1] -= want_files[n]
                break
        else:
            raise SystemExit(f"no free run of {want_files[n]} blocks for {n}")

    # write the files
    for n, data in files.items():
        blk = where[n]
        for i in range(want_files[n]):
            fs.set_block(blk + i)
        fs.img[blk * BLK:blk * BLK + len(data)] = data

    # write the new root: '.', '..', the old entries, then ours
    size = want_root * BLK
    buf = bytearray(size)
    buf[0:CDIR] = Entry(ATTR_DIR | ATTR_CONTIGUOUS, ".", root_at, size,
                        DATE[1], DATE[0]).tobytes()
    buf[CDIR:2 * CDIR] = Entry(ATTR_DIR | ATTR_CONTIGUOUS, "..", root_at, 0,
                               DATE[1], DATE[0]).tobytes()
    off = 2 * CDIR
    for e in keep:
        buf[off:off + CDIR] = e.tobytes()
        off += CDIR
    for n in sorted(files):
        buf[off:off + CDIR] = Entry(ATTR_ARCHIVE, n, where[n], len(files[n]),
                                    DATE[1], DATE[0]).tobytes()
        off += CDIR
    fs.img[root_at * BLK:root_at * BLK + size] = buf

    # point the boot block at it
    fs.boot.root_blk = root_at
    fs.img[fs.boot.drv_offset * BLK:(fs.boot.drv_offset + 1) * BLK] = \
        fs.boot.tobytes()

    # ISO9660's root record has to agree, even though TempleOS ignores it
    pvd = 16 * DVD
    if bytes(fs.img[pvd + 1:pvd + 6]) == b"CD001":
        rec = pvd + 156                            # root directory record
        struct.pack_into("<I", fs.img, rec + 2, root_at)
        struct.pack_into(">I", fs.img, rec + 6, root_at)
        struct.pack_into("<I", fs.img, rec + 10, size)
        struct.pack_into(">I", fs.img, rec + 14, size)
        struct.pack_into("<I", fs.img, pvd + 80, len(fs.img) // DVD)
        struct.pack_into(">I", fs.img, pvd + 84, len(fs.img) // DVD)

    out = pathlib.Path(a.out)
    out.write_bytes(bytes(fs.img))
    print(f"wrote {out}: {len(fs.img)} bytes ({len(fs.img)//DVD} x 2048)")
    print(f"  sha256 {hashlib.sha256(bytes(fs.img)).hexdigest()}")
    print(f"  root          block {root_at}, {want_root} blocks, "
          f"{2 + len(keep) + len(files)} entries")
    for n in sorted(files):
        print(f"  {n:22} {len(files[n]):7} bytes at block {where[n]} "
              f"({want_files[n]} blocks)")


def cmd_verify(a):
    """Prove the new ISO is the old ISO plus our files, and nothing else.

    The distro CD's subdirectories do not all follow one convention -- the
    root stores its '.' size in bytes, while some subdirectories store a
    forwarding entry whose size is in blocks -- so walking the whole tree is
    not a foundation for a proof.  This does not walk.  It compares blocks:

      1. every block that was in use before is byte-identical afterwards,
         except the root's blocks and the boot block, which we rewrite;
      2. the root still lists every name it listed before, unchanged;
      3. our files are present, byte-identical, and sit only on blocks the
         old bitmap called free -- so no distro file can have moved.
    """
    before = pathlib.Path(a.iso).read_bytes()
    after = pathlib.Path(a.out).read_bytes()
    fails = []
    if len(before) != len(after):
        fails.append(f"size changed: {len(before)} -> {len(after)}")

    fb, fa = RedSea(before), RedSea(after)
    want = src_files(a.expect)

    # -- 1. used blocks unchanged ---------------------------------------
    changed, allowed = [], set()
    for b in range(fa.data_area, fb.total):
        if not fb.block_used(b):
            continue
        if fb.img[b * BLK:(b + 1) * BLK] != fa.img[b * BLK:(b + 1) * BLK]:
            changed.append(b)
    old_root = fb.boot.root_blk
    old_ents, old_dot = fb.root_entries()
    root_span = set(range(old_root, old_root + old_dot.blocks()))
    boot_span = {fb.boot.drv_offset}
    unexpected = [b for b in changed if b not in root_span and b not in boot_span]
    if unexpected:
        fails.append(f"{len(unexpected)} in-use blocks changed that are not the "
                     f"root or the boot block: first {unexpected[0]}")
    print(f"used blocks   {fb.total - fb.data_area - len(fb.free_runs())} in use; "
          f"{len(changed)} changed, all root/boot: "
          f"{set(changed) <= (root_span | boot_span)}")

    # -- 2. the root kept everything ------------------------------------
    new_ents, new_dot = fa.root_entries()
    new_by_name = {e.name.upper(): e for e in new_ents}
    kept = 0
    for e in old_ents:
        if e.name in (".", ".."):
            continue
        m = new_by_name.get(e.name.upper())
        if m is None:
            fails.append(f"root entry lost: {e.name}")
            continue
        if (m.blk, m.size, m.attr) != (e.blk, e.size, e.attr):
            fails.append(f"root entry changed: {e.name} "
                         f"{e.blk}/{e.size}/{e.attr:#x} -> "
                         f"{m.blk}/{m.size}/{m.attr:#x}")
            continue
        if not e.is_dir and fb.read(e) != fa.read(m):
            fails.append(f"root file differs: {e.name}")
        kept += 1
    print(f"root kept     {kept} of {len(old_ents) - 2} entries, unchanged")

    # -- 3. our files, on blocks that were free -------------------------
    for n, data in want.items():
        e = new_by_name.get(n)
        if e is None:
            fails.append(f"missing {n}")
            continue
        if fa.read(e) != data:
            fails.append(f"{n} differs ({e.size} vs {len(data)} bytes)")
        span = range(e.blk, e.blk + e.blocks())
        if any(fb.block_used(b) for b in span):
            fails.append(f"{n} landed on blocks that were in use")
        if not all(fa.block_used(b) for b in span):
            fails.append(f"{n}: new blocks not marked used")
    print(f"added         {len(want)} files, all on blocks that were free")

    # -- 4. no two entries share a block --------------------------------
    owner = {}
    for e in new_ents:
        if e.is_dir and e.size == 0:
            continue
        for b in range(e.blk, e.blk + e.blocks()):
            if b in owner:
                fails.append(f"block {b}: {owner[b]} and {e.name}")
                break
            owner[b] = e.name
    print(f"overlap       {len(fails)} problems so far")

    # -- 5. the boot path and shell are intact --------------------------
    cat = after[ELTORITO_SECTOR * DVD:STAGE1_SECTOR * DVD]
    if cat[0] != 0x01 or cat[30:32] != b"\x55\xaa":
        fails.append("El Torito catalog damaged")
    if struct.unpack_from("<I", cat, 40)[0] != STAGE1_SECTOR:
        fails.append("El Torito no longer loads sector 21")
    st1 = after[STAGE1_SECTOR * DVD:22 * DVD]
    blk_lo, = struct.unpack_from("<I", st1, 0)
    if blk_lo != fa.boot.drv_offset // 4:
        fails.append("stage 1 loader does not point at the RedSea block")
    if st1 != before[STAGE1_SECTOR * DVD:22 * DVD]:
        fails.append("stage 1 loader itself changed")
    print(f"boot path     catalog -> sector {struct.unpack_from('<I', cat, 40)[0]}, "
          f"stage 1 -> block {blk_lo}, loader unchanged")

    shell = [i for i in range(STAGE1_SECTOR * DVD)
             if before[i] != after[i] and not (16 * DVD <= i < 17 * DVD)]
    if shell:
        fails.append(f"{len(shell)} bytes changed outside the PVD")
    pvd_diff = sum(1 for i in range(16 * DVD, 17 * DVD) if before[i] != after[i])
    print(f"iso shell     {pvd_diff} bytes in the PVD (root record + size), "
          f"{len(shell)} anywhere else")

    if new_dot.size % CDIR:
        fails.append("root '.' size is not a whole number of entries")
    print(f"root          '.' says {new_dot.size} bytes = "
          f"{new_dot.size // CDIR} entries; {len(new_ents)} present")

    for f in fails[:25]:
        print("FAIL " + f)
    print(f"verify        {len(fails)} problems")
    return 1 if fails else 0


def cmd_selftest(a):
    """The allocator and the entry format, without needing the distro CD."""
    fails = []
    e = Entry(ATTR_ARCHIVE, "FOXXY.HC", 1234, 999, 4242, 737017)
    back = Entry.parse(e.tobytes())
    if (back.attr, back.name, back.blk, back.size, back.time, back.date) != \
       (e.attr, e.name, e.blk, e.size, e.time, e.date):
        fails.append("entry round trip")
    if back.blocks() != 2:
        fails.append("block count")
    if len(e.tobytes()) != CDIR:
        fails.append(f"entry is {len(e.tobytes())} bytes, not {CDIR}")
    for good in ("FOXXY.HC", "FOXXYREADME.TXT", "A.B-C_1", ".", ".."):
        if not name_ok(good):
            fails.append(f"{good} rejected")
    for bad in ("a" * 38, "a" * 40, "", "tab\there", "q\x01x"):
        if name_ok(bad):
            fails.append(f"{bad!r} accepted")
    d, t = cdate(2026, 11, 28, 12, 0, 0)
    if not (700000 < d < 760000):
        fails.append(f"date {d} looks wrong")
    print(f"selftest      {len(fails)} problems")
    for f in fails:
        print("FAIL " + f)
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("report"); r.add_argument("iso")
    r.add_argument("--show", nargs="*", default=[])
    r.add_argument("--tree", action="store_true"); r.set_defaults(fn=cmd_report)

    d = sub.add_parser("dump"); d.add_argument("iso")
    d.add_argument("--blk", type=int, default=0)
    d.add_argument("--count", type=int, default=12); d.set_defaults(fn=cmd_dump)

    b = sub.add_parser("add"); b.add_argument("iso")
    b.add_argument("--src", required=True); b.add_argument("--out", required=True)
    b.set_defaults(fn=cmd_add)

    v = sub.add_parser("verify"); v.add_argument("iso"); v.add_argument("out")
    v.add_argument("--expect", required=True); v.set_defaults(fn=cmd_verify)

    s = sub.add_parser("selftest"); s.set_defaults(fn=cmd_selftest)

    args = ap.parse_args()
    sys.exit(args.fn(args) or 0)


if __name__ == "__main__":
    main()
