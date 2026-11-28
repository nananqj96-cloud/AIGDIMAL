# foxxyOS

A from-scratch operating system with a dark UI, its own language, and its own
desktop. The user can switch back to the original TempleOS desktop at any time.

## Status

| part | state |
|---|---|
| `pfox` the language | **finished and tested** — 58 checks |
| the tutorial (7 tabs) | **finished and tested** — 65 checks, every example compiles |
| the editor (colouring, compile-on-type) | **finished** |
| the UI, as rendered | **finished as design** — see `build/foxxy/*.png` |
| the OS itself, booting | **not started** |

Everything above is plain C++17 with no dependencies, so it builds and is
verified on any machine. `build/foxxy/build.sh` runs all three checks.

## The language

Every line is one instruction:

    createwindow name:test
      inside:test button=test
        ifclick:custompopup
          custompopupcontent:name = "test popup"
          custompopupcontent:insidetext = "this is text from the custom popups inside."

No braces, no semicolons, no types, no build step. `:` and `=` mean the same
thing. Indentation decides what belongs to what. Errors are sentences and they
name the line.

## Why pfox is its own language and not HolyC

TempleOS's whole design is ring 0, one address space, no protection. That is
fine for a system you wrote yourself and fatal for one running programs a
beginner is going to get wrong. foxxyOS keeps TempleOS's spirit — small,
self-contained, no dependency on any other OS — and runs user programs in a
supervised interpreter instead of by jumping straight to machine code.

The cost is honest: pfox programs are interpreted, so they are slower than
HolyC. The payoff is that a program with an infinite loop cannot take the
desktop with it.
