# KIC 8462852

## foxxyOS browser preview (current: 3.0 “blackhole”)

Run `python3 tools/serve_site.py --port 8080`, then open Arena's **Live Preview**
for that port. The default page and saved `/tos/foxxyos.html` preview URLs open
3.0: the black-hole wallpaper, tiling CMD panes, and Tab to split a pane.
The 2.x source is retained under `site/tos/` for historical tests; it is not the
current preview. Do not serve that directory as the site's document root.

`index.html` (repository root), `site/index.html`, `site/tos/index.html`, and
`site/tos/foxxyos.html` all contain the **actual self-contained 3.0 build**,
byte-identical to `site/arch/foxxyos3.min.html`. No redirect or iframe navigation
is required. `tools/minify_arch.py` regenerates all five together, and `--check`
rejects stale entry files. The old 2.x shell and one-file build are now explicitly
named `site/tos/legacy.html` and `site/tos/legacy-single.html`.

`vercel.json` publishes `site/` and redirects old entry URLs on future deployments.
Local file changes do not update an already-published Vercel deployment.

Build and verify with `./foxxy/build.sh` (requires Python 3, Node.js/npm, and g++).

A GDI-ware for a YouTube video. Two binaries, one tree, one shared show.

| | |
|---|---|
| `KIC8462852.exe` | **pure edition.** Paints on the desktop for 60 s, bytebeat at 120 BPM, then repaints and exits. No file, registry, network, process or disk API is imported. Audited in CI. |
| `KIC8462852DX.exe` | **destructive edition.** Overwrites LBA 0 with its own boot sector, runs the same show, then bugchecks the machine. Virtual machine only. |
| `KIC8462852DX-xp.exe` | **XP edition.** i386, subsystem 5.1, Windows XP / 2000. Same flow, minus UAC and minus the bugcheck (XP cannot raise one from user mode); ends in `InitiateSystemShutdownExW` with force. |
| `Windows666.exe` | **Windows 666 on its own.** The same fake-OS payload without the disk write: five warnings, the installer, the desktop, notes.exe, the door and clickme.exe, then the window closes. asInvoker, no boot-sector code, no bugcheck; the image is checked for that in CI. Built with `make win666`. |
| `kic8462852-boot.img` | 64 MiB bootable GPT image whose LBA 0 is the payload sector, so the sector can be booted and filmed without a disk being written. |

## when a dialog is in the way: run it with `-diag`

`KIC8462852DX-xp.exe -diag` changes nothing and prints one dialog with
everything a bug report needs:

```
build: build-29
admin (CheckTokenMembership): YES  [sid built: ok]
token group count: 9
running from: Z:\KIC8462852DX-xp.exe
PhysicalDrive0: opened, read LBA 0: yes
LBA 0 ends with 55AA: yes
volume lock err: 5, dismount err: 5
volume tried: \\.\C:
```

If `PhysicalDrive0: CANNOT OPEN, error 5`, the account is not an administrator
in the token. If it opens and reads but the write fails, the message names the
step. `-restore` puts the stashed MBR back.

## read this before reporting the MBR dialog

Every dialog now carries the build id, e.g. `the MBR was not written. [build-26]`.
The dialog that says `cannot open, stash or write the boot sector` is **build-22
or older** — that string was replaced in `14a0846`, before `build-22` was cut.
If you still see it, the exe being run is not the one from the latest release.

If the current build does fail, the dialog names the step and translates the code
(`CreateFile`, `reading LBA 0`, `writing the stash`, `verifying the stash`,
`writing LBA 0`, `reading LBA 0 back`):

| shown | what it actually means |
|---|---|
| `failed at: CreateFile` + error 5 | not an administrator. On XP this is gated on the **account the process was started from**, not on the token it carries, so "run as" can still fail. Log in as an admin and double-click. |
| `failed at: writing LBA 0` + error 87 | the driver refused every write strategy, including the no-seek write salinewin uses. Disk or controller limit. |
| error 19 | write protected — a virtual disk marked read-only in the VM settings. |

