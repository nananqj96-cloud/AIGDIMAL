// ============================================================================
//  payload_run.h -- the show itself, backend agnostic.
//
//  One loop: work out the level from elapsed time, fire a weighted random
//  effect that many times per second, occasionally restore the desktop so the
//  wreckage is cumulative instead of a single frozen frame, and let the audio
//  state follow the level.
//
//  Both the exe and tools/preview.cpp call runShow(). The exe passes WinGfx,
//  the preview passes MemGfx, and neither the schedule nor the effects know the
//  difference -- which is why the preview is trustworthy.
// ============================================================================
#pragma once

#include "effects.h"
#include "schedule.h"

#include <cmath>
#include <cstdint>
#include <vector>

// ---------------------------------------------------------------------------
//  the catalogue, in the order the genre introduced it
// ---------------------------------------------------------------------------
enum FxId
{
    FX_PUZZLE, FX_ICONCURSOR, FX_TEXT, FX_BARS,
    FX_PATRECT, FX_PATINVERT, FX_ELLIPSE,
    FX_SHEAR, FX_MELT, FX_BANDS, FX_ZOOM, FX_PIP,
    FX_RGB, FX_SCAN, FX_WAVE, FX_BOIL, FX_EYE,
    FX_BLINK, FX_ICONRAIN, FX_TUNNEL,
    FX_COUNT
};

// level, weight, intensity per effect
static const int FX_LEVEL[FX_COUNT] = {
    0, 0, 0, 1,          // puzzle, iconcursor, text | bars start at level 1
    1, 1, 1,             // patrect, patinvert, ellipse
    2, 2, 2, 2, 2,       // shear, melt, bands, zoom, pip
    3, 3, 3, 3, 3,       // rgb, scan, wave, boil, eye
    4, 4, 4              // blink, iconrain, tunnel
};
static const int FX_WEIGHT[FX_COUNT] = {
    30, 24, 12, 12,      // early: lots of little tiles
    22, 20, 16,
    16, 14, 18, 8, 26,   // pip (tunnel) is the cheap frequent one, like MEMZ
    14, 10, 12, 10, 10,
    6, 14, 22            // the loud ones are the rarest, like MEMZ
};
static const int FX_INTENSITY[FX_COUNT] = {
    0, 0, 0, 0,
    0, 0, 1,
    1, 1, 1, 1, 1,
    1, 1, 1, 1, 1,
    0, 1, 2
};

// the genuine hazard list: full-screen flash and strobing regions only.
// these are rate limited separately and never fire before level 4.
static bool isHazard(int id)
{
    return id == FX_BLINK || id == FX_EYE ||
           (id == FX_BANDS && FX_INTENSITY[id] > 2);
}

// ---------------------------------------------------------------------------
//  audio side: the bytebeat style runs alongside the visual level
// ---------------------------------------------------------------------------
static inline int styleForLevel(int lvl, double t)
{
    // at level 4, alternate between the banger and the nasty formula every 8 s
    // so the harshest one is a section of the track, not a solid minute of noise
    switch (lvl)
    {
    case 0:  return (t < 2.0) ? 0 : 1;        // drone -> beat
    case 1:  return 1;
    case 2:  return 2;
    case 3:  return 4;
    case 4:  return ((int)(t / 8.0) & 1) ? 5 : 2;
    default: return 3;
    }
}

// ---------------------------------------------------------------------------
//  runShow
//  g      : backend (WinGfx or MemGfx)
//  gx     : same object, kept as a second name so effects can be templated on
//           two parameters without caring
//  sec    : elapsed seconds
//  dt     : seconds since last call
//  out    : optional sink for "what just fired", for logging and previews
// ---------------------------------------------------------------------------
template <class G, class P>
struct ShowState
{
    Pcg      rng{0x12345678u};
    double   nextEvent = 1.0;      // seconds until the next effect
    double   nextHazard = 6.0;     // seconds until the next hazard is allowed
    double   nextRestore = 0.0;    // seconds until the next desktop restore
    double   lastHazard = -99.0;
    int      lastLevel = -1;
    int      fired = 0;
    int      history[24] = {0};
    int      histLen = 0;
};

