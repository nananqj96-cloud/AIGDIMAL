// ============================================================================
//  payload_run.h -- the show: one clock, seven movements, backend agnostic.
//
//  Both the exe and tools/preview.cpp call runShow() with the same Clock, so
//  what the preview renders is frame-for-frame what the exe draws -- and the
//  audio thread derives its movement from the same integer sample counter, so
//  the music's cut and the picture's cut are the same sample.
// ============================================================================
#pragma once

#include "gfx.h"
#include "clock.h"
#include "moves.h"
#include "bytebeat.h"

#include <cstdint>
#include <vector>

struct ShowState
{
    Pcg   rng{ 0x5A11E291u };
    int   move  = -2;
    int   bar   = -1;          // bar index inside the current movement
    Ball  ball;
    std::vector<uint32_t> base;  // clean desktop for the current bar
};

// the base frame: captured on the movement and bar boundaries, so the picture
// re-starts from the real desktop exactly when the music changes section
template <class G>
static const uint32_t* refreshBase(G& g, ShowState& st)
{
    size_t n = (size_t)g.width() * g.height();
    if (st.base.size() != n) st.base.assign(n, 0xFF000000u);
    g.captureDesktop(st.base.data(), g.width(), g.height());
    return st.base.data();
}

// ---------------------------------------------------------------------------
template <class G, class P, class Sink>
static void runShow(G& g, P& gx, ShowState& st, double sec, Sink& sink)
{
    Clock c;
    c.atSeconds(sec);

    // movement boundary: the one place the desktop is allowed back, and the
    // exact sample the music changes its melody and kit on
    bool newMove = (c.move != st.move);
    bool newBar  = (c.bar  != st.bar) || newMove;
    if (newMove)
    {
        st.move = c.move;
        sink(c.move, c.move, sec);
    }
    st.bar = c.bar;

    // on a bar line: put the desktop back, then take a fresh base to animate
    // against. Lead-in has no bars, so it gets one capture of its own.
    const uint32_t* base = nullptr;
    if (newBar)
    {
        if (c.move >= 0) g.restore();
        base = refreshBase(g, st);
    }
    else if (!st.base.empty())
    {
        base = st.base.data();
    }
    else
    {
        base = refreshBase(g, st);
    }

    // geometric damage first, then each movement's own colour work on top
    int severity = c.move < 0 ? 0 : c.move;
    const uint32_t* work = mangle(g, st.rng, c, base, severity);

    switch (c.move)
    {
    case -1: leadIn(g, st.rng, c);                    break;
    case  0: moveDrift(g, st.rng, c, work);           break;
    case  1: movePulse(g, st.rng, c, work);           break;
    case  2: moveMoire(g, st.rng, c, st.ball, work);  break;
    case  3: moveBuzz(g, st.rng, c, work);            break;
    case  4: moveFold(g, st.rng, c, work);            break;
    case  5: moveInterference(g, st.rng, c, work);    break;
    default: moveStatic(g, st.rng, c, work);          break;
    }

    // the one thing that runs from the first frame to the last, exactly like
    // the cur() thread in the source this is modelled on: an error icon pinned
    // to the pointer, redrawn every frame so nothing can paint over it
    {
        int cx, cy;
        g.cursor(cx, cy);
        g.icon(cx - 16, cy - 16, 32);
    }
    (void)gx;
}