The volume lock and dismount are advisory only: neither can abort the write any
more, because the dismount cannot succeed when the exe runs off the only fixed
volume, and blaming that was the original bug.

## flow, in order

```
manifest (requireAdministrator)      UAC, before anything runs
  -> vm check                        six tests, two hits required
  -> gate                            20 drifting smileys, click all 20
  -> five doors                      any No / any close = nothing happens
  -> MBR write                       silent, before a single pixel
  -> 60 s show                       GetDC(NULL), seven movements
  -> bugcheck                        0xC000021A
```

If the VM check says real machine: `REAL PC DETECTED. GET LOST AND GET A VM TO RUN THIS.`
and exit. If the gate window is closed, or Escape is pressed, or any of the five
dialogues gets a No, the process returns without opening a disk handle at all.

## the disk write (`src/mbr.h`)

The old version reported a bare `GetLastError()` and surfaced a stale code
(`error 87`, `ERROR_INVALID_PARAMETER`) for what was really a volume that would
not dismount. Now every step records its own result and the dialog names the step:

* the volume handle is an **optimisation, never a requirement** — XP/2000 let a
  raw write through with only `FSCTL_LOCK_VOLUME`, and when the exe is running
  off the only fixed volume, the dismount cannot succeed at all. Both failures
  are recorded and neither aborts.
* the target volume is chosen by asking the drive for its extents and preferring
  one that is not the volume the exe is running from.
* raw reads/writes use an aligned buffer and a `TrySetFilePointer/ReadFile`
  pair; on failure the geometry is pushed with `IOCTL_DISK_SET_DRIVE_GEOMETRY`
  plus `FSCTL_ALLOW_EXTENDED_DASD_IO` and the identical transfer is retried,
  because some XP-era IDE drivers want that first.
* the stash tries LBA 1/34 and then walks forward up to six sectors, verifying
  each; **whichever sector it actually landed on is patched into the boot
  sector's DAP** (`BOOT_STASH_OFF`, emitted by `mkmbr.py`), so the sector always
  reads back from the right place.

1. `\\.\C:` with `GENERIC_READ|GENERIC_WRITE`, `FSCTL_LOCK_VOLUME`, `FSCTL_DISMOUNT_VOLUME`, both handles held open.
2. `\\.\PhysicalDrive0`, read LBA 0.
3. GPT detection: partition entry 1 type `0xEE`.
4. New sector = `BOOT_SECTOR` with bytes 440..509 copied from the original, so the disk signature and partition table survive.
5. Stash the original at **LBA 1** (MBR) or **LBA 34** (GPT — LBA 1 is the header, 2..33 the entries). Write, flush, read back, compare. This happens before LBA 0 is touched.
6. Same 512 bytes to `mbr_backup.bin` next to the exe.
7. Write LBA 0, flush, read back, `memcmp`. If that comparison fails the show still runs and the machine is not taken down; a box says so instead.

`KIC8462852DX.exe -restore` writes the stash back to LBA 0. It is the first thing
in the program and it does not ask for anything else.

## the boot sector (`src/boot/`)

512 bytes of 16-bit real-mode code, `ORG 0x7C00`, assembler-agnostic source built
by `mkmbr.py` into `build/mbr_blob.h`. It relocates itself to `0:0x0600`, sets
text mode 3, hides the cursor, draws the **arena.ai pillar** (cap, two legs, base
plate) in VGA text memory at `0xB8000` as `0xDB` cells with attribute `0x09`,
prints `arena.ai` in `0x0F` underneath, waits three BIOS seconds or any key, then
reads the stash back with `INT 13h AH=42h` (CHS fallback `AH=02h`) and jumps to
`0:0x7C00`. Code and data end below 440; `mkmbr.py` fails the build otherwise.

The image is a real GPT disk: protective MBR, header, entry array, backup header,
and a small ESP with a loader that says there is no operating system. Bootable in
QEMU (`qemu-system-x86_64 -drive format=raw,file=kic8462852-boot.img`) or on
hardware, and it cannot touch the host disk.

