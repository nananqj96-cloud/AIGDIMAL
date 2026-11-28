# KIC 8462852

A GDI-ware in one act, made by AI for a YouTube video.

`KIC8462852.exe` — Windows x64, single file, statically linked.
Two warnings, then 57 seconds of graffiti on the real desktop and bytebeat on
the speakers, then it repaints the desktop and closes itself.

**⚠️ Flashing lights. Do not run this if you are photosensitive or have epilepsy.**

---

## Why this exists

Back in 2022 the "GDI malware" community was building these things by hand —
MEMZ, Salinewin, Trihydridoarsenic, HE0450-2958 and friends — and they were
mostly a screen full of `BitBlt`, a beat made of one line of integer maths, and
a genuinely destructive payload at the end. This is the same genre, minus the
destruction: it is safe to run on a normal PC, with no virtual machine, no
reboot and nothing left behind.

## What it does

No window. No overlay. No fullscreen video. It calls `GetDC(NULL)` and draws on
the desktop you are actually sitting on, in patches, starting small:

| time | level | what you see |
|---|---|---|
| 0–9 s | 0 | a bar here, an error icon under the cursor, a line of text. desktop still usable |
| 9–19 s | 1 | `PatBlt` rectangles, negative blobs, elliptic-region inversions |
| 19–29 s | 2 | `PlgBlt` shear, vertical melt, band displacement, zoom |
| 29–39 s | 3 | the shaders: the screen is captured into a DIB, filtered, blitted back |
| 39–56 s | 4 | all of it, plus full-screen inversion, tunnels and icon rain |
| 56–57 s | 5 | fade to black, credits, desktop repainted, process exits |

Rate climbs from 0.9 effects/second to 7/second. That ramp is the genre's
actual design: MEMZ's payloads return their own next delay, and two of them
shrink with every firing (`200.0 / (times / 5.0 + 1) + 4`), so the show gets
loud without anyone deciding to make it loud.

Sound is bytebeat, 8 kHz, 8-bit mono, straight out of `waveOut`: one integer
expression over a sample counter, and the style follows the visual level.

## How it is built

```
src/gfx.h          one drawing interface, two back ends:
                     WinGfx -> BitBlt / StretchBlt / PatBlt / PlgBlt /
                              CreateEllipticRgn+SelectClipRgn / DrawIconEx /
                              TextOut / StretchDIBits on the desktop DC
                     MemGfx -> the same raster ops on a CPU framebuffer
src/effects.h      the payload catalogue, written once, compiles for both
src/schedule.h     time -> level -> events per second
src/payload_run.h  runShow(): level, weighted effect pick, fire, repeat
src/bytebeat.h     the soundtrack formulas
src/kic8462852.cpp the exe: warnings, audio thread, runShow, credits, restore
tools/preview.cpp  draws a fake desktop, runs the SAME runShow(), writes PNGs
tools/audit_imports.py  PE import-table audit (CI gate)
```

## What it does not do

- no files written, no registry, no services, no startup entries
- no MBR / boot sector / partition table access
- no process injection, no elevation, no network, no persistence
- no input capture, no task-manager games, no hiding itself
- no exit key: it ends on its own after 57 seconds (90 s watchdog as a backstop)

It *does* paint on the desktop DC, which is the entire point and also the one
honest caveat: that is why there are two warnings, and why the last twenty
seconds are called out specifically. Everything it draws is restored by asking
the desktop to repaint itself, and killing the process has the same effect.

`tools/audit_imports.py` parses the built PE and fails the build if the import
table ever contains a filesystem, registry, network, process, boot-sector or
persistence API. Current binary: 123 imports from GDI32, KERNEL32, USER32,
WINMM and the UCRT, nothing else.

## Build

Locally, on Linux with mingw-w64:

```sh
x86_64-w64-mingw32-windres src/kic8462852.rc -O coff -o kic.res
x86_64-w64-mingw32-g++ -std=c++17 -O2 -mwindows \
  -static -static-libgcc -static-libstdc++ \
  src/kic8462852.cpp kic.res -o KIC8462852.exe \
  -lgdi32 -luser32 -lwinmm
python3 tools/audit_imports.py KIC8462852.exe
```

Or just push: `.github/workflows/build.yml` builds it on `ubuntu-latest` with
mingw-w64, audits the import table, uploads the artifact and publishes a
release.

## Preview without Windows

`tools/preview.cpp` draws a plausible desktop into a CPU framebuffer and then
runs the real `runShow()` against it, so the PNGs are frames of the actual
payload, not an illustration of it:

```sh
g++ -std=c++17 -O2 -I src tools/preview.cpp -o preview
./preview /tmp/frames 640 380
```

## The one thing to know before running it

It is not destructive, but it is not subtle either. The last twenty seconds
include full-screen colour inversion. If flashing lights are a problem for you,
do not run it. If you do, and you want it gone: `Ctrl+Shift+Esc`, end
`KIC8462852.exe`, and the desktop comes back the moment anything repaints it.

## Layout

```
src/kic8462852.cpp   window, warnings, audio thread, GDI overlays, payload loop
src/shaders.h        portable pixel shaders + bytebeat generator (no Windows)
src/kic8462852.rc    version info
tools/preview.cpp    offline renderer -> PNG frames + contact sheet
tools/audit_imports.py  PE import-table audit (CI gate)
```

## Name

KIC 8462852 is Tabby's Star: the star that dims in ways nobody could fully
explain, which is roughly what this does to a monitor.

## Licence

MIT. It is a joke program; if you fork it, keep the epilepsy warning.

**If you find the flashing uncomfortable, press `Ctrl+Shift+Esc` and end
`KIC8462852.exe`. Nothing needs cleaning up.**
