// ============================================================================
//  shaders.h -- the portable half of KIC 8462852
//  Nothing in here touches Windows: it is pure C++ that fills a 32-bit pixel
//  buffer, plus the bytebeat generator. That means the exact same code that
//  the exe runs can be rendered frame-by-frame offline for previews.
// ============================================================================
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

// ---------------------------------------------------------------------------
//  shared state (the exe and the offline preview both fill these in)
// ---------------------------------------------------------------------------
static const double SHOW_LENGTH = 62.5;   // seconds of payload
static const int    SAMPLE_RATE = 8000;   // Hz -- bytebeat heritage

static int  g_W = 0, g_H = 0;             // render buffer size
static std::vector<uint32_t> g_fb;        // frame being rendered
static std::vector<uint32_t> g_prev;      // previous frame (feedback source)

// ---------------------------------------------------------------------------
//  tiny helpers
// ---------------------------------------------------------------------------
static inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static inline int   clampi(int v, int a, int b)       { return v < a ? a : (v > b ? b : v); }

static inline uint32_t packf(float r, float g, float b)
{
    int R = (int)(r * 255.0f + 0.5f);
    int G = (int)(g * 255.0f + 0.5f);
    int B = (int)(b * 255.0f + 0.5f);
    R = clampi(R, 0, 255); G = clampi(G, 0, 255); B = clampi(B, 0, 255);
    return 0xFF000000u | ((uint32_t)R << 16) | ((uint32_t)G << 8) | (uint32_t)B;
}

// cosine palette -- the workhorse of every GDI-ware shader since forever
static inline uint32_t palette(float v)
{
    v *= 6.28318530718f;
    return packf(0.5f + 0.5f * cosf(v),
                 0.5f + 0.5f * cosf(v + 2.09439510239f),
                 0.5f + 0.5f * cosf(v + 4.18879020479f));
}

static inline uint32_t paletteBlue(float v)
{
    v *= 6.28318530718f;
    float a = 0.5f + 0.5f * cosf(v);
    float b = 0.5f + 0.5f * sinf(v * 1.7f);
    return packf(0.10f + 0.35f * a, 0.25f + 0.55f * a, 0.55f + 0.45f * b);
}

static inline uint32_t paletteFire(float v)
{
    v *= 6.28318530718f;
    float a = 0.5f + 0.5f * cosf(v);
    return packf(0.45f + 0.55f * a, 0.25f * a + 0.15f * a * a, 0.05f * a * a * a);
}

static inline uint32_t samplePrev(int x, int y)
{
    x = clampi(x, 0, g_W - 1);
    y = clampi(y, 0, g_H - 1);
    return g_prev[(size_t)y * g_W + x];
}

// A 4096-entry sine table and two 1024-entry palette tables, rebuilt once per
// frame. This is what makes per-pixel shaders affordable at 60 fps; on Windows
// sinf()/cosf() are slow enough that a naive plasma drops to about 30 fps.
#define SIN_N    4096
#define SIN_INV  (4096.0f / 6.28318530718f)
#define PAL_N    1024

static float    g_sinTab[SIN_N + 1];
static uint32_t g_pal[PAL_N];
static uint32_t g_palB[PAL_N];
static bool     g_tabReady = false;

static void buildTables(float hue)
{
    if (!g_tabReady)
    {
        for (int i = 0; i <= SIN_N; ++i)
            g_sinTab[i] = sinf((float)i * 6.28318530718f / SIN_N);
        g_tabReady = true;
    }
    for (int i = 0; i < PAL_N; ++i)
    {
        float v = hue + (float)i / PAL_N;
        g_pal[i]  = palette(v);
        g_palB[i] = paletteBlue(v);
    }
}

// radians -> sine, ~1e-3 accurate, positive arguments only (that is all we use)
static inline float fastSin(float a)
{
    float f = a * SIN_INV;
    int   i = (int)f;
    i &= (SIN_N - 1);
    float frac = f - (float)(int)f;
    return g_sinTab[i] + (g_sinTab[i + 1] - g_sinTab[i]) * frac;
}

