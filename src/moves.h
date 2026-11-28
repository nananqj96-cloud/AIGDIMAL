// ============================================================================
//  moves.h -- seven movements, written for this program.
//
//  These are not salinewin's shaders. What they borrow is the vocabulary and
//  the knowledge of why it works:
//
//    * COLORREF is 0x00BBGGRR, so per-pixel addition carries out of red into
//      green and out of green into blue. Doing arithmetic in that order gives
//      the specific rainbow drift the genre has, which is impossible to get
//      with straight RGB arithmetic.
//    * a shader should read the desktop, mangle it, write it back, and never
//      be given a clean frame -- the drift is the effect
//    * SRCINVERT against your own offset screen is the cheapest way to make a
//      machine look like it is being electrocuted
//    * index arithmetic, (t * i) % mod, gives interference patterns for free
//    * pulling rectangles in from outside the screen wraps the desktop round
//      on itself; reading outside the DC instead just erases it
//
//  What is new is the timing: every movement reads a Clock and every visible
//  change is gated to a beat, a bar or a movement boundary, so the picture
//  changes exactly when the track does.
// ============================================================================
#pragma once

#include "gfx.h"
#include "clock.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------------------------
//  scratch + COLORREF conversion
//
//  The design decision that keeps this from turning into a grey noise field:
//  every movement draws from a BASE frame that is re-captured on the downbeat
//  (see payload_run.h), rather than eating its own output every frame. Inside a
//  bar the effect animates against the beat; on the bar line the desktop snaps
//  back and starts again. That is both what makes the picture read, and what
//  makes the visual change land exactly on the musical one.
// ---------------------------------------------------------------------------
static std::vector<uint32_t> g_buf, g_tmp;
static int g_bw = 0, g_bh = 0;

template <class G>
static uint32_t* scratch(G& g)
{
    if (g_bw != g.width() || g_bh != g.height())
    {
        g_bw = g.width();
        g_bh = g.height();
        g_buf.assign((size_t)g_bw * g_bh, 0u);
        g_tmp.assign((size_t)g_bw * g_bh, 0u);
    }
    return g_buf.data();
}

// hue wheel, the one the genre uses for its balls and lines
struct Hue
{
    int stage = 0, r = 0, g = 0, b = 0;
    uint32_t next(int shift)
    {
        switch (stage)
        {
        case 0: r = 255; b = 0; if (g < 255) g += shift; else ++stage; break;
        case 1: g = 255; b = 0; if (r > 0)   r -= shift; else ++stage; break;
        case 2: g = 255; r = 0; if (b < 255) b += shift; else ++stage; break;
        case 3: b = 255; r = 0; if (g > 0)   g -= shift; else ++stage; break;
        case 4: b = 255; g = 0; if (r < 255) r += shift; else ++stage; break;
        default: r = 255; g = 0; if (b > 0)   b -= shift; else stage = 0; break;
        }
        r = r < 0 ? 0 : (r > 255 ? 255 : r);
        g = g < 0 ? 0 : (g > 255 ? 255 : g);
        b = b < 0 ? 0 : (b > 255 ? 255 : b);
        return rgbPack(r, g, b);
    }
};

