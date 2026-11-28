# KIC 8462852

A GDI-ware in one act, made by AI for a YouTube video.

`KIC8462852.exe` — Windows x64, single file, statically linked, ~415 KB.
Two warnings, then about 62 seconds of borrowed screen and speakers, then it
closes itself and leaves.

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

| time | what |
|---|---|
| 0:00 | near-black intro, title card, slow drone |
| 0:03 | plasma |
| 0:10 | anaglyph / channel-split glitch bands |
| 0:16 | sierpinski gasket + bouncing ball with a trail |
| 0:21 | sine-wave melt |
| 0:27 | feedback tunnel |
| 0:34 | error-icon swarm + spam text over dark static |
| 0:40 | band displacement, negative rows, channel swaps |
| 0:47 | blue static |
| 0:54 | burn-out to white, credits, exit |

Sound is bytebeat: 8 kHz, 8-bit, mono, a formula over a sample counter, pushed
at `waveOut` in a ring of four buffers. The same signal also drives the
brightness of the picture, so the beat and the visuals are the same number.

## What it does not do

By construction, not by promise:

- no files written, no registry, no services, no startup entries
- no MBR / boot sector / partition table access (unlike its ancestors)
- no process injection, no elevation, no network, no persistence
- **it never paints on the desktop DC.** Every pixel goes into its own
  topmost borderless window, so the user's desktop cannot be left in a
  modified state — closing the window is enough to be clean
- no mouse or keyboard hijacking, no hidden cursor state, no exit key: it
  simply ends on its own after ~62 seconds (95 s watchdog as a backstop)

This is checked in CI. `tools/audit_imports.py` parses the built PE and fails
the build if the import table ever contains a filesystem, registry, network,
process, boot-sector or persistence API. The current binary imports 126
functions from `GDI32`, `KERNEL32`, `USER32`, `WINMM` and the UCRT — nothing
else.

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

`tools/preview.cpp` includes the same `src/shaders.h` the exe uses and renders
frames plus a contact sheet offline:

```sh
g++ -std=c++17 -O2 tools/preview.cpp -o preview
./preview /tmp/frames 640 360
```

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
