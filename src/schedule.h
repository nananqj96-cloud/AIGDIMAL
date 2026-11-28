// ============================================================================
//  schedule.h -- the stage timeline, taken straight out of salinewin's main().
//
//  The original is a literal sequence:
//
//      Sleep(5000);
//      thread(cur);                        // error icon tracks the pointer
//      stage(shader1, sound1)  Sleep(30000) InvalidateRect  <- 20-25 s in
//      stage(shader2, sound2)  Sleep(30000) ...
//      ...
//      stage(shader7, sound10) Sleep(30000) -> BSOD / reboot
//
//  Same order here, only compressed: 4.5 s per stage instead of 30, because the
//  whole show is about a minute. Nothing is left to chance, and the picture does
//  not reset between stages -- that is what keeps the escalation going.
// ============================================================================
#pragma once

struct StageDef
{
    const wchar_t* name;
    double         begin;     // seconds
    double         end;
    bool           hazards;   // does this stage strobe / full-invert?
};

static const StageDef STAGES[] = {
    { L"shader1  rgb += x+y",        4.5,  9.0,  false },
    { L"shader2  rgb += 360",        9.0, 13.5,  false },
    { L"shader3  rgb += x^y + ball",13.5, 18.0,  false },
    { L"sh       SRCINVERT jitter",  18.0, 22.5,  false },
    { L"sines1   sine warp + bezier",22.5, 27.0,  false },
    { L"shader4  rgb*2 + wrap blits",27.0, 31.5,  false },
    { L"shader5  rgb += (t*i)%mod",  31.5, 36.0,  false },
    { L"shader6  rgb = (t*i)%Hue",   36.0, 40.5,  false },
    { L"profect  wrap + PATINVERT",  40.5, 45.0,  true  },
    { L"shader7  rgb = rand()",      45.0, 50.0,  true  },
};
static const int STAGE_COUNT = (int)(sizeof(STAGES) / sizeof(STAGES[0]));

static const double SHOW_LENGTH = 50.0;   // payload seconds
static const double LEAD_IN     = 4.5;    // salinewin's Sleep(5000)

static inline int stageAt(double t)
{
    for (int i = 0; i < STAGE_COUNT; ++i)
        if (t >= STAGES[i].begin && t < STAGES[i].end) return i;
    return -1;
}