// ===========================================================================
//  mangle -- shared geometric damage.
//
//  Before any movement applies its own colour work, the base frame gets torn:
//  horizontal bands are displaced, some of them several times, and a handful
//  are scaled. This is the part that makes it read as damage rather than as a
//  filter, and it is driven by the clock, so the tearing gets worse as the
//  movement goes on and snaps hardest on the downbeat.
// ===========================================================================
template <class G, class P>
static const uint32_t* mangle(G& g, P& rng, const Clock& c,
                              const uint32_t* base, int severity)
{
    int W = g.width(), H = g.height();
    uint32_t* out = scratch(g);
    if (!base) return out;

    // start from the base, then displace bands in place
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
            out[(size_t)y * W + x] = base[(size_t)y * W + x];

    int bands = 6 + severity * 3 + (int)(c.kick * 6.0f);
    int reach = 16 + severity * 22 + (int)(c.kick * 70.0f) + c.bar * 10;

    for (int i = 0; i < bands; ++i)
    {
        int bh = 6 + rng.range(H / (3 + severity));
        int y  = rng.range(H - bh);
        int off = rng.range(reach * 2 + 1) - reach;
        if (off == 0) off = 3;
        for (int yy = 0; yy < bh; ++yy)
        {
            int sy = y + yy;
            for (int x = 0; x < W; ++x)
            {
                int sx = x + off;
                if (sx < 0) sx += W;
                if (sx >= W) sx -= W;
                out[(size_t)sy * W + x] = base[(size_t)sy * W + sx];
            }
        }
    }

    // smear: grab a band and repeat it down the screen a few times
    for (int i = 0; i < 2 + severity / 2; ++i)
    {
        int bh = 10 + rng.range(H / 8);
        int y  = rng.range(H - bh * 4);
        int rep = 2 + rng.range(3);
        for (int r = 1; r <= rep; ++r)
            for (int yy = 0; yy < bh; ++yy)
            {
                int dy = y + yy + r * bh;
                if (dy >= H) break;
                for (int x = 0; x < W; ++x)
                    out[(size_t)dy * W + x] = out[(size_t)(y + yy) * W + x];
            }
    }

    // vertical tears from movement 2 onward, not just the loud ones
    if (severity >= 1)
    {
        for (int i = 0; i < 3 + severity; ++i)
        {
            int bw = 10 + rng.range(W / 4);
            int x  = rng.range(W - bw);
            int off = rng.range(reach) - reach / 2;
            for (int yy = 0; yy < H; ++yy)
            {
                int sy = yy + off;
                if (sy < 0) sy += H;
                if (sy >= H) sy -= H;
                for (int xx = 0; xx < bw; ++xx)
                    out[(size_t)yy * W + x + xx] = base[(size_t)sy * W + x + xx];
            }
        }
    }
    return out;
}

// ===========================================================================
//  SMEAR -- the four-way edge drag from salinewin's profect()/shader4()
//
//  BitBlt the whole screen onto itself four times, offset by a few dozen pixels
//  in each direction. Each pass drags the far edge across the frame, so the
//  desktop smears into itself instead of sitting there being recognisable.
//  This is the cheapest way to make a desktop stop looking like a desktop, and
//  it is why their scenes read as damage rather than as a filter.
// ===========================================================================
template <class G>
static void smear(G& g, int amount)
{
    int W = g.width(), H = g.height();
    if (amount <= 0) return;
    if (amount > W / 3) amount = W / 3;
    if (amount > H / 3) amount = H / 3;

    // Blit the overlapping part only, in each direction. The edge band that is
    // left over keeps whatever was already there, which is what a real BitBlt
    // of an out-of-range source does -- the earlier version read past the edge
    // and painted the screen black.
    g.blit(amount, 0, W - amount, H, 0, 0, ROP_COPY);        // dragged right
    g.blit(0, 0, W - amount, H, amount, 0, ROP_COPY);        // dragged left
    g.blit(0, amount, W, H - amount, 0, 0, ROP_COPY);        // dragged down
    g.blit(0, 0, W, H - amount, 0, amount, ROP_COPY);        // dragged up
}

// ===========================================================================
//  RAINBOW -- the one effect the user asked for by name, shared by all seven
//
//  Desktop luminance becomes the position along a hue wheel, and the wheel
//  turns. Two things keep it saturated instead of pastel:
//
//    * each channel is soft-kneed toward its extreme, so the wheel keeps its
//      chroma where a plain cosine blend would average out to grey
//    * the phase is quantised to 32 steps per beat, so the colour *steps* on
//      the kick rather than sliding smoothly past it
//
//  phase: where the wheel starts (0..1). gain: how hard it paints. quant:
//  snap the phase to the beat grid.
// ===========================================================================
template <class G>
static void rainbowPass(G& g, uint32_t* buf, const uint32_t* base,
                        float phase, float gain, int quant)
{
    int W = g.width(), H = g.height();
    const float steps = 32.0f;
    if (quant) phase = floorf(phase * steps) / steps;

    for (int y = 0; y < H; ++y)
    {
        for (int x = 0; x < W; ++x)
        {
            uint32_t s = base[(size_t)y * W + x];
            int lum = (cR(s) * 30 + cG(s) * 59 + cB(s) * 11) / 100;

            // hue follows luminance, plus a diagonal, so the screen is a
            // spectrum and not one flat colour per band
            float h = phase + (float)lum / 255.0f * 0.85f
                    + (float)((x * 3 + y * 5) & 255) / 255.0f * 0.15f;
            h -= floorf(h);
            float a = 6.2831853f * h;

            float r  = 0.5f + 0.5f * cosf(a);
            float gg = 0.5f + 0.5f * cosf(a - 2.0944f);
            float b  = 0.5f + 0.5f * cosf(a - 4.1888f);
            r  = r  * r  * (3.0f - 2.0f * r);       // soft knee, keeps chroma
            gg = gg * gg * (3.0f - 2.0f * gg);
            b  = b  * b  * (3.0f - 2.0f * b);

            float k = (0.25f + 0.75f * (float)lum / 255.0f) * gain;
            uint32_t o = base[(size_t)y * W + x];
            buf[(size_t)y * W + x] = rgbPack((int)(r * 255.0f * k) + cR(o) / 4,
                                             (int)(gg * 255.0f * k) + cG(o) / 4,
                                             (int)(b * 255.0f * k) + cB(o) / 4);
        }
    }
}

