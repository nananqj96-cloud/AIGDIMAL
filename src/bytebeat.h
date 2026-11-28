// ============================================================================
//  src/bytebeat.h -- the track, locked to the same clock as the picture.
//
//  Three kinds of event, all derived from one integer sample counter:
//
//    movement cut   every SPMOVE samples. both the melody *and* the drum kit
//                   change, and moves.h cuts the picture on the same sample
//    bar            every SPBAR samples. the kit's fill and the bar-scramble
//                   mask change, and the picture re-bases on the same sample
//    beat           every SPB samples. the kick fires.
//
//  The picture reads the same Clock, so any change on the audio side is a
//  change on the picture side at the same sample -- not "about the same time".
//
//  Level: the mix is normalised to about -1 dBFS with a soft clip, because the
//  old one sat near 40 % and sounded like a demo. A brutal mix (light
//  distortion on the bus, a noise hat, a sub under the kick) is what makes the
//  screen damage feel like it is coming out of the speakers.
// ============================================================================
#pragma once

#include "clock.h"

#include <cmath>
#include <cstdint>

// ---------------------------------------------------------------------------
//  tones: wilder than they were. each movement gets a bytebeat one-liner whose
//  spectrum is the character of the movement (metallic, hissing, collapsed,
//  hard-edged), and the lead-in is quiet on purpose so the first cut lands.
// ---------------------------------------------------------------------------
static inline uint32_t toneSample(uint32_t t, int style)
{
    switch (style)
    {
    case 0:  // drift: slow, wide, detuned pair beating against itself
        return (t >> 4) * 3 ^ (t >> 7) | ((t >> 11) & 0x3F);
    case 1:  // pulse: bright arpeggio, the octave jumps every half bar
        return ((t >> 3) * (((t >> 9) & 3) + 2) + ((t >> 12) & 0x1F))
               ^ ((t >> 6) & ((t >> 13) & 1 ? 0x7F : 0));
    case 2:  // moire: metallic bells, two clocks nearly in tune
        return (t * 3 & (t >> 9)) ^ ((t >> 5) & (t >> 11)) ^ (t * 5 >> 4);
    case 3:  // buzz: the crunchy one, harmonics fighting each other
        return (t * 5 & t >> 6) | (t * 3 & t >> 9) | (t * 7 & t >> 3) | (t >> 4);
    case 4:  // fold: collapsing figure, pitch bends downward inside each bar
        return ((t * (5 - ((t >> 12) & 3))) >> (3 & (t >> 10))) | (t >> 2)
               ^ ((t >> 8) & (t >> 15));
    case 5:  // interference: FM waver, the carrier and modulator drift apart
        return (t * (t >> 8 & 3) + (t >> 3)) | ((t >> 9) & (t >> 4))
               ^ ((t >> 11) * 9);
    default: // static: distorted, low, nasty, almost square
        return ((t >> 1) ^ (t >> 6) ^ (t * 11 >> 7)) | (t >> 2) | (t >> 5);
    }
}

// ---------------------------------------------------------------------------
//  drums
// ---------------------------------------------------------------------------
static inline float drumKick(uint32_t sinceBeat)
{
    if (sinceBeat > 2600) return 0.0f;                 // ~325 ms
    float x = (float)sinceBeat / 2600.0f;
    float freq = 128.0f - 82.0f * x;                   // 128 Hz down to 46 Hz
    float env  = expf(-x * 7.5f);
    float ph   = 6.2831853f * freq * (float)sinceBeat / (float)BEAT_RATE;
    return sinf(ph) * env * 0.95f;
}

static inline float drumSub(uint32_t sinceBeat)
{
    // a slower sine under the kick, the thing that makes a small speaker move
    if (sinceBeat > 3400) return 0.0f;
    float x = (float)sinceBeat / 3400.0f;
    float ph = 6.2831853f * (52.0f - 12.0f * x) * (float)sinceBeat / (float)BEAT_RATE;
    return sinf(ph) * expf(-x * 5.0f) * 0.55f;
}

