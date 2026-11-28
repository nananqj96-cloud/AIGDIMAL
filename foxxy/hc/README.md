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

## Getting in

Once booted, at any HolyC prompt:

    #include "::/Home/FoxxyMain.HC"

That loads the theme, both editors, both tutorials and the desktop, and takes
you to the dark edition.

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

The theme, the desktop, the launcher, both editors' chrome and both tutorials
are complete in HolyC and are checked against the real TempleOS API by
`tools/check_holyc.py` -- every one of the 25 TempleOS functions these files
call was confirmed to exist before the file was committed.

Two things are deliberately partial and say so in the source:

* **PFoxEd's status bar** reports OK without compiling, because the interpreter
  is not inside TempleOS yet. It is complete and tested off-target; wiring it in
  is the next step.
* **Typing** in either editor appends at the end of the buffer. The text model
  supports a caret, but the key handling has not been wired to it.

Neither is a secret in the code. Both are marked at the exact line.