// ===========================================================================
//  MOVEMENT 0 -- drift
//  The opening movement: nothing flashes, nothing inverts. The desktop slides
//  by a fraction of the beat, its colour channels rotate a little further every
//  bar, and by the end of the movement it is visibly wrong but still completely
//  readable. This is the part that makes the later movements feel earned.
// ===========================================================================
template <class G, class P>
static void moveDrift(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // the whole frame slides with the beat, and a slow drift rides underneath
    int slide = (int)(6.0f * (float)c.beat) + (int)(42.0f * c.kick)
              + (int)(18.0f * sinf(6.2831853f * c.barPhase));
    int vert  = (int)(24.0f * sinf(6.2831853f * c.movePhase * 2.0f));

    // damage the desktop before doing anything subtle to it
    smear(g, 24 + (int)(60.0f * c.kick) + (int)(c.bar * 12) + (int)(c.beat * 3));

    // a diagonal band of the desktop is copied over itself, wrapped
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            int sx = ((x + slide) % W + W) % W;
            int sy = ((y + vert) % H + H) % H;
            uint32_t s = base[(size_t)sy * W + sx];

            // channel rotation per bar: the "drift" the movement is named for
            int rot = (c.bar + (c.kick > 0.3f ? 1 : 0)) & 3;
            int r = cR(s), gc = cG(s), b = cB(s);
            for (int i = 0; i < rot; ++i) { int t2 = r; r = gc; gc = b; b = t2; }
            buf[(size_t)y * W + x] = rgbPack(r, gc, b);
        }
    g.dib(0, 0, W, H, buf, W, H);

    // the rainbow wash, one slow turn per movement, stepped per beat
    rainbowPass(g, buf, base, 0.15f + (float)c.beat * 0.03f, 0.55f, 0);
    g.dib(0, 0, W, H, buf, W, H);

    // tiles shoved out of place, more of them on the kick
    int tiles = 2 + (int)(c.beat) % 3 + (c.kick > 0.5f ? 3 : 0);
    for (int i = 0; i < tiles; ++i)
    {
        int tw = 80 + (int)(rng.next() % 240);
        int th = 60 + (int)(rng.next() % 200);
        int sx = (int)(rng.next() % (uint32_t)W);
        int sy = (int)(rng.next() % (uint32_t)H);
        int dx = sx + (int)(rng.next() % 61) - 30;
        int dy = sy + (int)(rng.next() % 41) - 20;
        g.blit(dx, dy, tw, th, sx, sy, ROP_COPY);
    }
}


