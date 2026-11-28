# the browser machine

TempleOS's visible surface, re-created as a page: a 640x480 framebuffer,
TempleOS's own 8x8 font, the task manager, the shell, PFoxEd and HolyCEd with
the real tutorials, and foxxyOS's dark desktop as the default.  `F12` puts the
stock TempleOS palette up beside it.

It is not an emulator.  Nothing here executes TempleOS; it is the parts you can
see, rebuilt to behave the way they look like they behave.

## files

| file | what it is |
|---|---|
| `foxxyos.html` | **the deliverable** — page and machine in one file, no external references |
| `index.html` | the page shell |
| `tos.src.js` | the machine, with the generated parts left as placeholders |
| `tos.js` | `tos.src.js` with the font, palette and tutorials spliced in |

`foxxyos.html` and `tos.js` are generated.  Edit `index.html` / `tos.src.js` and
run `python3 tools/build_tos.py`.

## what is generated, and from where

* the font, byte for byte, from `Kernel/FontStd.HC` — `tools/build_font.py`
  writes it into `fs_font[256]`, so what TempleOS drew with the ROM font in the
  other branch is what this draws;
* the palette, from `foxxy/hc/FoxxyTheme.HC`, so the page cannot drift from the
  colour index numbers the HolyC actually sets.  This palette has a trap: those
  index numbers are not that colour.  `GREEN` is `#9BD37F` and `LTGREEN` is
  `#101216` (near-black).  `CYAN` is `#63D8E8` and `LTCYAN` is `#33383F` (dark
  grey).  So the light and dark pairs are *swapped* relative to their names, and
  text in an "LT" colour is invisible on a dark background.  Do not use
  LTGREEN/LTCYAN for text.

## building and checking

    python3 tools/build_tos.py            # write tos.js and foxxyos.html
    python3 tools/build_tos.py --check    # fail if either is stale
    python3 tools/check_tos.py            # font, palette, tutorials, build
    node tools/test_tos.js                # run the machine headlessly

All four are gate `[10/10]` in `foxxy/build.sh`.

## the single-file build

`tools/build_tos.py` writes `foxxyos.html` with the script inlined: the page and
the machine in one file, 66 KB, no network requests.  You can open it from disk
and it runs.

That is also the only shape I can deploy.  Vercel refuses to deploy this
project from git with "A Github account is not connected to this Vercel
account", so a git-based deploy would need that connection.  A files-based
deploy works, but the script cannot be pushed through a tool argument
byte-exactly — 62 KB of generated text becomes about 6,600 lines of JSON
escapes, and any transcription error is silent.  So the deployment path is:

1. connect GitHub to the Vercel account (one Vercel dashboard setting), or
2. run `vercel --prod site/tos` from the repo, or
3. deploy `foxxyos.html` by hand in the Vercel dashboard.

Once GitHub is connected, the project `foxxyos-browser` needs its
`outputDirectory` set to `site/tos` and it will serve `index.html` + `tos.js`.
