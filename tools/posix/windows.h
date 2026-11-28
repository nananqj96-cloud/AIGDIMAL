// tools/posix/windows.h -- the include the payload expects, on a machine that
// has no windows.h. Nothing here is part of the build: it exists so that
//   g++ -fsyntax-only -I tools/posix -I src -I tools src/xp/main_xp.cpp
// type-checks the real payload before it is committed.
#pragma once
#include "../xplat.h"