// ===========================================================================
//  MOVEMENT 1 -- pulse
//  The whole desktop is pushed through a rotating HSL-style palette, one full
//  turn per beat, plus a diagonal ramp so the hue is not uniform across the
//  screen. Then the frame kicks -- expands out of centre -- on the kick drum.
//
//  Plain "rgb += n" was the obvious move here and it looked pastel: a light
//  window is already near the top of every channel, so adding a constant tips
//  it into grey-white. Remapping luminance onto a rotating hue keeps the darks
//  dark and cycles the picture through saturated colour instead.
// ===========================================================================
template <class G, class P>
static void movePulse(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // the wheel advances a quarter turn per bar and snaps to 32 steps inside
    // each beat, so it visibly *steps* on the kick instead of sliding
    float phase = (float)c.bar * 0.25f + (float)c.beatInBar * 0.0625f
                + 0.55f * (1.0f - c.kick);
    rainbowPass(g, buf, base, phase, 1.6f, 1);

    // colour bands that flash on the downbeat: three hard stripes of the wheel
    // 180 degrees apart, at full brightness for the first third of the beat
    if (c.kick > 0.15f)
    {
        int band = (int)(c.kick * 26.0f) + 6;
        for (int y = 0; y < H; y += band * 2)
        {
            float h = phase + 0.5f;
            h -= floorf(h);
            float a = 6.2831853f * h;
            int r = (int)((0.5f + 0.5f * cosf(a)) * 255.0f);
            int gc = (int)((0.5f + 0.5f * cosf(a - 2.0944f)) * 255.0f);
            int b = (int)((0.5f + 0.5f * cosf(a - 4.1888f)) * 255.0f);
            g.pat(0, y, W, band, ROP_XOR, rgbPack(r, gc, b));
        }
    }

    g.dib(0, 0, W, H, buf, W, H);

    // the kick: expand out of centre, all the way to a fifth of the screen
    if (c.kick > 0.02f)
    {
        int z = (int)(190.0f * c.kick);
        g.stretch(-z, -z, W + z * 2, H + z * 2, 0, 0, W, H, ROP_COPY);
    }
}

// ===========================================================================
//  MOVEMENT 2 -- moire
//  XOR gradient: each pixel's value depends on x^y, so the desktop breaks into
//  hard triangular structure instead of a smooth ramp. A hue-coloured ball
//  jumps to a new position on every beat and leaves a trail, because nothing
//  ever clears the screen.
// ===========================================================================
struct Ball
{
    double x = 0.5, y = 0.5;
    Hue hue;
};

template <class G, class P>
static void moveMoire(G& g, P& rng, const Clock& c, Ball& ball, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // the xor step changes on every beat, so the structure rebuilds with the
    // kick. coarse bands (>>4) rather than per-pixel noise: at 4 px a band the
    // pattern reads as triangles, at 1 px it reads as dither and just looks
    // like static, which is movement 6's job
    uint32_t step = 3u + (uint32_t)c.beat * 2u + (uint32_t)(c.kick * 9.0f);
    uint32_t mid  = 0x0F0F0F0Fu + (uint32_t)(c.bar * 0x11111111u);

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            uint32_t s = base[(size_t)y * W + x];
            uint32_t gx = (uint32_t)(x >> 3), gy = (uint32_t)(y >> 3);
            uint32_t m = (((gx * step) ^ (gy * step)) & 0xFFu);
            uint32_t v = toCR(s) ^ (m * mid);
            buf[(size_t)y * W + x] = fromCR(v);
        }
    g.dib(0, 0, W, H, buf, W, H);

    // hue wash over the xor structure, rotating per bar
    rainbowPass(g, buf, base, (float)c.bar * 0.33f + (float)c.beat * 0.02f, 0.75f, 1);
    g.dib(0, 0, W, H, buf, W, H);

    // the screen is shifted in a different direction every beat, so the
    // structure crawls over a desktop that is itself out of place
    smear(g, 30 + (int)(50.0f * c.kick) + (int)(c.bar * 8));

    // the ball teleports on every beat and drags a rainbow trail
    if (c.onBeat)
    {
        ball.x = (double)(rng.next() % (uint32_t)W);
        ball.y = (double)(rng.next() % (uint32_t)H);
    }
    int r = 70 + (int)(70.0f * c.kick) + (int)(c.bar * 4);
    int cx = (int)ball.x, cy = (int)ball.y;

    // ring first, then the disc: inverting over the fill turned the ball into a
    // black hole with a white outline
    g.invertEllipse(cx, cy, r + 16, r + 16);
    g.disc(cx, cy, r, 0x00FFFFFFu);
    for (int i = 0; i < 4; ++i)
    {
        float a = 6.2831853f * ((float)i / 4.0f + (float)c.beatPhase);
        g.disc(cx + (int)(cosf(a) * (r + 26)), cy + (int)(sinf(a) * (r + 26)),
               10 + (int)(26.0f * c.kick), 0x00FF00FFu);
    }
}