static inline int palIdx(float v)
{
    int i = (int)(v * PAL_N);
    return i & (PAL_N - 1);
}

static inline uint32_t lfsrNoise(uint32_t& s)
{
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    return s;
}

// ---------------------------------------------------------------------------
//  BYTEBEAT
//  t is the sample counter at 8 kHz.  Each style is a formula in the fine
//  tradition of salinewin.exe / Trihydridoarsenic / the whole bytebeat
//  library on dollchan.  Returned value is a signed 8-bit sample.
// ---------------------------------------------------------------------------
static inline int beatSample(uint32_t t, int style)
{
    uint32_t v = 0;
    switch (style)
    {
    case 0:  // slow, wide drone -- the intro
        v = ((t >> 3) | (t >> 6)) * 3 + ((t >> 9) * (t >> 11 & 7));
        break;
    case 1:  // the classic banger
        v = (t * 5 & t >> 7) | (t * 3 & t >> 10);
        break;
    case 2:  // EAS-alarm-ish, wobbly, angry
        v = (t >> 7 | t | t >> 6) * 10 + 4 * ((t & t >> 13) | t >> 6);
        break;
    case 3:  // sierpinski melody
        v = (t * (t >> 5 | t >> 8)) >> ((t >> 16) & 3);
        break;
    case 4:  // crunchy, bitcrushed chords
        v = (t * t >> 7) & (t >> 3) & 0x7F;
        break;
    case 5:  // tunnel chug
        v = ((t >> 2) & 255) * ((t >> 11) & 3) + (t >> 4 & 0x30);
        break;
    case 6:  // static / noise storm
        v = (t >> 1) ^ (t >> 5) ^ (t * 7 >> 9);
        break;
    default:
        v = t * 5 & t >> 7;
        break;
    }
    return (int)(int8_t)(v & 0xFF);
}

static int styleFor(double sec)
{
    if (sec < 3.2)  return 0;
    if (sec < 9.5)  return 1;
    if (sec < 15.5) return 2;
    if (sec < 21.0) return 3;
    if (sec < 27.0) return 4;
    if (sec < 34.0) return 5;
    if (sec < 40.0) return 2;
    if (sec < 47.0) return 4;
    if (sec < 54.0) return 6;
    return 0;
}

static float envelopeFor(double sec)
{
    if (sec <= 0.0 || sec >= SHOW_LENGTH) return 0.0f;
    if (sec < 2.0) return (float)(sec / 2.0);                    // fade in
    if (sec > SHOW_LENGTH - 4.5) return (float)((SHOW_LENGTH - sec) / 4.5); // fade out
    return 1.0f;
}

// ---------------------------------------------------------------------------
//  VISUALS -- the "shaders"
//  Everything writes into g_fb.  Feedback passes read g_prev.
// ---------------------------------------------------------------------------

// 0 -- intro: near black, faint drifting grid, CRT scanlines
static void shIntro(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    float pulse = 0.05f + 0.07f * beat;
    for (int y = 0; y < g_H; ++y)
    {
        float fy = (float)y / g_H;
        for (int x = 0; x < g_W; ++x)
        {
            float fx = (float)x / g_W;
            float d  = sqrtf((fx - 0.5f) * (fx - 0.5f) + (fy - 0.5f) * (fy - 0.5f));
            // (angles below are kept positive so fastSin's truncation is valid)
            float v  = pulse + 0.40f * clampf(1.0f - d * 2.2f, 0.0f, 1.0f)
                     * (0.55f + 0.45f * fastSin(d * 40.0f + (6.28318530718f - T * 5.0f)))
                     + 0.05f * fastSin(fx * 9.0f + T * 0.4f);
            if ((y % 3) == 0) v *= 0.62f;
            dst[(size_t)y * g_W + x] = packf(v * 0.30f, v * 0.62f, v);
        }
    }
}