template <class G, class P, class Sink>
static void runShow(G& g, P& gx, ShowState<G, P>& st, double sec, double dt, Sink& sink)
{
    int lvl = levelForTime(sec);

    // restore the desktop about once a second so effects accumulate on top of
    // whatever the user is actually doing, not on a frozen screenshot.
    // MEMZ never restores anything, but it also never needs to run for an hour
    // on somebody's real machine; this keeps things recoverable.
    if (sec >= st.nextRestore)
    {
        g.restore();
        st.nextRestore = sec + 1.0;
    }

    if (lvl >= 5) return;

    st.nextEvent -= dt;
    if (st.nextEvent > 0.0) return;

    double rate = rateForLevel(lvl);
    if (rate <= 0.0) return;
    st.nextEvent = (1.0 / rate) * (0.4 + 0.12 * (st.rng.range(1000) / 1000.0) * 10.0);

    // pick a weighted effect that is allowed at this level
    int cand[FX_COUNT];
    int total = 0;
    bool hazardReady = (lvl >= 4) && (sec - st.lastHazard >= hazardEvery());
    for (int i = 0; i < FX_COUNT; ++i)
    {
        if (FX_LEVEL[i] > lvl) continue;
        if (isHazard(i) && !hazardReady) continue;
        cand[total++] = i;
    }
    if (total == 0) return;

    int id = cand[0];
    // weighted choice among the candidates
    int wsum = 0;
    for (int i = 0; i < total; ++i) wsum += FX_WEIGHT[cand[i]];
    int r = st.rng.range(wsum);
    for (int i = 0; i < total; ++i)
    {
        r -= FX_WEIGHT[cand[i]];
        if (r < 0) { id = cand[i]; break; }
    }

    if (isHazard(id)) st.lastHazard = sec;

    // fire it
    setFrame(st.fired);
    switch (id)
    {
    case FX_PUZZLE:     fxPuzzle(g, st.rng, FX_INTENSITY[id]);     break;
    case FX_ICONCURSOR: fxIconCursor(g, st.rng, FX_INTENSITY[id]); break;
    case FX_TEXT:       fxText(g, st.rng, FX_INTENSITY[id]);       break;
    case FX_BARS:       fxBars(g, st.rng, FX_INTENSITY[id]);       break;
    case FX_PATRECT:    fxPatRect(g, st.rng, FX_INTENSITY[id]);    break;
    case FX_PATINVERT:  fxPatInvert(g, st.rng, FX_INTENSITY[id]);  break;
    case FX_ELLIPSE:    fxEllipseInvert(g, st.rng, FX_INTENSITY[id]); break;
    case FX_SHEAR:      fxShear(g, st.rng, FX_INTENSITY[id]);      break;
    case FX_MELT:       fxMelt(g, st.rng, FX_INTENSITY[id]);       break;
    case FX_BANDS:      fxBands(g, st.rng, FX_INTENSITY[id]);      break;
    case FX_ZOOM:       fxZoom(g, st.rng, FX_INTENSITY[id]);       break;
    case FX_PIP:        fxPip(g, st.rng, FX_INTENSITY[id]);        break;
    case FX_RGB:        fxRgb(g, gx, FX_INTENSITY[id]);            break;
    case FX_SCAN:       fxScan(g, gx, FX_INTENSITY[id]);           break;
    case FX_WAVE:       fxWave(g, gx, FX_INTENSITY[id]);           break;
    case FX_BOIL:       fxBoil(g, gx, FX_INTENSITY[id]);           break;
    case FX_EYE:        fxEye(g, gx, FX_INTENSITY[id]);            break;
    case FX_BLINK:      fxBlink(g, st.rng, FX_INTENSITY[id]);      break;
    case FX_ICONRAIN:   fxIconRain(g, st.rng, FX_INTENSITY[id]);   break;
    case FX_TUNNEL:     fxTunnelDeep(g, gx, FX_INTENSITY[id]);     break;
    default: break;
    }

    ++st.fired;
    sink(id, lvl, sec);
}
