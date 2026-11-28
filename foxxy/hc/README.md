# foxxyOS inside TempleOS

How to put these files on the TempleOS disk image and get the dark desktop.

## Why mtools and not a shared folder

TempleOS reads FAT directly, and a TempleOS disk image is a FAT partition. That
means the host can write files into it with `mtools` -- no guest additions, no
drivers, no shared-folder kernel module, no build of anything. Copy, then boot.

    # the image the ISO boots from, or the installed disk
    IMG=templeos.img
    export MTOOLS_SKIP_CHECK=1

    # copy the foxxyOS sources into /Home
    for f in foxxy/hc/*.HC; do
      mcopy -i "$IMG" "$f" "::/Home/$(basename "$f")"
    done

    # and a sample program, so there is something to open
    mcopy -i "$IMG" foxxy/examples/hello.pfox "::/Home/HELLO.PFOX"

If the image uses partitions rather than a bare filesystem, add the offset:

    mcopy -i "$IMG@@1M" ...        # 1 MiB offset
    # or:   mpartition -i "$IMG"   to see the layout first

## Or skip this: boot the ISO

`foxxyOS.iso` is the distro CD with these seven files already in its **root**
directory -- so there is no copying to do, and no `/Home` to find:

    #include "::/FOXXYMAIN.HC"
    FoxxyBoot;

It is a release asset. `tools/mk_iso.py` builds it and `verify` proves nothing
the distro shipped was moved; `.github/workflows/foxxy-iso.yml` runs that on
every change to these sources and films the result booting in QEMU.

The CD stores files in RedSea, not ISO9660, and it has no free block to give --
`sects` ends exactly where the last distro file ends, and the allocation bitmap
covers only bits 0..32767 of a 33,783-block area. So the sources and a new root
directory go past the old end and `sects` grows to cover them. That also means
the root, not `/Home`, is where the files must go: `#include` from the root
needs no directory convention this tool would have to get right blind.

## Getting in, the other way

Once booted, at any HolyC prompt:

    #include "::/Home/FoxxyMain.HC"
    FoxxyBoot;

That loads the theme, both editors, both tutorials and the desktop, and then
takes you to the dark edition. The second line is separate on purpose: including
a file should not move the desktop out from under whatever included it.

## The toggle

    FoxxyToggle;      whichever desktop you are not looking at
    TempleDesk;       the normal TempleOS desktop, colours and all
    FoxxyDesk;        back to the dark one

`F12` does the same from anywhere on the foxxyOS desktop.

## The apps

    PFoxEd;               the pfox editor, new document
    PFoxEd("::/Home/HELLO.PFOX");
    HolyCEd;              the HolyC editor, new document
    HolyCEd("::/Home/FOO.HC");
    PFoxTutorial;         the seven tabs
    HolyCTutorial;
    FoxxyAbout;

In either editor: `F1` tutorial, `F2` switch language, `F5` run.

## What is honest about the state of this

Everything here is checked against the real TempleOS tree by
`tools/check_holyc.py`, which now verifies two things: every one of the 31
TempleOS functions these files call exists, and every one of the 39 named
constants (`SC_F5`, `LTCYAN`, `MSG_MS_L_DOWN`, ...) is a real `#define` in
`Kernel/` or `Adam/`. That second check exists because four colours in the first
draft -- `DKBLUE`, `DKCYAN`, `DKGREEN`, `DKRED` -- are not TempleOS names at
all; the palette is `BLACK BLUE GREEN CYAN RED PURPLE BROWN LTGRAY DKGRAY
LTBLUE LTGREEN LTCYAN LTRED LTPURPLE YELLOW WHITE`. It also caught `F12` used as
a key constant (the real one is `SC_F12`) and `CH_CURSOR_U` (TempleOS has only
`CH_CURSOR`; arrows arrive as scan codes).

What is complete:

* the theme, the desktop, the launcher and the toggle;
* both editors' chrome, colouring, and the shared **caret model** -- typing,
  Enter, Backspace, Delete, Home, End and all four arrows work, in both editors,
  through one set of functions;
* PFoxEd's **status bar is the compiler**: every keystroke runs the parser and
  the bar shows its sentence, so "LINE 3 there is no window called" appears as
  you type;
* **F5 runs the program** -- each window in the pfox source becomes a real
  TempleOS task, its buttons and labels are drawn, a click matches a widget and
  fires its action (`popup`, `custompopup`, `close`, `run`);
* both tutorials, as documents you can read and print.

What is still partial, and says so in the source:

* the HolyC editor's status bar reports that it has not compiled the buffer.
  HolyC is compiled by the system, not by this task, so the bar does not pretend
  otherwise. F5 explains the real path (`#include` a saved file).
* image, video and 3d widgets run as **labelled frames**, not as decoders. The
  tutorial is explicit about this: they draw a titled box and tell you the file
  you named. A real image player is `GrBlit` and a real 3d view is TempleOS's own
  `C3D` code -- both are separate work, and neither is claimed here.

## If the VM says "requires a 64-bit capable processor"

It is not about your CPU. `adam/Opt/Boot/BootDVD.HC` asks CPUID for leaf
`0x80000001` and tests bit 29 of EDX -- long mode -- before it has read a byte
of the CD. A VirtualBox machine created as a **32-bit** guest reports long mode
as 0, so the loader prints that line and halts. The kernel's long-mode entry
(`Kernel/KStart64.HC`) only needs CR4 bits 5, 7 and 8 -- PAE, PGE, OSFXSR -- so
the "PAE/NX" and "Nested VT-x/AMD-V" boxes are not the answer, and in VirtualBox
7 the guest type cannot be changed after the machine exists.

Create a new machine with **Version: Other/Unknown (64-bit)**, 512 MB RAM,
Optical first in the boot order, and attach `foxxyOS.iso`. On a host without
VT-x, `qemu-system-x86_64 -cdrom foxxyOS.iso -m 512 -boot d` is the fallback.

The taskbar clock reads `6:66` on purpose.
