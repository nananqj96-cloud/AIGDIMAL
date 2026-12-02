// ============================================================================
//  src/win666_main.cpp -- Windows666.exe
//
//  The Windows 666 payload on its own: no MBR write, no bugcheck, no admin
//  manifest. Five warnings, then the show. The show itself is the same code
//  (src/win666/*.h) the DX edition runs.
//
//  Built by `make win666`; checked by `make check-win666`, which proves the
//  image contains the payload and contains no disk code at all.
// ============================================================================
#include "win666/player.h"

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int)
{
    return w6PlayerMain(hInst);
}
