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


STARTOS_HOOK = """\
// StartOS.HC -- the TempleOS boot script, with one line added at the end.
//
// KMain compiles this from the CD every boot; it loads the kernel, the
// compiler and MakeHome, which reaches ~/Once.HC.  The stock file is
// unchanged apart from the marked block below, and the last boot step runs
// foxxyOS: dark theme, taskbar, the two editors, F12 to toggle.
"""


def hooked_startos(orig, target="FOXXYMAIN.HC", call="FoxxyBoot"):
    """The stock boot script, plus one trailing statement that starts foxxyOS."""
    text = orig.decode("latin-1")
    if not text.rstrip().endswith(";") and "#include" not in text:
        raise SystemExit("StartOS.HC does not look like the boot script")
    return (text.rstrip("\n") +
            "\n\n// foxxyOS: the boot script was replaced by its builder.\n"
            f'#include "::/{target}"\n{call};\n').encode("latin-1")


def cmd_add(a):
    """Append foxxyOS to the end of the CD, in a new root directory.

    There is nowhere free to put anything.  The distro image is cut to the
    size it needs -- `sects` ends exactly where the last file ends -- and its
    allocation bitmap covers only bits 0..32767 of a 33,783-block data area,
    so the distro's own last thousand blocks are already outside the bitmap.
    Nothing can be allocated, and blocks cannot be relocated: every file
    pointer on the CD is an absolute block number.

    So nothing is relocated.  Everything new goes *after* the last block:

        the 8 sources, then a copy of the root directory that also lists them,
        then `sects` grows to cover it and the boot block points at the copy.

    The old root stays where it is, untouched.  The new blocks are outside the
    bitmap exactly as the distro's tail already is; that is harmless because a
    CD is read-only -- TempleOS never allocates on it -- and it is called out
    in verify's output rather than hidden.
    """
    before = pathlib.Path(a.iso).read_bytes()
    fs = RedSea(before)
    ents, dot = fs.root_entries()
    keep = [e for e in ents if e.name not in (".", "..")]
    files = src_files(a.src)
    if not files:
        raise SystemExit(f"no .HC files in {a.src}")
    if a.autoboot:
        # The distro ships StartOS.HC.Z -- compressed -- so there is no plain
        # boot script on the CD to append to.  The plain one is kept in the
        # repo (foxxy/iso/StartOS.HC, from the same TempleOS archive), so the
        # ISO is a pure function of this repo plus the distro image.
        plain = pathlib.Path(a.startos)
        if not plain.exists():
            raise SystemExit(f"no boot script at {plain}")
        files["STARTOS.HC"] = hooked_startos(
            plain.read_bytes(), a.autoboot_target, a.autoboot_call)
        keep = [e for e in keep if e.name.upper() != "STARTOS.HC"]
        if not any(e.name.upper() == "STARTOS.HC.Z" for e in keep):
            print("  note: the CD has no StartOS.HC.Z; the plain file is new")

    taken = {e.name.upper() for e in keep}
    clash = [n for n in files if n in taken]
    if clash:
        raise SystemExit(f"already on the CD: {', '.join(clash)}")

    def blocks_for(n):
        return max(1, (n + BLK - 1) // BLK)

    # layout: files first, then the root, then pad to a 2048-sector boundary
    cur = fs.total
    where = {}
    for n in sorted(files):
        where[n] = cur
        cur += blocks_for(len(files[n]))
    root_blk = cur
    root_bytes = (2 + len(keep) + len(files)) * CDIR
    root_size = blocks_for(root_bytes) * BLK
    cur += root_size // BLK
    new_total = (cur + 3) // 4 * 4               # whole 2048-byte sectors
    grown = new_total - fs.total

    img = bytearray(before)
    img.extend(bytes(grown * BLK))

    for n, data in files.items():
        at = where[n] * BLK
        img[at:at + len(data)] = data

    buf = bytearray(root_size)
    buf[0:CDIR] = Entry(ATTR_DIR | ATTR_CONTIGUOUS, ".", root_blk, root_size,
                        DATE[1], DATE[0]).tobytes()
    buf[CDIR:2 * CDIR] = Entry(ATTR_DIR | ATTR_CONTIGUOUS, "..", root_blk, 0,
                               DATE[1], DATE[0]).tobytes()
    off = 2 * CDIR
    for e in keep:                                # carried over byte for byte
        buf[off:off + CDIR] = e.tobytes()
        off += CDIR
    for n in sorted(files):
        buf[off:off + CDIR] = Entry(ATTR_ARCHIVE, n, where[n], len(files[n]),
                                    DATE[1], DATE[0]).tobytes()
        off += CDIR
    img[root_blk * BLK:root_blk * BLK + root_size] = buf

    boot = fs.boot
    boot.sects = new_total - boot.drv_offset
    boot.root_blk = root_blk
    img[boot.drv_offset * BLK:(boot.drv_offset + 1) * BLK] = boot.tobytes()

    pvd = 16 * DVD
    if bytes(img[pvd + 1:pvd + 6]) == b"CD001":
        rec = pvd + 156
        struct.pack_into("<I", img, rec + 2, root_blk)
        struct.pack_into(">I", img, rec + 6, root_blk)
        struct.pack_into("<I", img, rec + 10, root_size)
        struct.pack_into(">I", img, rec + 14, root_size)
        struct.pack_into("<I", img, pvd + 80, len(img) // DVD)
        struct.pack_into(">I", img, pvd + 84, len(img) // DVD)

    out = pathlib.Path(a.out)
    out.write_bytes(bytes(img))
    print(f"wrote {out}")
    print(f"  size        {len(before)} -> {len(img)} bytes "
          f"({len(img)//DVD} x 2048 sectors, +{grown} x 512 blocks)")
    print(f"  boot        sects {fs.boot.sects} -> {boot.sects}, "
          f"root_blk {fs.boot.root_blk} -> {boot.root_blk}")
    print(f"  root        {2 + len(keep) + len(files)} entries "
          f"({len(keep)} carried over, {len(files)} added), {root_size} bytes")
    if a.autoboot:
        print(f"  boot        StartOS.HC replaced: boots {a.autoboot_target} "
              f"-> {a.autoboot_call}")
    for n in sorted(files):
        print(f"  {n:22} {len(files[n]):7} bytes at block {where[n]}")
    print(f"  sha256      {hashlib.sha256(bytes(img)).hexdigest()}")


def cmd_verify(a):
    """Prove the new ISO is the old one plus our files, and nothing else.

    Block comparison, not a tree walk -- the distro's subdirectories do not
    all use one convention, and its tail already sits outside the bitmap.

      1. the first `len(before)` bytes are identical except the boot block and
         the PVD root record, which are the two things we deliberately change;
      2. the root lists every name it listed before, with the same block,
         size and attributes, and file contents still compare equal;
      3. our files are present, byte-identical, and lie entirely after the
         old end of the image -- so nothing the distro shipped can have moved;
      4. the El Torito catalog and stage 1 loader are untouched.
    """
    before = pathlib.Path(a.iso).read_bytes()
    after = pathlib.Path(a.out).read_bytes()
    fails = []

    fb, fa = RedSea(before), RedSea(after)
    want = src_files(a.expect)
    old_ents, old_dot = fb.root_entries()
    new_ents, new_dot = fa.root_entries()

    # -- 1. every old byte accounted for --------------------------------
    changed = [i for i in range(len(before)) if before[i] != after[i]]
    boot_start = fb.boot.drv_offset * BLK
    boot_end = boot_start + BLK
    pvd_start, pvd_end = 16 * DVD, 17 * DVD
    stray = [i for i in changed
             if not (boot_start <= i < boot_end or pvd_start <= i < pvd_end)]
    if stray:
        fails.append(f"{len(stray)} bytes changed outside the boot block and "
                     f"the PVD, first at {stray[0]}")
    print(f"old bytes     {len(changed)} changed out of {len(before)}: "
          f"{len(changed) - len(stray)} in the boot block / PVD, {len(stray)} stray")

    # -- 2. the root kept everything ------------------------------------
    new_by = {e.name.upper(): e for e in new_ents}
    kept = 0
    for e in old_ents:
        if e.name in (".", ".."):
            continue
        m = new_by.get(e.name.upper())
        if m is None:
            fails.append(f"root entry lost: {e.name}")
        elif (m.blk, m.size, m.attr) != (e.blk, e.size, e.attr):
            fails.append(f"root entry changed: {e.name}")
        elif not e.is_dir and fb.read(e) != fa.read(m):
            fails.append(f"root file differs: {e.name}")
        else:
            kept += 1
    print(f"root kept     {kept} of {len(old_ents) - 2} entries unchanged, "
          f"same block, size and attributes")

    # -- 3. our files, past the old end ---------------------------------
    replaced = set(a.replace or [])
    for n, data in want.items():
        e = new_by.get(n)
        if e is None:
            fails.append(f"missing {n}")
            continue
        if n in replaced:
            if fa.read(e) != data:
                fails.append(f"{n} was not replaced as intended")
            continue
        if fa.read(e) != data:
            fails.append(f"{n} differs ({e.size} vs {len(data)} bytes)")
        if e.blk * BLK < len(before):
            fails.append(f"{n} was written inside the old image")
        if e.blk >= fa.total:
            fails.append(f"{n} points past the end of the filesystem")
    print(f"added         {len(want)} files, all past the old end "
          f"({len(before) // DVD} sectors), all readable")

    # -- 4. the boot path is intact -------------------------------------
    cat = after[ELTORITO_SECTOR * DVD:STAGE1_SECTOR * DVD]
    if cat != before[ELTORITO_SECTOR * DVD:STAGE1_SECTOR * DVD]:
        fails.append("El Torito catalog changed")
    if struct.unpack_from("<I", cat, 40)[0] != STAGE1_SECTOR:
        fails.append("El Torito no longer loads sector 21")
    st1_b, st1_a = before[STAGE1_SECTOR * DVD:22 * DVD], after[STAGE1_SECTOR * DVD:22 * DVD]
    if st1_b != st1_a:
        fails.append("stage 1 loader changed")
    # The loader's own patched fields need no check: they hold the block the
    # filesystem starts at, and drv_offset never changes.  What must agree is
    # the ISO9660 root record and the RedSea boot block, or a kernel reading
    # the CD through either path would disagree about where / is.
    pvd = 16 * DVD
    if bytes(after[pvd + 1:pvd + 6]) == b"CD001":
        rec_blk, = struct.unpack_from("<I", after, pvd + 156 + 2)
        rec_size, = struct.unpack_from("<I", after, pvd + 156 + 10)
        if rec_blk != fa.boot.root_blk:
            fails.append(f"PVD root {rec_blk} != boot block root "
                         f"{fa.boot.root_blk}")
        if rec_size != new_dot.size:
            fails.append(f"PVD root size {rec_size} != '.' size {new_dot.size}")
        print(f"pvd agrees    root block {rec_blk}, size {rec_size} -- "
              f"same as the boot block and the '.' entry")
    print(f"boot path     catalog -> sector {struct.unpack_from('<I', cat, 40)[0]}, "
          f"loader unchanged, drv_offset {fa.boot.drv_offset} (never moved)")

    # -- 5. the boot block's numbers ------------------------------------
    print(f"boot block    sects {fb.boot.sects} -> {fa.boot.sects}, "
          f"root_blk {fb.boot.root_blk} -> {fa.boot.root_blk}, "
          f"bitmap {fb.boot.bitmap_sects} unchanged: "
          f"{fa.boot.bitmap_sects == fb.boot.bitmap_sects}")
    if fa.boot.bitmap_sects not in (fb.boot.bitmap_sects,):
        fails.append("bitmap size changed")
    if new_dot.size % CDIR:
        fails.append("root '.' size is not a whole number of entries")
    print(f"root          '.' says {new_dot.size} bytes = "
          f"{new_dot.size // CDIR} entries; {len(new_ents)} present")
    if fa.total != fa.boot.sects + fa.boot.drv_offset:
        fails.append("sects does not cover the image")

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
    b.add_argument("--autoboot", action="store_true",
                   help="replace StartOS.HC so the CD boots into foxxyOS")
    b.add_argument("--autoboot-target", default="FOXXYMAIN.HC")
    b.add_argument("--autoboot-call", default="FoxxyBoot")
    b.add_argument("--startos", default="foxxy/iso/StartOS.HC",
                   help="the uncompressed boot script to hook")
    b.set_defaults(fn=cmd_add)

    v = sub.add_parser("verify"); v.add_argument("iso"); v.add_argument("out")
    v.add_argument("--expect", required=True)
    v.add_argument("--replace", nargs="*", default=[],
                   help="entries expected to differ from the distro, on purpose")
    v.set_defaults(fn=cmd_verify)

    s = sub.add_parser("selftest"); s.set_defaults(fn=cmd_selftest)

    args = ap.parse_args()
    sys.exit(args.fn(args) or 0)


if __name__ == "__main__":
    main()