static inline uint32_t hash32(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du;
    x ^= x >> 15; x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static inline float drumSnare(uint32_t sinceBeat, uint32_t seed)
{
    if (sinceBeat > 2600) return 0.0f;
    float x = (float)sinceBeat / 2600.0f;
    // noise plus a 190 Hz body, so it reads as a snare and not a hiss
    float n = (float)(hash32(seed + sinceBeat) & 0xFFFF) / 32768.0f - 1.0f;
    float body = sinf(6.2831853f * 190.0f * (float)sinceBeat / (float)BEAT_RATE);
    return (n * 0.75f + body * 0.35f) * expf(-x * 11.0f) * 0.85f;
}

static inline float drumHat(uint32_t sinceEighth, uint32_t seed)
{
    if (sinceEighth > 900) return 0.0f;
    float x = (float)sinceEighth / 900.0f;
    float n = (float)(hash32(seed * 2654435761u + sinceEighth) & 0xFFFF) / 32768.0f - 1.0f;
    return n * expf(-x * 22.0f) * 0.42f;
}

static inline float drumClap(uint32_t sinceBeat, uint32_t seed)
{
    // three quick noise bursts 8 ms apart: the cheap 90s clap
    if (sinceBeat > 1800) return 0.0f;
    uint32_t k = sinceBeat % 64;
    float burst = (k < 24) ? 1.0f : 0.25f;
    float n = (float)(hash32(seed + sinceBeat * 3) & 0xFFFF) / 32768.0f - 1.0f;
    float x = (float)sinceBeat / 1800.0f;
    return n * burst * expf(-x * 9.0f) * 0.55f;
}

// ---------------------------------------------------------------------------
//  kits: one per movement, so the scene change is audible
// ---------------------------------------------------------------------------
struct Kit
{
    bool kick, snare, hat, clap, sub;
    bool kickOnDownbeatOnly;
    bool hatOnSixteenth;
    float gain;
};

static inline Kit kitFor(int move)
{
    switch (move)
    {
    // kit  //kick snare hat  clap sub  downbeatOnly sixteenth  gain
    case -1: return Kit{ true, false, true, false, true,  true,  false, 0.70f };
    case 0:  return Kit{ true, false, true, false, true,  true,  false, 0.85f };
    case 1:  return Kit{ true, true,  true, false, true,  false, true,  0.95f };
    case 2:  return Kit{ true, true,  true, true,  true,  false, true,  1.00f };
    case 3:  return Kit{ true, true,  true, true,  true,  false, true,  1.00f };
    case 4:  return Kit{ true, true,  true, true,  true,  false, true,  1.00f };
    case 5:  return Kit{ true, true,  true, true,  true,  false, true,  1.00f };
    default: return Kit{ true, true,  true, true,  true,  false, true,  1.00f };
    }
}

// a bar-scramble mask: bit 0 of a movement's bar decides whether the tone is
// dropped an octave on the last beat, and so on. kept simple and integer.
static inline uint32_t toneShuffle(uint32_t t, int move, int bar, int beatInBar)
{
    uint32_t v = toneSample(t, move < 0 ? 0 : move);
    switch (move < 0 ? 0 : move)
    {
    case 1: if (beatInBar == 2) v = (v >> 1) | (v << 31); break;   // rotate: a new note
    case 2: v ^= (uint32_t)(bar * 0x0F0F0F0Fu); break;             // bar-scrambled bells
    case 3: v = (v * (uint32_t)(2 + (bar & 3))); break;            // multiplicative crunch
    case 4: if (beatInBar >= 2) v = ~v; break;                     // inverted second half
    case 5: v ^= (v >> (uint32_t)(1 + (bar & 3))); break;          // nested xor
    case 6: v &= (v >> 2) | (uint32_t)(bar * 0x11111111u); break;  // thinning
    default: break;
    }
    return v;
}

// ---------------------------------------------------------------------------
//  generator: one signed 8-bit sample per call
// ---------------------------------------------------------------------------
static inline int trackSample(uint32_t t)
{
    Clock c;
    c.at(t);

    Kit kit = kitFor(c.move);

    // ---- tone bed
    uint32_t v = toneShuffle(t, c.move, c.bar, c.beatInBar);
    float tone = (float)(int32_t)((v & 0xFF) - 128) / 128.0f;
    // sampled-quality grit: hold the tone for two samples on odd beats
    if (c.move >= 3 && (c.beatInBar & 1) && (t & 1)) tone *= 0.65f;

    // No dropout. There used to be a -10 dB hole on the last half-beat of every
    // bar; on a phone speaker that reads as the track stopping, not as a
    // breakdown, and salinewin never drops out -- it just changes formula every
    // scene. The variation now happens by movement, not by muting the bed.

    // lead-in: quiet and filtered, so the first cut is an event
    if (c.move < 0) tone *= 0.45f;

    // sidechain: the bed ducks under the kick and comes back. this is what makes
    // an 8-bit mix pump instead of sit at one level for a minute
    float duck = 1.0f - 0.62f * c.kick;
    float mix = tone * 0.62f * duck;

    // ---- drums
    if (c.move >= 0)
    {
        uint32_t sinceBeat   = (uint32_t)((t - LEAD) % (uint32_t)SPB);
        uint32_t sinceHalf   = (uint32_t)((t - LEAD) % (uint32_t)(SPB / 2));
        uint32_t sinceSix    = (uint32_t)((t - LEAD) % (uint32_t)(SPB / 4));
        uint32_t beatIndex   = (uint32_t)((t - LEAD) / (uint32_t)SPB);

        if (kit.kick)
        {
            bool play = kit.kickOnDownbeatOnly ? (c.beatInBar == 0) : true;
            if (play)
            {
                mix += drumKick(sinceBeat) * kit.gain;
                if (kit.sub) mix += drumSub(sinceBeat) * kit.gain;
            }
        }
        if (kit.snare && (c.beatInBar == 1 || c.beatInBar == 3))
            mix += drumSnare(sinceBeat, beatIndex) * kit.gain;
        if (kit.clap && (c.beatInBar == 3 || (c.bar == 3 && c.beatInBar == 2)))
            mix += drumClap(sinceBeat, beatIndex) * kit.gain;
        if (kit.hat)
            mix += drumHat(kit.hatOnSixteenth ? sinceSix : sinceHalf,
                           beatIndex * 2 + (uint32_t)c.beatInBar) * kit.gain;
    }

    // ---- fills: the last beat of every fourth bar gets two extra snare hits,
    // and that is exactly when the picture re-bases, so the fill lands with the
    // visual reset
    if (c.move >= 1 && c.bar == BARS_PER_MOVE - 1 && c.beatInBar == 3)
    {
        uint32_t sinceHalf = (uint32_t)((t - LEAD) % (uint32_t)(SPB / 2));
        mix += drumSnare(sinceHalf, 0x51EDu + (uint32_t)c.move) * 0.55f;
    }

    // ---- bus: soft clip and a little drive, then normalise
    mix *= 1.70f;                                   // drive: this is the loud part
    if (mix > 1.0f || mix < -1.0f)                 // tanh-ish knee, cheap
    {
        float a = mix < 0 ? -mix : mix;
        float k = 1.0f - 1.0f / (a * 1.6f + 0.6f);
        mix = mix < 0 ? -k : k;
    }

    // ---- fades
    float fade = 1.0f;
    if (t < 1200) fade = (float)t / 1200.0f;
    uint32_t tail = SHOW_SAMPLES > t ? SHOW_SAMPLES - t : 0;
    if (tail < 16000) fade *= (float)tail / 16000.0f;
    mix *= fade;

    // bus compressor: hold the level up so the quiet parts are still loud.
    // without this the sine-based kick leaves the bed 20 dB down twice a beat
    // and the whole thing sounds like it is breathing wrong
    {
        float a = mix < 0 ? -mix : mix;
        if (a > 0.84f)
        {
            float over = a - 0.84f;
            float comp = 0.84f + over / (1.0f + over * 4.0f);
            mix = (mix < 0 ? -comp : comp) * 1.12f;
        }
        else
        {
            mix *= 1.12f;                 // makeup gain for everything under it
        }
    }

    // ---- peak normalise to the 8-bit range
    mix *= 1.05f;
    if (mix > 0.994f) mix = 0.994f;
    if (mix < -0.994f) mix = -0.994f;
    return (int)(mix * 127.0f);
}
