// ============================================================================
//  payload_run.h -- the show, backend agnostic.
//
//  Mirrors salinewin-safety's main(): a lead-in, then one continuous
//  whole-screen effect per stage, each at its own rate, no restore in between.
//  The only reset is at a stage boundary, exactly like the single
//  InvalidateRect() in the original's loop.
//
//  Both the exe and tools/preview.cpp call runShow(), so what the preview
//  renders is what the exe does.
// ============================================================================
#pragma once

#include "gfx.h"
#include "schedule.h"
#include "stages.h"
#include "bytebeat.h"

#include <cstdint>

struct ShowState
{
    Pcg      rng{ 0x5A11E291u };
    double   nextTick = 0.0;
    int      stage    = -1;
    int      leadTicks = 0;
    uint32_t frame    = 0;
    int      fired    = 0;

    BallsState balls;
    BezState   bez;
    HueWheel   hue6;      // stage 8's Hue(3) modulus
};

// ---------------------------------------------------------------------------
//  lead-in: salinewin's Sleep(5000) with the cursor icon thread already
//  running. The pointer leaves a trail of small tiles, nothing else.
// ---------------------------------------------------------------------------
template <class G, class P>
static void leadIn(G& g, P&, ShowState& st, double t)
{
    // the "cur" thread: DrawIcon under the pointer, all the way through
    int cx, cy;
    g.cursor(cx, cy);
    g.icon(cx - 16, cy - 16, 32);

    // a couple of small tiles so the opening is not literally nothing
    if (t > 1.5 && (st.fired % 4) == 0)
    {
        int W = g.width(), H = g.height();
        int bw = 30 + st.rng.range(70), bh = 20 + st.rng.range(50);
        g.blit(st.rng.range(W - bw), st.rng.range(H - bh), bw, bh,
               st.rng.range(W - bw), st.rng.range(H - bh), ROP_COPY);
    }
    ++st.fired;
}

// ---------------------------------------------------------------------------
//  one stage, one continuous effect. `local` is seconds into the stage.
// ---------------------------------------------------------------------------
template <class G, class P>
static void runStage(G& g, P& gx, ShowState& st, int stage, double local, double dt)
{
    (void)dt;
    int W = g.width(), H = g.height();

    // every stage paints continuously; the rate is per stage
    const double rates[STAGE_COUNT] = { 45.0, 45.0, 45.0, 45.0, 30.0,
                                        45.0, 45.0, 45.0, 45.0, 60.0 };
    double rate = rates[stage];
    int n = (int)(rate * dt);
    if (n < 1) n = 1;

    switch (stage)
    {
    case 0:
        stageAddXY(g, 1 + (int)(local * 0.15));
        break;

    case 1:
        stageAddHue(g, (int)(360 * local * 0.7) - (int)(360 * (local - dt) * 0.7) + 6);
        break;

    case 2:
        stageAddXor(g, 1 + (int)(local * 0.2));
        for (int i = 0; i < 6; ++i) stageBalls(g, st.balls, 10);
        break;

    case 3:
        for (int i = 0; i < n; ++i) stageInvertJitter(g, st.rng, 3);
        break;

    case 4:
        stageSine(g, (int)(local * 240.0), 25);
        for (int i = 0; i < 2; ++i) stageBeziers(g, st.rng, st.bez, 1);
        break;

    case 5:
        stageDouble(g);
        break;

    case 6:
        stageIndexMod(g, st.frame * 3 + 1);
        break;

    case 7:
    {
        uint32_t c = st.hue6.next(3);
        stageIndexHue(g, st.frame * 3 + 1,
                      ((c >> 16) & 0xFF) | (c & 0x0000FF00u) | ((c & 0xFF) << 16));
    }
        break;
        break;

    case 8:
        for (int i = 0; i < n; ++i) stageWrapBlit(g, st.rng);
        break;

    default:
        for (int i = 0; i < n; ++i) stageWhiteNoise(g, st.rng);
        break;
    }
    (void)W; (void)H; (void)gx;
}

// ---------------------------------------------------------------------------
//  runShow
// ---------------------------------------------------------------------------
template <class G, class P, class Sink>
static void runShow(G& g, P& gx, ShowState& st, double sec, double dt, Sink& sink)
{
    ++st.frame;

    int stage = stageAt(sec);
    if (stage != st.stage)
    {
        // the original's InvalidateRect(0, 0, 0) between stages: the only
        // moment the desktop is allowed to come back
        if (st.stage >= 0) g.restore();
        st.stage = stage;
        st.nextTick = 0.0;
        if (stage >= 0)
        {
            st.fired = 0;
            sink(stage, stage, sec);
        }
    }

    if (stage < 0)
    {
        leadIn(g, gx, st, sec);
        return;
    }

    double local = sec - STAGES[stage].begin;
    runStage(g, gx, st, stage, local, dt);
}
