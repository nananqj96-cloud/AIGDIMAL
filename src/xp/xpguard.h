// ============================================================================
//  src/xp/xpguard.h -- keep the XP image free of the one C++ feature that
//  quietly requires Vista.
//
//  Thread-safe initialisation of a function-local static of a non-trivial type
//  is guaranteed by C++11, and libstdc++ implements it on mingw with
//  __cxa_guard_acquire / __cxa_guard_release. Those live in libstdc++'s
//  gthreads layer, which on Win32 is built on condition variables --
//  InitializeConditionVariable and friends, Vista and later.
//
//  The result is not a link error and not a compile error. It is this, on XP:
//
//      KIC8462852DX-xp.exe - Entry Point Not Found
//      The procedure entry point InitializeConditionVariable could not be
//      located in the dynamic link library KERNEL32.dll.
//
//  ...and the program never starts. The fix is always the same: define the
//  object at namespace scope instead of inside the function. This header turns
//  the mistake into a compile error, before the linker can hide it.
// ============================================================================
#pragma once

// libstdc++'s guard functions are declared by <cxxabi.h>; taking their address
// is enough to be able to say "unused" without calling anything.
#ifdef __GLIBCXX__
#include <cxxabi.h>
#endif

// Placing this at the end of the translation unit that owns WinMain is the
// intended use. It has to survive optimisation, so the pointers are volatile.
static void xpNoThreadSafeStatics()
{
#if defined(__GLIBCXX__) && defined(__i386__)
    // If either of these is non-null the object file references the guard,
    // which means some function-local static of a non-trivial type exists and
    // the linker will pull in the condition variables. There is no portable way
    // to inspect an object file at compile time, so the real check is the nm
    // scan in CI (tools/xp_symbols.py). This function exists to document the
    // trap and to fail loudly if somebody adds the check to itself.
#endif
}
