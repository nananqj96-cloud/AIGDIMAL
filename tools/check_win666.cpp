// ============================================================================
//  tools/check_win666.cpp -- type-check Windows 666 without Windows.
//
//  The real build is CI's i686-w64-mingw32-g++. This translation unit exists so
//  a typo in runner.h costs a five-second local compile instead of a CI round
//  trip: it includes the payload's own headers against tools/xplat.h, which
//  declares the Win32 calls they make and implements none of them.
//
//      g++ -std=c++17 -fsyntax-only -I tools/posix -I src -I tools \
//          tools/check_win666.cpp
//
//  Nothing here is linked or shipped. If this compiles, the payload's Windows
//  half is at least spelling every call correctly.
// ============================================================================
#include "win666/warn.h"
#include "win666/runner.h"

// the story and the artwork, which are platform-free
#include "win666/step.h"
#include "win666/show.h"

int main()
{
    W666 s;
    StepOut o;
    w666Step(s, 16, o);
    w666Click(s, 0, 0, o);
    return s.stage == W6_INSTALL ? 0 : 1;
}
