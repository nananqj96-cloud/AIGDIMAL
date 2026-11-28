"""Run a boot sector in a software 8086 and photograph the screen.

Verifying a boot sector by eye means booting a VM, which is a minute per try.
This executes the real sector in unicorn with a minimal BIOS: INT 10h teletype
into a VGA text buffer at 0xB8000, INT 1Ah ticking, INT 16h keys, INT 13h reads
answered from a disk image. It prints what the screen would show.

Not a full emulator and not used by the build: a development tool, so that a
mistake in the picture code is caught here instead of in a VM.
"""
import struct
import sys

try:
    from unicorn import (Uc, UC_ARCH_X86, UC_MODE_16, UcError,
                         UC_HOOK_INTR, UC_HOOK_CODE)
    from unicorn.x86_const import (UC_X86_REG_AX, UC_X86_REG_BX, UC_X86_REG_CX,
                                   UC_X86_REG_DX, UC_X86_REG_SI, UC_X86_REG_DI,
                                   UC_X86_REG_BP, UC_X86_REG_DS, UC_X86_REG_ES,
                                   UC_X86_REG_AH, UC_X86_REG_AL,
                                   UC_X86_REG_EFLAGS, UC_X86_REG_EIP,
                                   UC_X86_REG_CS, UC_X86_REG_SP, UC_X86_REG_SS)
except ImportError:
    print("unicorn is not installed: pip install unicorn")
    sys.exit(2)


def set_cf(uc, on):
    f = uc.reg_read(UC_X86_REG_EFLAGS)
    uc.reg_write(UC_X86_REG_EFLAGS, (f | 1) if on else (f & ~1))


def set_zf(uc, on):
    f = uc.reg_read(UC_X86_REG_EFLAGS)
    uc.reg_write(UC_X86_REG_EFLAGS, (f | 0x40) if on else (f & ~0x40))


class Bios:
    def __init__(self, mu, disk):
        self.mu = mu
        self.disk = disk
        self.ticks = 0
        self.keys = []
        self.reads = []
        self.halted = False
        self.video_mode = 3
        self.calls = [0]

    def intr(self, uc, intno, _):
        self.calls[0] += 1
        ah = uc.reg_read(UC_X86_REG_AH)
        if intno == 0x10:
            self.video(uc, ah)
        elif intno == 0x1A:
            self.ticks += 1
            uc.reg_write(UC_X86_REG_CX, 0)
            uc.reg_write(UC_X86_REG_DX, self.ticks & 0xFFFF)
        elif intno == 0x16:
            self.kbd(uc, ah)
        elif intno == 0x13:
            self.diskop(uc, ah)

    def video(self, uc, ah):
        if ah == 0x00:
            self.video_mode = uc.reg_read(UC_X86_REG_AL)
        elif ah == 0x01:              # cursor shape: nothing to model
            pass
        elif ah == 0x02:              # set cursor position
            self.mu.mem_write(0x450, bytes([uc.reg_read(UC_X86_REG_DH),
                                            uc.reg_read(UC_X86_REG_DL)]))
        elif ah == 0x0E:              # teletype
            self.teletype(uc.reg_read(UC_X86_REG_AL))

    def teletype(self, ch):
        row = self.mu.mem_read(0x450, 1)[0]
        col = self.mu.mem_read(0x451, 1)[0]
        if ch == 13:
            col = 0
            row += 1
        elif ch == 10:
            row += 1
        elif ch == 8:
            col = max(0, col - 1)
        else:
            self.mu.mem_write(0xB8000 + (row * 80 + col) * 2,
                              bytes([ch & 0xFF, 0x0F]))
            col += 1
            if col >= 80:
                col = 0
                row += 1
        self.mu.mem_write(0x450, bytes([row & 0xFF, col & 0xFF]))

    def kbd(self, uc, ah):
        if ah == 0x01:
            set_zf(uc, not self.keys)
        else:
            if self.keys:
                self.keys.pop(0)
                uc.reg_write(UC_X86_REG_AX, 0x1C0D)
                set_zf(uc, False)
            else:
                set_zf(uc, True)

    def diskop(self, uc, ah):
        if ah in (0x02, 0x42):
            if ah == 0x42:
                ds = uc.reg_read(UC_X86_REG_DS)
                dap = uc.reg_read(UC_X86_REG_SI)
                base = ds * 16 + dap
                buf = struct.unpack('<H', self.mu.mem_read(base + 4, 2))[0]
                lba = struct.unpack('<Q', self.mu.mem_read(base + 8, 8))[0]
            else:
                buf = uc.reg_read(UC_X86_REG_BX)
                lba = 1
            chunk = self.disk[lba * 512:(lba + 1) * 512] if self.disk else b''
            chunk = chunk.ljust(512, b'\x00')
            self.mu.mem_write(buf, chunk)
            self.reads.append((ah, lba))
            uc.reg_write(UC_X86_REG_AH, 0)
            set_cf(uc, False)
        else:
            uc.reg_write(UC_X86_REG_AH, 0)
            set_cf(uc, False)


