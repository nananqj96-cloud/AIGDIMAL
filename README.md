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

No window, no overlay: `GetDC(NULL)` and paint the desktop you are sitting on.
Seven movements of eight seconds each, and the soundtrack is locked to the
picture by a shared integer sample clock.

```
120 BPM, 4/4          beat = 4000 samples (0.5 s)
                      bar  = 16000 samples (2.0 s)
                      move = 64000 samples (8.0 s)

lead-in   4 s    a few tiles on the beat (the icon is already running)
move 1  8-16 s   drift          desktop slides, channels rotate per bar
move 2 16-24 s   pulse          hue cycles one turn per beat, frame kicks on the beat
move 3 24-32 s   moire          xor structure stepping per beat, ball teleports
move 4 32-40 s   buzz           wrapped xor against itself, worst on the downbeat
move 5 40-48 s   fold           rgb*2 mod ffffff, strips folded in from the edge
move 6 48-56 s   interference   (t*i)%mod, a new prime every bar
move 7 56-60 s   static         noise gates open on the beat, then burns out
```

### Why the audio changes exactly when the picture does

There is one clock: an integer sample counter at 8 kHz (`src/clock.h`).

- the audio thread computes `Clock::at(sample)` for the sample it is about to
  write, so a movement boundary is a hard cut at an exact sample
- the render thread computes `Clock::atSeconds(elapsed)`, the same formula, so
  its cut is on the same sample
- the kick envelope (`Clock::kick`) is read by the picture *and* used to
  synthesise the kick drum, so the frame pulses on the drum and not near it

An error icon is pinned to the pointer and redrawn **after** whatever the
movement painted, every frame, from the first frame to the last -- it is the one
constant, exactly like the `cur()` thread in the original.

Every visible change is gated to the grid: slides and tiles step per beat,
colour rotation steps per bar, the fold changes corner per bar, the interference
changes modulus per bar, and the noise gates open on beats.

### What was taken from salinewin, and what is new

Studied: `pankoza2-pl/salinewin.exe-Malware`, `salinewin1.5-sourcecode.7z`,
`salinewin-safety/salinewin/salinewin-safety.cpp`. The knowledge taken:

- **`COLORREF` is `0x00BBGGRR`**, so per-pixel addition carries red into green
  into blue. That carry is the genre's rainbow drift and it is impossible to get
  from plain RGB arithmetic. Every colour move here does its arithmetic in that
  order.
- doing the shader work in a `CreateDIBSection` and blitting it back, rather than
  painting primitives, is what gives the whole-screen texture
- `SRCINVERT` against your own offset screen is the cheapest way to make a
  machine look electrocuted — **but** XORing near-identical frames goes black in
  flat areas, so `moveBuzz` does it wrapped and in memory with a lift instead
- pull the frame in from *outside* the screen to wrap the desktop; read outside
  the DC and you just erase it
- `(t * i) % mod` gives interference patterns for free, and changing `mod`
  restructures them completely

New here: the seven movements, the bar-locked clock, the drum kit and the
arrangement, the per-bar base-frame reset that keeps the picture readable, and
the geometric mangle that all moves share.

## What it does not do

- no files written, no registry, no services, no startup entries
- no MBR / boot sector / partition table access
- no process injection, no elevation, no network, no persistence
- no input capture, no task-manager games, no hiding itself
- no exit key: it ends on its own after 60 seconds (100 s watchdog as a backstop)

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
