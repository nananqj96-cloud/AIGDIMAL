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

No window. No overlay. No fullscreen video. `GetDC(NULL)`, then draw on the
desktop you are actually sitting on — and keep drawing. The structure is
salinewin's, not a random event spammer:

```
Sleep(4500)
thread(cur)                          error icon on the pointer, all the way through
stage 1  4.5- 9.0  shader1  rgb += x+y           continuous
stage 2  9.0-13.5  shader2  rgb += 360           continuous
stage 3 13.5-18.0  shader3  rgb += x^y + balls   continuous
stage 4 18.0-22.5  sh       SRCINVERT jitter     continuous
stage 5 22.5-27.0  sines1   sine warp + bezier   continuous
stage 6 27.0-31.5  shader4  rgb*2 + wrap blits   continuous
stage 7 31.5-36.0  shader5  rgb += (t*i)%mod     continuous
stage 8 36.0-40.5  shader6  rgb = (t*i)%Hue      continuous
stage 9 40.5-45.0  profect  wrap + PATINVERT     continuous
stage 10 45.0-50.0 shader7  rgb = rand()         continuous
```

Each stage is one whole-screen transformation running at its own rate, and the
desktop is **not** restored between frames. The shader reads the screen, mangles
it, writes it back, and the next iteration eats its own output — that drift is
the escalation. The only reset is at a stage boundary, which is the single
`InvalidateRect(0, 0, 0)` in the original's loop.

Sound is bytebeat at 8 kHz, and the formulas are salinewin's own
`sound1`..`sound10` rather than invented, one per stage. The original fires each
buffer with `CALLBACK_NULL` and no wait, which is why its audio drops out; this
version feeds a ring of four 100 ms buffers through `waveOut` so each stage's
track stays up.

Ports that are deliberately *not* in here: `bootrec.h` / `\\.\PhysicalDrive0`,
the `reg_add` task-manager and CMD disabling, and the `NtRaiseHardError` +
`ExitWindowsEx` ending.

Source studied: `pankoza2-pl/salinewin.exe-Malware`,
`salinewin1.5-sourcecode.7z`, `salinewin-safety/salinewin/salinewin-safety.cpp`.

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