def run(sector, disk, max_insns=40_000_000, keys=()):
    mu = Uc(UC_ARCH_X86, UC_MODE_16)
    mu.mem_map(0, 0x100000)
    # the BIOS loads the sector at 0x7C00; the rest of 0x7C00+512 is not
    # guaranteed to be anything, and this sector copies itself before using it
    mu.mem_write(0x7C00, sector)
    mu.mem_write(0x7E00, bytes(512))
    # the sector relocates to 0x0600 but runs from 0x7C00 after the far jump
    mu.mem_write(0x0600, sector)
    bios = Bios(mu, disk)
    bios.keys = list(keys)
    mu.hook_add(UC_HOOK_INTR, bios.intr)

    jumped = []
    def trace(uc, addr, size, _):
        if len(jumped) < 2000000:
            jumped.append(addr)
        if addr in (0x7C00, 0x7C0F, 0x7C15, 0x7C17, 0x07C8, 0x0600, 0x08A1C):
            print("  trap %04x: CX=%04x SI=%04x DI=%04x ES=%04x DS=%04x" % (
                addr, uc.reg_read(UC_X86_REG_CX), uc.reg_read(UC_X86_REG_SI),
                uc.reg_read(UC_X86_REG_DI), uc.reg_read(UC_X86_REG_ES),
                uc.reg_read(UC_X86_REG_DS)))
    mu.hook_add(UC_HOOK_CODE, trace)

    try:
        mu.emu_start(0x7C00, 0xFFFFF, count=max_insns)
    except UcError as e:
        pass

    text = mu.mem_read(0xB8000, 80 * 25 * 2)
    global TRACE
    TRACE = jumped
    return bios, text, jumped


def render(text, attrs=True):
    rows = []
    for y in range(25):
        row = ''
        for x in range(80):
            ch = text[(y * 80 + x) * 2]
            row += chr(ch) if ch >= 32 else ' '
        rows.append(row.rstrip())
    while rows and not rows[-1]:
        rows.pop()
    return '\n'.join(rows)


def main():
    sector_path = sys.argv[1]
    disk_path = sys.argv[2] if len(sys.argv) > 2 else None
    sector = open(sector_path, 'rb').read()
    disk = open(disk_path, 'rb').read() if disk_path else b''
    bios, text, jumped = run(sector, disk)
    print("== screen ==")
    print(render(text))
    print("== state ==")
    print("video mode:", bios.video_mode, "(3 = text, 0x13 = graphics)")
    print("timer ticks:", bios.ticks, " disk reads:", bios.reads)
    nonblank = sum(1 for i in range(0, 80 * 25 * 2, 2) if text[i] not in (0, 32))
    print("bios interrupts:", bios.calls[0])
    print("non-blank cells:", nonblank)
    lit = sum(1 for i in range(0, 80 * 25 * 2, 2) if text[i] == 0xDB)
    print("face cells drawn (0xDB):", lit)
    if TRACE:
        print("instructions executed:", len(TRACE),
              "first", hex(TRACE[0]), "last", hex(TRACE[-1]))
        print("first 12:", " ".join(hex(a) for a in TRACE[:12]))


if __name__ == '__main__':
    main()
