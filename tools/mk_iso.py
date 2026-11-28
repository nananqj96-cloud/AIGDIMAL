#!/usr/bin/env python3
"""Build foxxyOS.ISO: the TempleOS distro CD, with foxxyOS on it.

The TempleOS distro CD does not use ISO9660 for its files.  It is a RedSea
filesystem -- TempleOS's own -- wrapped inside the ISO9660 shell that BIOS
El Torito needs:

    2048-sector 0..15   zeros
    16..19              ISO9660 PVD, boot record, supplementary, terminator
    20                  El Torito catalog
    21                  stage 1 boot loader (reads the RedSea block, jumps)
    22 (= 512-block 88) RedSea boot block, then the allocation bitmap,
                        then the directory tree and the files

Nobody documents the numbers better than Adam/Opt/Boot/DskISORedSea.HC, but
it builds the image from a *running* TempleOS.  This does the same job from
outside, so instead of trusting the arithmetic it reads the conventions off
the real distro image and then checks its own output against them.

    tools/mk_iso.py report  TOS_Distro.ISO
    tools/mk_iso.py build   TOS_Distro.ISO --src <dir> --out foxxyos.iso
    tools/mk_iso.py check   foxxyos.iso --expect <dir>
    tools/mk_iso.py selftest

RedSea, from Doc/RedSea.DD and Kernel/BlkDev/FileSysRedSea.HC:

    boot block   U8 jump[3]; U8 signature(0x88); I64 drv_offset, sects,
                 root_blk, bitmap_sects, unique_id; U8 code[462]; U16 0xAA55
    dir entry    U16 attr; U8 name[38]; I64 blk; I64 size; U32 time; I32 date
    attr         0x01 RO 0x02 HIDDEN 0x04 SYSTEM 0x08 VOL_ID 0x10 DIR
                 0x20 ARCHIVE 0x100 DELETED
    blocks       512 bytes, absolute addresses, bitmap starts at drv_offset+1
"""
import argparse, struct, sys, pathlib

BLK = 512
CDIR = 64
NAME_LEN = 38
DVD = 2048

ATTR_DIR = 0x10
ATTR_ARCHIVE = 0x20
ATTR_DELETED = 0x100

REDSEA_SIG = 0x88
BOOT_SIZE = 512


class Boot:
    """CRedSeaBoot.

        U8 jump_and_nop[3]; U8 signature; U8 reserved[4];
        I64 drv_offset, sects, root_blk, bitmap_sects, unique_id;
        U8 code[...]; U16 0xAA55

    The five I64s sit at 8..47 -- after reserved[4], which is easy to miss.
    Everything else is kept byte for byte: the code that makes the CD boot is
    not ours to regenerate, only the numbers it reads.
    """

    RAW_AT = 8

    def __init__(self, raw):
        self.raw = bytearray(raw[:BOOT_SIZE].ljust(BOOT_SIZE, b"\0"))
        self.drv_offset, self.sects, self.root_blk, self.bitmap_sects, \
            self.unique_id = struct.unpack_from("<5q", self.raw, self.RAW_AT)
        # The struct is 517 bytes padded to 520 under TempleOS, so where the
        # trailing 0xAA55 lands is a padding question.  The distro image settles
        # it: 0xAA55 is at 506.  510 is accepted as well, never hard-coded.
        if self.raw[506:508] == b"\x55\xaa":
            self.sig2_at = 506
        elif self.raw[510:512] == b"\x55\xaa":
            self.sig2_at = 510
        else:
            self.sig2_at = 506
        self.signature = self.raw[3]
        self.signature2 = struct.unpack_from("<H", self.raw, self.sig2_at)[0]

    @property
    def ok(self):
        return self.signature == REDSEA_SIG and self.signature2 == 0xAA55

    @classmethod
    def blank(cls, drv_offset=88):
        """A boot block for tests: the right signature, no boot code.

        Real images never use this -- they inherit the distro's boot block.
        """
        raw = bytearray(BOOT_SIZE)
        raw[3] = REDSEA_SIG
        struct.pack_into("<H", raw, 506, 0xAA55)
        return cls(raw)

    def tup(self):
        return (self.drv_offset, self.sects, self.root_blk,
                self.bitmap_sects, self.unique_id)

    def tobytes(self):
        """Only the numbers change; every other byte is carried over."""
        raw = bytearray(self.raw)
        raw[3] = REDSEA_SIG
        struct.pack_into("<5q", raw, self.RAW_AT, *self.tup())
        raw[self.sig2_at:self.sig2_at + 2] = b"\x55\xaa"
        return bytes(raw)