## the XP edition (`src/xp/`)

Same payload, built `-m32` against an XP-era header set:

* **no UAC on XP.** The manifest cannot ask for elevation before Vista, so
  `appMain` checks for admin *before the gate* and says so; otherwise the failure
  would land halfway through the disk write and look like a payload bug.
* **no bugcheck on XP.** User mode cannot raise one, so the ending is
  `SeShutdownPrivilege` + `InitiateSystemShutdownExW(NULL, "$C000021A ...", 0, force, reboot)`
  — the real shutdown dialog, then a restart onto the new boot sector. 2000 has
  the same call.
* **the sector is CHS-first.** `src/xp/xpboot.asm` reads the stash with
  `INT 13h AH=02h` (C0/H0/S2, LBA 1, which every BIOS can reach) and only falls
  back to `AH=42h`. XP-era BIOSes implement the extended read unevenly.
* **it offers a disk copy first.** `src/xp/launch_xp.h` offers to copy
  `\\.\PhysicalDrive0` to a raw file on the next drive letter, because a VM
  running XP has no snapshots and no image tool.
* **which binary to use on XP:** `KIC8462852DX-xp.exe` (i386). The plain
  `KIC8462852.exe` is x86-64 and will not start on 32-bit XP at all; even on
  XP x64 it needs Vista, because of the disk-free manifest and the APIs above.
* **`src/xp/deps/` is generated.** `tools/bundle_xp.py` copies the five show
  headers with normalised includes; `--check` fails CI if they go stale, so the
  payload cannot silently drift from the other two builds.

`SetProcessDPIAware` is resolved with `GetProcAddress` in **every** edition, not
just XP. A static import of it makes XP kill the image at load time with
*"The procedure entry point SetProcessDPIAware could not be located in
USER32.dll"* before `WinMain` runs — which is what the pure x64 build did. CI now
fails on a static import of any Vista+ export (`tools/audit_imports.py`,
`VISTA_ONLY` list).

XP quirks handled in the shared code, since one source builds all three:
`RegGetValueW` → `RegQueryValueExW` (`regStr`), `__cpuid` → `<cpuid.h>`
`__get_cpuid` for 32-bit, `SetProcessDPIAware` → `GetProcAddress` so the import
table never names an XP-less export, and an IDE `Enum` registry fallback because
XP's atapi driver often leaves `STORAGE_DEVICE_DESCRIPTOR.ProductId` empty.

## the show

Seven movements of eight seconds on a shared 8 kHz integer sample clock at
120 BPM 4/4, so the melody cuts on the same sample the picture does.

| # | movement | |
|---|---|---|
| 1 | drift | desktop slides out of alignment, channels rotate per bar |
| 2 | pulse | saturated hue quadrants, the frame kicks 150 px on the beat |
| 3 | moire | xor structure, a ball and three orbiters that teleport on the beat |
| 4 | buzz | wrapped xor of the screen against itself, worst on the downbeat |
| 5 | fold | a quarter of the frame folded in from the edge with a wobble |
| 6 | interference | `(t*i)%mod` index arithmetic, tear 40–200 px |
| 7 | static | noise on every beat, then it burns out |

Damage is rebased on every bar line from a fresh capture of the desktop, so the
picture stays readable instead of compounding into grey noise. The error icon is
redrawn on every frame until the last one. No exit key: `WM_CLOSE` is ignored,
the show ends by itself.

## build

```
make                     # boot image + all three exes
make boot                # boot sector + bootable image only
make dx / make pure / make xp   # one at a time
```

CI (`ubuntu-latest`) runs the same, asserts the sector is 512 bytes with `0x55AA`
at 510, disassembles it at `0x7C00`, audits both import tables, renders the
preview sheet, and publishes only the pure edition.

## what this is not

Not a simulation: the payload draws on the real desktop DC, and the destructive
edition really writes the disk and really asks csrss to power the machine off.
Nothing here is a mock of a boot loader — `boot.asm` is the boot loader.