// 1 -- plasma
static void shPlasma(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    float bright = 0.72f + 0.5f * beat;
    float ax = T * 0.9f, ay = 6.28318530718f - T * 0.7f + 6.28318530718f;
    float diag = T * 1.3f;
    float rad  = 6.28318530718f * 4.0f - T * 2.2f;
    for (int y = 0; y < g_H; ++y)
    {
        float fy = (float)y / g_H;
        float rowB = fastSin(fy * 5.5f + ay);
        float rowD = fy * 8.5f + diag;
        float rowR = fy * 0.36f;                  // part of the radial phase
        float k = bright * (((y % 3) == 0) ? 0.78f : 1.0f);
        for (int x = 0; x < g_W; ++x)
        {
            float fx = (float)x / g_W;
            float dx = fx - 0.5f, dy = fy - 0.5f;
            float v = fastSin(fx * 7.0f + ax)
                    + rowB
                    + fastSin(fx * 8.5f + rowD)
                    + fastSin(sqrtf(dx * dx + dy * dy) * 22.0f + rad + rowR);
            // v is roughly -4..4; 0.09 turns per unit keeps the full palette
            // in play, exactly like palette(v * 0.09f) used to
            uint32_t c = g_pal[palIdx(v * 0.09f + T * 0.05f)];
            int R = (int)(((c >> 16) & 0xFF) * k); if (R > 255) R = 255;
            int G = (int)(((c >> 8) & 0xFF) * k);  if (G > 255) G = 255;
            int B = (int)((c & 0xFF) * k);         if (B > 255) B = 255;
            dst[(size_t)y * g_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
        }
    }
}

// 2 -- anaglyph / RGB channel split + horizontal glitch bands
//      (Trihydridoarsenic's signature move, done on our own buffer)
static void shAnaglyph(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    int amp = (int)(6.0f + 26.0f * beat + 10.0f * sinf(T * 1.7f));
    for (int y = 0; y < g_H; ++y)
    {
        // which horizontal band is displaced, and by how much
        int band = (int)(T * 6.0f) + y / 24;
        int off  = (((band * 2654435761u) >> 8) & 0x3F) - 32;
        int rowOff = ((y / 24) % 3 == 0) ? off * 2 : off / 3;

        for (int x = 0; x < g_W; ++x)
        {
            int sx = x + rowOff;
            uint32_t a = samplePrev(sx + amp, y);
            uint32_t b = samplePrev(sx, y);
            uint32_t c = samplePrev(sx - amp, y);
            uint32_t px = 0xFF000000u
                        | (a & 0x00FF0000u)     // red   shifted right
                        | (b & 0x0000FF00u)     // green centred
                        | (c & 0x000000FFu);    // blue  shifted left
            dst[(size_t)y * g_W + x] = px;
        }
    }
}

// 3 -- sierpinski gasket, scrolling, with a bouncing ball drawn on top
//      (Salinewin payload 3 did the same trick: x^y shader + circle)
static void shSierpinski(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    int scroll = (int)(T * 26.0f);
    int scrollY = (int)(T * 9.0f);
    for (int y = 0; y < g_H; ++y)
    {
        int gy = (y + scrollY) & 0x1FF;
        for (int x = 0; x < g_W; ++x)
        {
            int gx = (x + scroll) & 0xFFF;
            bool on = ((gx & gy) == 0);
            float band = (float)((y + scrollY) % 64) / 64.0f;
            float k = on ? (0.75f + 0.35f * beat) : 0.04f;
            uint32_t c = on ? g_pal[palIdx(band * 0.5f + 0.001f)]
                            : g_palB[palIdx(band + 0.001f)];
            int R = (int)(((c >> 16) & 0xFF) * k);
            int G = (int)(((c >> 8) & 0xFF) * k);
            int B = (int)((c & 0xFF) * k);
            R = clampi(R, 0, 255); G = clampi(G, 0, 255); B = clampi(B, 0, 255);
            dst[(size_t)y * g_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
        }
    }
}

// 4 -- sine-wave melt: everything the screen ever showed slides sideways
static void shWarp(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    float amp = 18.0f + 46.0f * beat;
    for (int y = 0; y < g_H; ++y)
    {
        float fy = (float)y;
        int dx = (int)(amp * sinf(fy * 0.045f + T * 4.0f)
                     + amp * 0.5f * sinf(fy * 0.011f - T * 2.0f));
        float tint = 0.75f + 0.35f * sinf(fy * 0.02f + T * 3.0f);
        for (int x = 0; x < g_W; ++x)
        {
            uint32_t c = samplePrev(x + dx, y);
            float fx = (float)x / g_W;
            // injected light: the melt keeps something to melt
            float glow = 0.16f + 0.14f * sinf(fx * 9.0f + T * 3.5f)
                              + 0.10f * sinf(fy * 0.05f - T * 6.0f);
            int R = (int)(((c >> 16) & 0xFF) * tint + glow * 140.0f);
            int G = (int)(((c >> 8) & 0xFF) * (0.7f + 0.4f * sinf(T * 2.0f)) + glow * 90.0f);
            int B = (int)((c & 0xFF) * (1.4f - tint) + glow * 220.0f);
            R = clampi(R, 0, 255); G = clampi(G, 0, 255); B = clampi(B, 0, 255);
            dst[(size_t)y * g_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
        }
    }
}

// 5 -- feedback tunnel (MEMZ's party trick, except MEMZ blitted the desktop)
static void shTunnel(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    float cx = g_W * 0.5f + sinf(T * 0.9f) * g_W * 0.16f;
    float cy = g_H * 0.5f + cosf(T * 1.3f) * g_H * 0.16f;
    float zoom = 0.972f - 0.012f * beat;
    for (int y = 0; y < g_H; ++y)
    {
        float dy = (float)y - cy;
        for (int x = 0; x < g_W; ++x)
        {
            float dx = (float)x - cx;
            int sx = (int)(cx + dx * zoom);
            int sy = (int)(cy + dy * zoom);
            uint32_t c = samplePrev(sx, sy);
            float r = sqrtf(dx * dx + dy * dy) * 0.012f;
            float k = 0.46f + 0.30f * sinf(r * 2.2f - T * 9.0f);
            k *= (0.90f + 0.30f * beat);
            float core = clampf(r * 0.55f, 0.0f, 1.0f);
            float glow = (10.0f + 16.0f * sinf(r * 4.0f + T * 4.0f)
                              + 8.0f * beat) * core;
            int R = (int)(((c >> 16) & 0xFF) * k + glow * 0.6f);
            int G = (int)(((c >> 8) & 0xFF) * k * 1.1f + glow * 0.9f);
            int B = (int)((c & 0xFF) * k * 1.4f + glow * 1.5f);
            if (R > 255) R = 255; if (G > 255) G = 255; if (B > 255) B = 255;
            dst[(size_t)y * g_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
        }
    }
}

// 6 -- dark static soup, used under the error-icon swarm
static void shSoup(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    uint32_t seed = 0x9E3779B9u ^ (uint32_t)(T * 1000.0f);
    for (int y = 0; y < g_H; ++y)
    {
        for (int x = 0; x < g_W; ++x)
        {
            uint32_t n = lfsrNoise(seed) & 0x3F;
            float v = 0.05f + 0.22f * (float)n / 63.0f + 0.10f * beat;
            float wave = 0.5f + 0.5f * sinf((x + y) * 0.02f + T * 5.0f);
            dst[(size_t)y * g_W + x] = packf(v * 0.3f, v * 0.75f, v * (1.0f + wave));
        }
    }
}

// 7 -- band displacement + negative rows (the "is my GPU ok" payload)
static void shBands(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    int frame = (int)(T * 24.0f);
    for (int y = 0; y < g_H; ++y)
    {
        int band = y / 12;
        uint32_t h = (uint32_t)(band * 2654435761u + frame * 40503u);
        int off = (int)(h % (uint32_t)(g_W / 2)) - g_W / 4;
        int shift = (int)(h >> 7) % 5;           // channel channel-shift
        bool neg = ((h >> 11) % 7) == 0;
        for (int x = 0; x < g_W; ++x)
        {
            uint32_t c = samplePrev(x + off, y);
            uint32_t px;
            switch (shift)
            {
            case 0: px = c; break;
            case 1: px = (c & 0xFFFF0000u) | ((c & 0xFF) << 8) | ((c >> 8) & 0xFF); break;
            case 2: px = ((c & 0xFF) << 16) | (c & 0x00FF00FFu); break;
            case 3: px = (c & 0x00FFFFFFu) | (((c >> 16) & 0xFF) << 0); break;
            default: px = (c >> 8) | ((c & 0xFF) << 24); break;
            }
            if (neg) px ^= 0x00FFFFFFu;
            if ((h >> 13) & 1) { // mild brightness jitter, keeps strobe rate low
                int m = 0.92f * 256;
                int R = (int)(((px >> 16) & 0xFF) * m >> 8);
                int G = (int)(((px >> 8) & 0xFF) * m >> 8);
                int B = (int)((px & 0xFF) * m >> 8);
                px = 0xFF000000u | (R << 16) | (G << 8) | B;
            }
            dst[(size_t)y * g_W + x] = px | 0xFF000000u;
        }
    }
}

// 8 -- blue static (Salinewin's last payload, minus the MBR overwrite)
static void shStatic(float T, float beat)
{
    uint32_t* dst = g_fb.data();
    uint32_t seed = (uint32_t)(T * 100000.0f) | 1u;
    for (int y = 0; y < g_H; ++y)
    {
        int roll = ((int)(T * 900.0f) + y * 7) % g_H;
        for (int x = 0; x < g_W; ++x)
        {
            uint32_t n = lfsrNoise(seed) & 0xFF;
            uint32_t c = samplePrev(x, roll);
            int R = (int)(n * 0.25f);
            int G = (int)(n * 0.65f + ((c >> 8) & 0xFF) * 0.4f);
            int B = (int)(n * 1.0f + (c & 0xFF) * 0.5f);
            R = clampi(R, 0, 255); G = clampi(G, 0, 255); B = clampi(B, 0, 255);
            dst[(size_t)y * g_W + x] = 0xFF000000u | (R << 16) | (G << 8) | B;
            if ((y & 3) == 0) dst[(size_t)y * g_W + x] = 0xFF000000u;
        }
    }
}

// 9 -- finale: burn out to white, fall back to black, then the credits
static void shFinale(float T, float)
{
    uint32_t* dst = g_fb.data();
    float w = clampf((float)((T - 54.0) / 2.4), 0.0f, 1.0f);              // -> white
    float b = clampf((float)((T - 57.5) / 1.6), 0.0f, 1.0f);              // -> black
    for (int y = 0; y < g_H; ++y)
    {
        for (int x = 0; x < g_W; ++x)
        {
            uint32_t c = samplePrev(x, y);
            float R = ((c >> 16) & 0xFF) * (1.0f - w) + 255.0f * w;
            float G = ((c >> 8) & 0xFF) * (1.0f - w) + 255.0f * w;
            float B = (c & 0xFF) * (1.0f - w) + 255.0f * w;
            R *= (1.0f - b); G *= (1.0f - b); B *= (1.0f - b);
            int ri = clampi((int)R, 0, 255);
            int gi = clampi((int)G, 0, 255);
            int bi = clampi((int)B, 0, 255);
            dst[(size_t)y * g_W + x] = 0xFF000000u | (ri << 16) | (gi << 8) | bi;
        }
    }
}

static int shaderIndexFor(double sec)
{
    if (sec < 3.2)  return 0;
    if (sec < 9.5)  return 1;
    if (sec < 15.5) return 2;
    if (sec < 21.0) return 3;
    if (sec < 27.0) return 4;
    if (sec < 34.0) return 5;
    if (sec < 40.0) return 6;
    if (sec < 47.0) return 7;
    if (sec < 54.0) return 8;
    return 9;
}

static void renderShaders(int idx, float T, float beat)
{
    buildTables(T * 0.05f);
    switch (idx)
    {
    case 0: shIntro(T, beat);      break;
    case 1: shPlasma(T, beat);     break;
    case 2: shAnaglyph(T, beat);   break;
    case 3: shSierpinski(T, beat); break;
    case 4: shWarp(T, beat);       break;
    case 5: shTunnel(T, beat);     break;
    case 6: shSoup(T, beat);       break;
    case 7: shBands(T, beat);      break;
    case 8: shStatic(T, beat);     break;
    default: shFinale(T, beat);    break;
    }
}

