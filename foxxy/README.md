# foxxyOS

A dark edition of **TempleOS**, rebuilt on top of it rather than beside it.
Amber, charcoal and one cyan accent; its own desktop with a toggle back to the
original; and **two coding apps that share one UI** — a `pfox` editor and a
HolyC editor.

![desktop](build/foxxy/desktop.png)

## What is here

| part | where | state |
|---|---|---|
| `pfox`, the language | `pfox/compile.cpp` | **done** — 58 checks |
| pfox tutorial, 7 tabs | `pfox/tutorial.cpp` | **done** — 65 checks |
| HolyC tutorial, 7 tabs | `pfox/tutorial_holyc.cpp` | **done** |
| two editors, one UI | `pfox/editor.cpp` | **done** — 34 checks |
| the dark theme | `hc/FoxxyTheme.HC` | **done** |
| the desktop + toggle | `hc/FoxxyDesk.HC` | **done** |
| the two editors, in HolyC | `hc/FoxxyEditors.HC` | **done**, text entry partial |
| both tutorials inside the OS | `hc/FoxxyTutorials.HC` | **generated** from the tested tables |
| the interpreter inside the OS | — | **next** |

`./foxxy/build.sh` runs all seven checks. `foxxy/hc/README.md` explains how to
put the files on a TempleOS disk image with `mtools`.

## Why it is built on TempleOS and not instead of it

You asked whether TempleOS already has the pieces. It does, and all of them
work: VESA graphics, the window manager, keyboard and mouse, FAT, 3d rendering,
`PopUpOk`/`PopUpNoYes` dialogs, `Spawn`, the editor and the file manager. Writing
a bootloader and a graphics stack would have been repeating TempleOS badly.

So foxxyOS is a **layer**: a palette written to the VGA DAC, a desktop task, two
editor tasks, and generated documentation. That is why it is small enough to
read in an afternoon.

## The two editors

Same chrome, same gutter, same status bar, same F1 tutorial — different
language. `F2` switches between them.

| | pfox editor | HolyC editor |
|---|---|---|
| language | pfox, interpreted | HolyC, compiled by TempleOS |
| can crash the machine | **no** | yes — ring 0, no memory protection |
| colouring | keywords, properties, widgets, actions | types, keywords, DolDoc `$...$`, block comments |
| status bar | live compile, error on its line | "compiled by TempleOS" |

That difference is the whole point of having both. A beginner starts in pfox,
where a mistake is a red line, and moves to HolyC when they want the machine
itself.

## The language

    createwindow name:test
      inside:test button=test
        ifclick:custompopup
          custompopupcontent:name = "test popup"
          custompopupcontent:insidetext = "this is text from the custom popups inside."

No braces, no semicolons, no types, no build step. `:` and `=` mean the same
thing. Indentation decides what belongs to what. Errors are sentences and they
name the line.

## The toggle

| | |
|---|---|
| `FoxxyDesk` | the dark desktop |
| `TempleDesk` | the normal TempleOS desktop, colours and all |
| `FoxxyToggle` | whichever one you are not looking at |
| `F12` | the same thing, from anywhere |

![toggle](build/foxxy/toggle.png)

## How this is verified without TempleOS

There is no TempleOS in CI, so the checking is done where it can be done:

* **58 language checks** including the brief's examples verbatim.
* **65 tutorial checks** — every keyword documented, and every example in the
  tutorial compiled. The OS's tutorial text is *generated from those same
  tables*, so the help on screen cannot differ from the help that was tested.
* **34 editor checks** — both tutorials the same shape, both colourers the same
  five token kinds, block comments spanning lines in HolyC only.
* **A palette check** that the HolyC theme and the rendered screenshots are the
  same colours, in both directions.
* **An API check** that every one of the 25 TempleOS functions the HolyC calls
  actually exists in the TempleOS tree — this caught six real mistakes,
  including `GetMs` (it is `GetMsg`) and a `GrPrint` call with the colour in the
  wrong place.

## What is honestly not finished

* The interpreter is not inside TempleOS yet. `PFoxEd`'s status bar says OK
  without compiling rather than lying about a result.
* Typing appends at the end of the buffer. The caret model exists and is tested;
  the key handling is not wired to it.
* `README.md` in `hc/` says the same thing at the exact lines.

Both are marked in the source where they happen.