// ===========================================================================
//  MOVEMENT 3 -- buzz
//  The screen fights itself: it is XORed against a wrapped copy of itself at an
//  offset that breathes with the kick, so the worst of it lands on the beat.
//  Done in memory rather than with live SRCINVERT because XORing two frames
//  that are nearly identical goes black in every flat area -- including the
//  desktop wallpaper -- and a black screen is not interesting. The wrapped copy
//  means no edges fall off the screen, and a small lift keeps the structure
//  visible instead of eating it.
// ===========================================================================
template <class G, class P>
static void moveBuzz(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // the screen fights itself: several wrapped XOR passes over its own
    // contents, more of them on the downbeat, then a lift so flat areas do not
    // collapse to black (a plain SRCINVERT of two near-identical frames does)
    int passes = 2 + (int)(c.beat) % 2 + (c.kick > 0.4f ? 3 : 0);
    int reach  = 8 + (int)(34.0f * c.kick) + (int)(c.bar * 5);

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            uint32_t v = base[(size_t)y * W + x];
            for (int p = 0; p < passes; ++p)
            {
                int ox = (x + reach * (p + 1)) % W;
                int oy = (y + reach / 2 * (p + 1)) % H;
                v ^= base[(size_t)oy * W + ox];
            }
            // lift: keep it bright and readable
            buf[(size_t)y * W + x] = rgbPack(cR(v) / 2 + 110, cG(v) / 2 + 110, cB(v) / 2 + 110);
        }
    g.dib(0, 0, W, H, buf, W, H);

    // the rainbow, one full turn per bar, snapped to the beat: this is the
    // "rainbow on every kick" the movement needs
    rainbowPass(g, buf, base, (float)c.bar * 0.5f + (float)c.beatInBar * 0.25f, 1.15f, 1);
    g.dib(0, 0, W, H, buf, W, H);

    // and on the downbeat, a hard inversion of the whole screen
    if (c.beatInBar == 0 && c.kick > 0.55f)
        g.pat(0, 0, W, H, ROP_DSTINVERT, 0);

    // horizontal shears, one per beat
    int sh = 20 + (int)(rng.next() % 30);
    for (int i = 0; i < 3; ++i)
        g.blit((int)(rng.next() % 41) - 20, (int)(rng.next() % (uint32_t)H),
               W, sh, 0, (int)(rng.next() % (uint32_t)H), ROP_COPY);
}


// ===========================================================================
//  MOVEMENT 4 -- fold
//  rgb = (rgb * 2) % RGB(255,255,255) makes the hard postcard colours, and then
//  the frame is folded: a handful of strips are pulled in from the edge, so the
//  desktop wraps round on itself instead of sliding off. Only strips are
//  written, so the mangle underneath survives and the screen stays damaged
//  rather than becoming one flat colour field.
// ===========================================================================
template <class G, class P>
static void moveFold(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // fold depth breathes with the beat and the bar
    int d = 44 + (int)(26.0f * (float)c.beat) + (int)(80.0f * c.kick)
          + (int)(30.0f * c.barPhase);

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            int sx = x, sy = y;
            if (x > W - d) sx = W - 1 - x;                  // fold the right edge in
            if (y > H - d) sy = H - 1 - y;                  // and the bottom
            if (y > H - d) sx = (sx + (int)(sinf((float)y * 0.05f) * 18.0f) + W) % W;
            buf[(size_t)y * W + x] = base[(size_t)sy * W + sx];
        }

    // every other band is shifted, so the fold has a wobble rather than a seam
    int band = 22 + (int)(14.0f * c.kick);
    for (int y = band; y < H; y += band * 2)
        for (int x = 0; x < W; ++x)
            buf[(size_t)y * W + x] = base[(size_t)y * W + ((x + band * 3) % W)];

    g.dib(0, 0, W, H, buf, W, H);

    // the fold line itself, in the wheel's current colour
    rainbowPass(g, buf, base, 0.35f + (float)c.bar * 0.25f, 0.9f, 1);
    g.dib(0, 0, W, H, buf, W, H);

    // and the seam, drawn hard
    g.pat(W - d, 0, 3, H, ROP_XOR, 0x00FFFFFFu);
    g.pat(0, H - d, W, 3, ROP_XOR, 0x00FFFFFFu);
}


