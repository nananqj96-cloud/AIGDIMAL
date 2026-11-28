// ============================================================================
//  bytebeat.h -- the track, locked to the same clock as the picture.
//
//  Every sample is generated from the integer sample counter plus a Clock
//  computed from that same counter, so:
//
//    * a movement change is a hard cut at an exact sample, and the picture cuts
//      on the identical sample
//    * the kick lands on beat boundaries and the picture reads its kick
//      envelope from the same formula (Clock::kick)
//    * each movement plays a different melody *and* a different drum kit, so
//      the change of scene is audible as well as visible
//
//  The tones are 8-bit bytebeat one-liners, signed so they wrap like the
//  original genre code. Drums are synthesised on top: a sine kick with a pitch
//  drop, and a hashed noise snare. Everything is 8 kHz mono.
// ============================================================================
#pragma once

#include "clock.h"

#include <cmath>
#include <cstdint>

// ---------------------------------------------------------------------------
//  tone bank -- one melody per movement
// ---------------------------------------------------------------------------
static inline uint32_t toneSample(uint32_t t, int style)
{
    switch (style)
    {
    case 0:  // drift: sparse, almost ambient, sits under the lead-in
        return (t >> 4) | (t >> 7) | ((t >> 11) & 0x0F);
    case 1:  // pulse: quarter-note arpeggio feeling, wide and clean
        return (t >> 3) * (((t >> 9) & 3) + 2) + ((t >> 12) & 0x1F);
    case 2:  // moire: xor bells, metallic
        return (t * 3 & (t >> 9)) ^ ((t >> 5) & (t >> 11));
    case 3:  // buzz: the crunchy one, harmonics fighting each other
        return (t * 5 & t >> 6) | (t * 3 & t >> 9) | (t >> 4);
    case 4:  // fold: descending figure, sounds like something collapsing
        return ((t * (5 - ((t >> 12) & 3))) >> (3 & (t >> 10))) | (t >> 3);
    case 5:  // interference: FM-ish wavering tone
        return (t * (t >> 8 & 3) + (t >> 3)) | ((t >> 9) & (t >> 4));
    default: // static: distorted, low, nasty
        return ((t >> 1) ^ (t >> 6) ^ (t * 11 >> 7)) | (t >> 2);
    }
}

// ---------------------------------------------------------------------------
//  drums
// ---------------------------------------------------------------------------
static inline float drumKick(uint32_t sinceBeat)
{
    if (sinceBeat > 2400) return 0.0f;                 // 300 ms of kick
    float x = (float)sinceBeat / 2400.0f;
    // pitch drop 120 Hz -> 45 Hz plus an exponential body
    float freq = 120.0f - 75.0f * x;
    float env  = expf(-x * 9.0f);
    float ph   = 6.2831853f * freq * (float)sinceBeat / (float)BEAT_RATE;
    return sinf(ph) * env * 0.55f;
}

static inline float drumSnare(uint32_t sinceBeat, uint32_t seed)
{
    if (sinceBeat > 1600) return 0.0f;
    float x = (float)sinceBeat / 1600.0f;
    uint32_t h = seed * 2654435761u + sinceBeat * 40503u;
    h ^= h >> 13; h *= 1274126177u; h ^= h >> 16;
    float noise = (float)(h & 0xFFFF) / 32768.0f - 1.0f;
    float env = expf(-x * 11.0f);
    float tone = sinf(6.2831853f * 190.0f * (float)sinceBeat / (float)BEAT_RATE);
    return (noise * 0.65f + tone * 0.35f) * env * 0.35f;
}

// hat: closed, every eighth note from the second movement onward
static inline float drumHat(uint32_t sinceEighth, uint32_t seed)
{
    if (sinceEighth > 500) return 0.0f;
    float x = (float)sinceEighth / 500.0f;
    uint32_t h = seed * 2246822519u + sinceEighth * 2654435761u;
    h ^= h >> 15; h *= 3266489917u; h ^= h >> 13;
    float noise = (float)(h & 0xFFFF) / 32768.0f - 1.0f;
    return noise * expf(-x * 26.0f) * 0.18f;
}

// ---------------------------------------------------------------------------
//  arrangement: which drums are allowed, per movement
// ---------------------------------------------------------------------------
struct Kit
{
    bool kick, snare, hat;
    bool kickOnDownbeatOnly;
    float gain;
};

static inline Kit kitFor(int move)
{
    switch (move)
    {
    case -1: return Kit{ false, false, false, false, 0.55f };  // lead-in: tone only
    case 0:  return Kit{ true,  false, false, true,  0.65f };  // drift: heartbeat
    case 1:  return Kit{ true,  false, true,  false, 0.75f };  // pulse: four on the floor
    case 2:  return Kit{ true,  true,  true,  false, 0.85f };  // moire: backbeat
    case 3:  return Kit{ true,  true,  true,  false, 0.95f };  // buzz: full kit
    case 4:  return Kit{ true,  true,  true,  false, 0.95f };
    case 5:  return Kit{ true,  true,  false, false, 0.90f };
    default: return Kit{ true,  true,  true,  false, 1.00f };  // static: everything
    }
}

// ---------------------------------------------------------------------------
//  generator: one signed 8-bit sample per call
//  t is the global sample counter, so the caller can seek or render offline
// ---------------------------------------------------------------------------
static inline int trackSample(uint32_t t)
{
    Clock c;
    c.at(t);

    Kit kit = kitFor(c.move);

    // ---- tone
    uint32_t local = t;                       // tone runs continuously, it is the bed
    uint32_t v = toneSample(local, c.move < 0 ? 0 : c.move);
    float tone = (float)(int32_t)((v & 0xFF) - 128) / 128.0f;

    // the bed drops out for one beat each bar from movement 2 onward: a small
    // arrangement change the picture can react to as well
    if (c.move >= 2 && c.barPhase < 0.22f) tone *= 0.35f;

    // ---- drums
    float mix = tone * 0.42f;

    if (c.move >= 0)
    {
        uint32_t sinceBeat = (uint32_t)((t - LEAD) % (uint32_t)SPB);
        uint32_t sinceEighth = (uint32_t)((t - LEAD) % (uint32_t)(SPB / 2));
        uint32_t beatIndex = (uint32_t)((t - LEAD) / (uint32_t)SPB);

        if (kit.kick)
        {
            bool play = kit.kickOnDownbeatOnly ? (c.beatInBar == 0) : true;
            if (play) mix += drumKick(sinceBeat) * kit.gain;
        }
        if (kit.snare && (c.beatInBar == 1 || c.beatInBar == 3))
            mix += drumSnare(sinceBeat, beatIndex) * kit.gain;
        if (kit.hat)
            mix += drumHat(sinceEighth, beatIndex * 2 + (c.beatInBar * 2)) * kit.gain;
    }

    // ---- lead-in fade and a short fade at the very end
    float fade = 1.0f;
    if (t < 1600) fade = (float)t / 1600.0f;
    uint32_t tail = SHOW_SAMPLES > t ? SHOW_SAMPLES - t : 0;
    if (tail < 24000) fade *= (float)tail / 24000.0f;

    mix *= fade;

    if (mix > 0.999f) mix = 0.999f;
    if (mix < -0.999f) mix = -0.999f;
    int s = (int)(mix * 127.0f);
    return s;
}
