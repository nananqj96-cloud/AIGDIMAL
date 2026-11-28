// ============================================================================
//  schedule.h -- what happens when.
//
//  MEMZ registers ten payloads, each with a base delay, and every payload
//  returns its own next delay. Two of those delays shrink with the number of
//  times the payload has fired:
//
//      payloadPIP:     200.0 / (times / 5.0 + 1) + 4
//      payloadDrawErrors: 2
//      payloadPuzzle:  200.0 / (times / 5.0 + 1) + 3
//
//  so the show is quiet for a while, then gets loud without anybody deciding
//  to make it loud. That ramp is the genre's signature and it is what I want
//  here: nothing at t=0, something at t=5, everything at t=40.
//
//  Levels:
//    0  flicker        single small patches. you can still find your icons.
//    1  patblt         rectangles, negative blobs, bars
//    2  blt            shear, melt, band displacement, zoom
//    3  shader         the whole screen is now filtered through a buffer
//    4  all            plus full inversion, tunnels and icon rain
//    5  outro          everything stops, screen is restored, credits
// ============================================================================
#pragma once

struct FxEntry
{
    const wchar_t* name;
    int  level;        // first level at which it can fire
    int  weight;       // relative frequency while active
    int  intensity;    // 0..3, scales how hard it hits
};

// seconds -> level. hand-tuned against the render below.
static inline int levelForTime(double t)
{
    if (t <  9.0) return 0;      // almost nothing: a bar, an icon, some text
    if (t < 19.0) return 1;      // patblt: rectangles and negative blobs
    if (t < 29.0) return 2;      // blt: shear, melt, bands, zoom
    if (t < 39.0) return 3;      // shaders: the screen goes through a filter
    if (t < 56.0) return 4;      // everything, plus the loud ones
    return 5;
}

// events per second at each level. the whole ramp is in this table.
static inline double rateForLevel(int lvl)
{
    switch (lvl)
    {
    case 0:  return 0.9;
    case 1:  return 1.7;
    case 2:  return 2.8;
    case 3:  return 4.2;
    case 4:  return 7.0;
    default: return 0.0;
    }
}

// the hazard ramp at level 4: how often the genuinely unpleasant stuff fires.
// deliberately separate from the rate table so it can be tuned on its own.
static inline double hazardEvery()
{
    return 5.0;
}