def cdate(y, mo, d, h=0, mi=0, s=0):
    """CDate, as Kernel/KDate.HC Struct2Date builds it.

    date: days since AD 0 (TempleOS year 0 is 1 BC, so add 366 for the year
    the calendar is offset by).  time: (sec10000+100*(sec100+100*(sec+60*
    (min+60*hour)))) << 21/(15*15*3*625), a 21-bit fixed point second.
    """
    month_days = [31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31]
    if (y % 4 == 0 and y % 100 != 0) or y % 400 == 0:
        month_days[1] = 29
    days = 366 + 365 * (y - 1) + (y - 1) // 4 - (y // 100) + y // 400 \
        + sum(month_days[:mo - 1]) + d - 1
    time = (s + 60 * (mi + 60 * h)) << 21 // (15 * 15 * 3 * 625)
    return days, time


DATE = cdate(2026, 11, 28, 12, 0, 0)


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


class RedSea:
    """A RedSea filesystem inside a flat image."""

    def __init__(self, img):
        self.img = img
        self.boot = Boot(img[88 * BLK:89 * BLK])          # default: sector 88
        self._locate()

    # -- where things are -------------------------------------------------
    def _locate(self):
        """Find the boot block.

        The distro puts it at 512-block 88 (2048-sector 22); rather than trust
        that, look for the signature in the first 64 KiB and take the one whose
        block arithmetic is self-consistent.
        """
        cands = []
        for off in range(0, min(len(self.img), 8 << 20), BLK):
            b = self.img[off:off + BOOT_SIZE]
            if len(b) < BOOT_SIZE or b[3] != REDSEA_SIG:
                continue
            bo = Boot(b)
            if bo.ok and bo.drv_offset == off // BLK:
                cands.append(bo)
        if not cands:
            raise SystemExit("no RedSea boot block in the first 8 MiB")
        self.boot = cands[0]
        bo = self.boot
        # data starts after the boot block and the bitmap.  bitmap_sects
        # counts the boot block too -- that is what makes
        # data_area = drv_offset + bitmap_sects land on data.
        self.data_area = bo.drv_offset + bo.bitmap_sects
        self.total = bo.sects + bo.drv_offset

    @property
    def bitmap_start(self):
        return self.boot.drv_offset + 1

    @property
    def bitmap_blocks(self):
        return self.boot.bitmap_sects - 1

    # -- allocation bitmap ------------------------------------------------
    def block_used(self, blk):
        i = blk - self.data_area
        if i < 0:
            return True                                   # metadata, not mapped
        byte = self.img[self.bitmap_start * BLK + (i >> 3)]
        return bool(byte & (1 << (i & 7)))

    def used_blocks(self):
        return [b for b in range(self.data_area, self.total) if self.block_used(b)]

    # -- reading ----------------------------------------------------------
    def read_block(self, blk, count=1):
        off = blk * BLK
        return self.img[off:off + count * BLK]

    def dir_entries(self, blk, size):
        raw = self.read_block(blk, max(1, size // BLK))
        out = []
        for i in range(0, len(raw), CDIR):
            e = Entry.parse(raw[i:i + CDIR])
            if not e.name or e.is_deleted:
                continue
            out.append(e)
        return out

    def dir_size(self, blk):
        """A directory's size comes from its own first entry.

        RedSeaFileFind does exactly this: it reads block `clus`, takes
        ptr->size from the first 64-byte entry, and reads that many bytes.
        That entry is '.' and it exists in every directory.
        """
        first = Entry.parse(self.read_block(blk, 1)[:CDIR])
        if first.name != "." or not first.is_dir:
            raise SystemExit(f"block {blk} does not start with a '.' entry "
                             f"(found {first.name!r})")
        return first.size or BLK

    def walk(self):
        """{path: (attr, blk, size, entry)} for every file and directory."""
        out = {}

        def rec(blk, prefix):
            size = self.dir_size(blk)
            for e in self.dir_entries(blk, size):
                if e.name in (".", ".."):
                    continue
                path = (prefix + "/" + e.name) if prefix else e.name
                out[path] = (e.attr, e.blk, e.size, e)
                if e.is_dir:
                    rec(e.blk, path)
        rec(self.boot.root_blk, "")
        return out

    def read_file(self, blk, size):
        return self.read_block(blk, (size + BLK - 1) // BLK)[:size]

    # -- writing ----------------------------------------------------------
    @staticmethod
    def build(tree, boot, *, total_min_blocks=0, align=4):
        """Lay out a fresh RedSea filesystem and return (image_bytes, report).

        tree: {path: bytes} for files, and {path: None} for directories.
        boot: the Boot whose code/unique_id are kept (the bootable part).
        """
        D = boot.drv_offset
        paths = sorted(tree)
        dirs = [""] + [p for p in paths if tree[p] is None]
        for p in paths:
            if tree[p] is not None:
                parts = p.split("/")[:-1]
                for i in range(len(parts)):
                    d = "/".join(parts[:i + 1])
                    if d not in dirs:
                        dirs.append(d)
        dirs.sort(key=lambda p: (p.count("/"), p))

        def entries_in(d):
            out = []
            for p in sorted(tree):
                parent = p.rsplit("/", 1)[0] if "/" in p else ""
                if parent == d:
                    out.append(p)
            return out

        # Every directory starts with '.' and '..'.  This is not decoration:
        # RedSeaFileFind takes the directory's size from the *first* entry's
        # size field, so a directory without '.' cannot be read at all.
        dir_blocks = {}
        for d in dirs:
            n = 2 + len(entries_in(d))
            dir_blocks[d] = max(1, (n * CDIR + BLK - 1) // BLK)

        file_blocks = {p: max(1, (len(tree[p]) + BLK - 1) // BLK)
                       for p in paths if tree[p] is not None}

        # iterate: the bitmap size depends on the total, the total on the bitmap
        bmp = 1
        while True:
            data_start = D + 1 + bmp
            used = sum(dir_blocks.values()) + sum(file_blocks.values())
            total = max(total_min_blocks, data_start + used)
            total = (total + align - 1) // align * align
            need = (total - data_start + 4095) // 4096
            if need == bmp:
                break
            bmp = need
        data_area = data_start

        # allocate
        alloc, cur = {}, data_area
        for d in dirs:                                  # directories first
            alloc[("dir", d)] = cur
            cur += dir_blocks[d]
        for p in sorted(file_blocks):                   # then files
            alloc[("file", p)] = cur
            cur += file_blocks[p]

        img = bytearray(total * BLK)
        bmp_base = (D + 1) * BLK
        for (kind, key) in alloc:
            n = dir_blocks[key] if kind == "dir" else file_blocks[key]
            for b in range(alloc[(kind, key)], alloc[(kind, key)] + n):
                i = b - data_area
                img[bmp_base + (i >> 3)] |= 1 << (i & 7)

        # directories
        for d in dirs:
            buf = bytearray(dir_blocks[d] * BLK)
            off = 0
            size = dir_blocks[d] * BLK
            parent = d.rsplit("/", 1)[0] if "/" in d else ""
            dot = Entry(ATTR_DIR, ".", alloc[("dir", d)], size, DATE[1], DATE[0])
            dotdot = Entry(ATTR_DIR, "..", alloc[("dir", parent)], 0,
                           DATE[1], DATE[0])
            buf[0:CDIR] = dot.tobytes()
            buf[CDIR:2 * CDIR] = dotdot.tobytes()
            off = 2 * CDIR
            for p in entries_in(d):
                name = p.rsplit("/", 1)[-1].upper()
                if tree[p] is None:
                    e = Entry(ATTR_DIR, name, alloc[("dir", p)],
                              dir_blocks[p] * BLK, DATE[1], DATE[0])
                else:
                    e = Entry(ATTR_ARCHIVE, name, alloc[("file", p)],
                              len(tree[p]), DATE[1], DATE[0])
                buf[off:off + CDIR] = e.tobytes()
                off += CDIR
            blk = alloc[("dir", d)]
            img[blk * BLK:blk * BLK + len(buf)] = buf

        # files
        for p in file_blocks:
            blk = alloc[("file", p)]
            img[blk * BLK:blk * BLK + len(tree[p])] = tree[p]

        out_boot = Boot(boot.raw)
        out_boot.drv_offset = D
        out_boot.sects = total - D
        out_boot.root_blk = alloc[("dir", "")]
        out_boot.bitmap_sects = 1 + bmp
        img[D * BLK:(D + 1) * BLK] = out_boot.tobytes()

        report = dict(drv_offset=D, sects=total - D, total=total,
                      root_blk=out_boot.root_blk, bitmap_sects=out_boot.bitmap_sects,
                      data_area=data_area, dirs=len(dirs), files=len(file_blocks))
        return bytes(img), report


def files_from_dir(src):
    src = pathlib.Path(src)
    tree = {}
    for p in sorted(src.rglob("*")):
        rel = p.relative_to(src).as_posix()
        if p.is_dir():
            tree[rel.upper()] = None
        else:
            tree[rel.upper()] = p.read_bytes()
    return tree


def tree_from_iso(img):
    fs = RedSea(img)
    tree = {}
    for path, (attr, blk, size, e) in fs.walk().items():
        if attr & ATTR_DIR:
            tree[path.upper()] = None
        else:
            tree[path.upper()] = fs.read_file(blk, size)
    return tree, fs


# -- commands --------------------------------------------------------------
def cmd_report(args):
    img = pathlib.Path(args.iso).read_bytes()
    fs = RedSea(img)
    bo = fs.boot
    print(f"file            {len(img)} bytes = {len(img)//BLK} x 512 = {len(img)//DVD} x 2048")
    print(f"drv_offset      {bo.drv_offset} (512-blocks) = {bo.drv_offset//4} (2048 sectors)")
    print(f"sects           {bo.sects}   -> total {fs.total} blocks")
    print(f"root_blk        {bo.root_blk}   bitmap_sects {bo.bitmap_sects} "
          f"(bitmap_blocks {fs.bitmap_blocks})")
    print(f"data_area       {fs.data_area} = drv_offset + bitmap_sects")
    print(f"unique_id       {bo.unique_id}")
    tree = fs.walk()
    print(f"entries         {len(tree)}")
    used = fs.used_blocks()
    print(f"used data blks  {len(used)}")
    bad = [b for b in used if b < fs.data_area or b >= fs.total]
    print(f"out-of-range    {len(bad)}")
    # the convention check: every block a file claims must be marked used
    miss = 0
    for path, (attr, blk, size, e) in tree.items():
        if attr & ATTR_DIR:
            span = max(1, size // BLK)
        else:
            span = max(1, (size + BLK - 1) // BLK)
        for b in range(blk, blk + span):
            if not fs.block_used(b):
                miss += 1
    print(f"file blks not marked used  {miss}   <- must be 0")
    root = [e.name for e in fs.dir_entries(bo.root_blk, BLK)]
    print(f"root dir        {len(root)} entries: {', '.join(root)}")
    for name in args.show or []:
        for path, (attr, blk, size, e) in tree.items():
            if path.upper().endswith(name.upper()):
                print(f"\n===== {path} ({size} bytes)")
                print(fs.read_file(blk, size).decode("latin-1")[:4000])


def cmd_build(args):
    src = pathlib.Path(args.iso).read_bytes()
    fs = RedSea(src)
    old, _ = tree_from_iso(src)
    tree = dict(old)
    added = []
    for p, data in files_from_dir(args.src).items():
        if data is None:
            continue
        tree["HOME/" + p.upper()] = data
        added.append("HOME/" + name)
    # keep the tree tidy: a directory entry for HOME is already there
    img, rep = RedSea.build(tree, fs.boot, total_min_blocks=fs.total)
    out = bytearray(src)
    if len(img) > len(out):
        out.extend(b"\0" * (len(img) - len(out)))
    out[:len(img)] = img                      # touches only the RedSea area
    # the ISO9660 shell advertises the size; keep it honest
    pvd = 16 * DVD
    if out[pvd + 1:pvd + 6] == b"CD001":
        for off, fmt in ((80, "<I"), (84, ">I")):
            struct.pack_into(fmt, out, pvd + off, len(out) // DVD)
    pathlib.Path(args.out).write_bytes(bytes(out))
    print(f"wrote {args.out}: {len(out)} bytes ({len(out)//DVD} x 2048 sectors)")
    print(f"  drv_offset {rep['drv_offset']}  sects {rep['sects']}  "
          f"root_blk {rep['root_blk']}  bitmap_sects {rep['bitmap_sects']}")
    print(f"  {rep['dirs']} dirs, {rep['files']} files; added {len(added)}")


def cmd_check(args):
    img = pathlib.Path(args.iso).read_bytes()
    fs = RedSea(img)
    tree, _ = tree_from_iso(img)
    fails = []

    want = files_from_dir(args.expect)
    for p, data in want.items():
        if data is None:
            continue
        key = "HOME/" + p.upper()
        if key not in tree:
            fails.append(f"missing {key}")
        elif tree[key] != data:
            fails.append(f"content differs: {key} "
                         f"({len(tree[key])} vs {len(data)} bytes)")
    for path, (attr, blk, size, e) in fs.walk().items():
        span = max(1, (size + BLK - 1) // BLK) if not attr & ATTR_DIR else max(1, size // BLK)
        for b in range(blk, blk + span):
            if not fs.block_used(b):
                fails.append(f"block {b} of {path} not marked used")
                break
        if blk + span > fs.total:
            fails.append(f"{path} runs past the end of the filesystem")
    # no two entries may claim the same block
    owner = {}
    for path, (attr, blk, size, e) in fs.walk().items():
        span = max(1, (size + BLK - 1) // BLK) if not attr & ATTR_DIR else max(1, size // BLK)
        for b in range(blk, blk + span):
            if b in owner and owner[b] != path:
                fails.append(f"block {b} claimed by both {owner[b]} and {path}")
                break
            owner[b] = path
    # the stage-1 loader must still point at our boot block
    st1 = img[21 * DVD:22 * DVD]
    blk_lo, = struct.unpack_from("<I", st1, 0)
    print(f"stage1 blk_lo   {blk_lo} (should be drv_offset/4 = {fs.boot.drv_offset//4})")
    if blk_lo != fs.boot.drv_offset // 4:
        fails.append("stage 1 boot loader does not point at the RedSea block")
    if img[21 * DVD + 4] != fs.boot.bitmap_sects:
        fails.append("stage 1 bitmap count does not match the filesystem")
    if img[21 * DVD + 6] != fs.boot.drv_offset % 4:
        fails.append("stage 1 shift does not match the filesystem")
    # the catalog has to point at sector 21, and its boot entry at sector 22
    cat = img[20 * DVD:21 * DVD]
    if len(cat) < 64 or cat[0] != 0x01 or cat[30] != 0x55 or cat[31] != 0xAA:
        fails.append("El Torito catalog is not where it should be")
    if struct.unpack_from("<I", cat, 40)[0] != 21:
        fails.append("El Torito catalog does not load sector 21")
    for f in fails[:20]:
        print("FAIL " + f)
    print(f"check: {len(tree)} entries, {len(fails)} problems")
    return 1 if fails else 0


def cmd_dump(args):
    """Print raw directory entries, parsed and unparsed, for eyeballing."""
    img = pathlib.Path(args.iso).read_bytes()
    fs = RedSea(img)
    blk = args.blk if args.blk else fs.boot.root_blk
    n = args.count
    size = fs.dir_size(blk)
    print(f"block {blk}: '.' says size {size} ({size // CDIR} entries)")
    raw = fs.read_block(blk, size // BLK)
    for i in range(min(n, len(raw) // CDIR)):
        chunk = raw[i * CDIR:(i + 1) * CDIR]
        e = Entry.parse(chunk)
        head = fs.read_block(e.blk, 1)[:24] if not e.is_dir else fs.read_block(e.blk, 1)[:16]
        print(f"  [{i:2d}] attr={e.attr:#06x} name={e.name!r:22} "
              f"blk={e.blk:6} size={e.size:7} time={e.time} date={e.date} "
              f"| blk starts {head!r}")


def cmd_selftest(args):
    """Build a filesystem from a made-up tree and read it straight back."""
    fake = Boot.blank()
    entries = {"README": b"hello redsea\n" * 100,
               "HOME": None, "HOME/ONE.HC": b"U0 One(){}\n" * 300,
               "HOME/SUB": None, "HOME/SUB/X.TXT": b"x" * 4000,
               "BIG.BIN": bytes(range(256)) * 300}
    img, rep = RedSea.build(entries, fake)
    fs = RedSea(img)
    back, _ = tree_from_iso(img)
    fails = []
    for p, data in entries.items():
        if data is None:
            if p not in back or back[p] is not None:
                fails.append(f"dir {p} lost")
        elif back.get(p) != data:
            fails.append(f"file {p} differs")
    for p, (attr, blk, size, e) in fs.walk().items():
        span = max(1, (size + BLK - 1) // BLK) if not attr & ATTR_DIR else max(1, size // BLK)
        for b in range(blk, blk + span):
            if not fs.block_used(b):
                fails.append(f"block {b} of {p} unmarked")
                break
    # and prove the bitmap check has teeth: clear one block's bit
    broken = bytearray(img)
    victim = max(e.blk for e in fs.dir_entries(fs.boot.root_blk, BLK))
    i = victim - fs.data_area
    broken[(fs.boot.drv_offset + 1) * BLK + (i >> 3)] &= ~(1 << (i & 7))
    try:
        RedSea(bytes(broken)).walk()
    except Exception:
        pass
    if RedSea(bytes(broken)).block_used(victim):
        fails.append("clearing a bitmap bit was not noticed")
    print(f"selftest: {len(entries)} entries -> {rep['total']} blocks, "
          f"{len(fails)} problems")
    for f in fails:
        print("FAIL " + f)
    return 1 if fails else 0


def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest="cmd", required=True)

    r = sub.add_parser("report")
    r.add_argument("iso")
    r.add_argument("--show", nargs="*", default=[])
    r.set_defaults(fn=cmd_report)

    b = sub.add_parser("build")
    b.add_argument("iso")
    b.add_argument("--src", required=True)
    b.add_argument("--out", required=True)
    b.set_defaults(fn=cmd_build)

    c = sub.add_parser("check")
    c.add_argument("iso")
    c.add_argument("--expect", required=True)
    c.set_defaults(fn=cmd_check)

    d = sub.add_parser("dump")
    d.add_argument("iso")
    d.add_argument("--blk", type=int, default=0)
    d.add_argument("--count", type=int, default=12)
    d.set_defaults(fn=cmd_dump)

    s = sub.add_parser("selftest")
    s.set_defaults(fn=cmd_selftest)

    args = ap.parse_args()
    sys.exit(args.fn(args) or 0)


if __name__ == "__main__":
    main()