// ===========================================================================
//  MOVEMENT 5 -- interference
//  (t * i) % mod with i = pixel index. Change the modulus and the pattern
//  restructures completely. The modulus is a different prime every bar, so the
//  image reorganises four times per movement, in time.
// ===========================================================================
template <class G, class P>
static void moveInterference(G& g, P&, const Clock& c, const uint32_t* base)
{
    int W = g.width(), H = g.height();
    uint32_t* buf = scratch(g);

    // (t*i) % mod is the oldest trick in the genre and it still looks best:
    // a different modulus every bar, so the structure is new each scene
    uint32_t mod = 5u + (uint32_t)(c.bar * 3) + (uint32_t)(c.kick * 7.0f);

    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            uint32_t i = (uint32_t)(x + y * W);
            uint32_t m = ((i * mod) % (uint32_t)(W + 1));
            uint32_t s = base[(size_t)y * W + ((x + (int)m) % W)];
            // 9x on the colour, so the bands are saturated, not muddy
            buf[(size_t)y * W + x] = rgbPack(cR(s) * 9, cG(s) * 9, cB(s) * 9);
        }
    g.dib(0, 0, W, H, buf, W, H);

    // the rainbow at a different speed to the bands, so they beat against
    // each other like the tone and the modulator do
    rainbowPass(g, buf, base, (float)c.bar * 0.4f + (float)c.beat * 0.05f, 1.25f, 1);
    g.dib(0, 0, W, H, buf, W, H);

    // a tear that grows through the bar
    int tear = 40 + (int)(220.0f * c.barPhase) + (int)(60.0f * c.kick);
    int ty = (int)((float)H * c.barPhase);
    g.blit(tear, ty, W - tear, 24 + tear / 8, 0, ty, ROP_COPY);
    g.blit(-tear / 2, (ty + H / 2) % H, W, 18, 0, (ty + H / 3) % H, ROP_XOR);
}


// ===========================================================================
//  MOVEMENT 6 -- static
//  The loudest movement, and the only one that strobes. Noise bursts open on
//  the beat and close again, and on alternate beats the frame is a mangled,
//  doubled desktop instead -- so the strobe has a rhythm, there is still
//  structure to look at, and a 6 Hz beat does not mean a free-running strobe.
// ===========================================================================
template <class G, class P>
static void moveStatic(G& g, P& rng, const Clock& c, const uint32_t* base)
{
    int W = g.width(), h = g.height();
    uint32_t* buf = scratch(g);

    // noise gates open on every eighth note now, not every beat, and the
    // snow gets sparser as the movement burns out
    bool gate = (c.beatPhase < 0.5f) || (c.kick > 0.25f);
    int snow = gate ? 64 : 12;

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < W; ++x)
        {
            uint32_t s = base[(size_t)y * W + x];
            uint32_t n = rng.next();
            if ((int)(n % 100) < snow)
            {
                int v = (int)(n >> 24);
                buf[(size_t)y * W + x] = rgbPack(v, v, v);
            }
            else
            {
                // keep the desktop, rolled and dimmed, so the noise sits on top
                int sx = (x + (int)(c.beat * 26) + (int)(c.kick * 40)) % W;
                uint32_t o = base[(size_t)((y + (int)(c.bar * 18)) % h) * W + sx];
                buf[(size_t)y * W + x] = rgbPack(cR(o) * 3 / 4, cG(o) * 3 / 4, cB(o) * 3 / 4);
            }
        }
    g.dib(0, 0, W, h, buf, W, h);

    // the rainbow flickers with the noise, faster than any other movement
    rainbowPass(g, buf, base, (float)c.beat * 0.33f + (float)c.bar * 0.1f, 1.3f, 1);
    g.dib(0, 0, W, h, buf, W, h);

    // burnout: the last bar drops to every other scanline, then to black
    if (c.bar == BARS_PER_MOVE - 1)
    {
        int keep = c.barPhase < 0.5f ? 2 : (c.barPhase < 0.85f ? 4 : 8);
        for (int y = 0; y < h; y += keep)
            g.pat(0, y, W, keep - 1, ROP_BLACK, 0);
    }
}


// ===========================================================================
//  lead-in: the icon that follows the pointer, plus a trickle of small tiles on
//  the beat. Quiet on purpose -- the first thing the screen does is not damage.
// ===========================================================================
template <class G, class P>
static void leadIn(G& g, P& rng, const Clock& c)
{
    // (the cursor icon is drawn by runShow, after whatever the move painted)
    if (c.onBeat && (c.beat % 2) == 0)
    {
        int W = g.width(), H = g.height();
        int bw = 40 + rng.range(60), bh = 30 + rng.range(40);
        g.blit(rng.range(W - bw), rng.range(H - bh), bw, bh,
               rng.range(W - bw), rng.range(H - bh), ROP_COPY);
    }
}
