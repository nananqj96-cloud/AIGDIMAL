// ============================================================================
//  src/win666/sfx.h -- every sound in Windows 666, generated from none.
//
//  There are no assets and no audio files: the knock, the scream, the buzz, the
//  installer chime, the theme and the BSOD are all synthesised into a 16-bit
//  stereo-free PCM stream at 11025 Hz and handed to waveOut. That keeps the exe
//  one file with no imports beyond winmm, and it means the horror melody can be
//  written as notes instead of recorded.
//
//  Everything is a free function on a sample index, so a cue can be started at
//  any moment: each voice knows when it began and decays from there.
// ============================================================================
#pragma once

#include <cmath>
#include <cstdint>

static const int SFX_RATE = 11025;

static inline float sfxNoise(uint32_t x)
{
    x ^= x >> 16; x *= 0x7FEB352Du; x ^= x >> 15; x *= 0x846CA68Bu; x ^= x >> 16;
    return (float)(x & 0xFFFF) / 32768.0f - 1.0f;
}

static inline float sfxHash(uint32_t x) { return sfxNoise(x); }

// ---------------------------------------------------------------------------
//  voices
// ---------------------------------------------------------------------------

// a door knock: a low thump with a little body, three times
static inline float sfxKnock(uint32_t t, uint32_t start, int which)
{
    if (t < start) return 0.0f;
    uint32_t d = t - start;
    if (d > 3000) return 0.0f;
    float x = (float)d / 3000.0f;
    float f = 92.0f - 30.0f * x;
    float ph = 6.2831853f * f * (float)d / (float)SFX_RATE;
    float body = sinf(ph) * 0.9f;
    float hit = sfxNoise(d * (7 + which)) * expf(-x * 30.0f) * 0.5f;
    return (body + hit) * expf(-x * 8.0f) * 0.85f;
}

// the scream: a formant-ish shriek, saw wave with vibrato and noise
static inline float sfxScream(uint32_t t, uint32_t start)
{
    if (t < start) return 0.0f;
    uint32_t d = t - start;
    if (d > SFX_RATE * 3) return 0.0f;
    float x = (float)d / (float)(SFX_RATE * 3);
    float vib = 1.0f + 0.06f * sinf(6.2831853f * 7.5f * (float)d / SFX_RATE);
    float f = (520.0f + 260.0f * expf(-x * 3.0f)) * vib;
    float ph = 6.2831853f * f * (float)d / (float)SFX_RATE;
    float saw = 2.0f * (ph / 6.2831853f - floorf(ph / 6.2831853f + 0.5f));
    float noise = sfxNoise(d * 3) * 0.4f;
    float env = expf(-x * 1.2f) * 0.9f;
    return (saw * 0.8f + noise) * env;
}

// the buzz: square-wave detuned pair, harsh, steady
static inline float sfxBuzz(uint32_t t, uint32_t start)
{
    if (t < start) return 0.0f;
    uint32_t d = t - start;
    if (d > SFX_RATE * 6) return 0.0f;
    float ph1 = 6.2831853f * 68.0f * (float)d / SFX_RATE;
    float ph2 = 6.2831853f * 71.0f * (float)d / SFX_RATE;
    float s1 = sinf(ph1) > 0 ? 0.5f : -0.5f;
    float s2 = sinf(ph2) > 0 ? 0.4f : -0.4f;
    return (s1 + s2) * 0.7f;
}

// the installer chime: two soft notes, the only pleasant sound in the program
static inline float sfxChime(uint32_t t, uint32_t start)
{
    if (t < start) return 0.0f;
    uint32_t d = t - start;
    if (d > SFX_RATE * 2) return 0.0f;
    float x = (float)d / (float)(SFX_RATE * 2);
    float f = d < SFX_RATE ? 523.25f : 659.25f;         // C5 then E5
    float ph = 6.2831853f * f * (float)d / SFX_RATE;
    return sinf(ph) * expf(-x * 3.4f) * 0.35f;
}

// ---------------------------------------------------------------------------
//  the theme: a slow, wrong lullaby in A minor, with a heartbeat under it
// ---------------------------------------------------------------------------
static const int THEME_NOTES[] = {
    // MIDI note numbers, one per half bar. zero = rest
    57, 0, 60, 0, 59, 0, 0, 0,
    57, 0, 60, 0, 55, 0, 0, 0,
    53, 0, 57, 0, 56, 0, 0, 0,
    52, 0, 51, 0, 50, 0, 49, 0,
};
static const int THEME_STEPS = sizeof(THEME_NOTES) / sizeof(THEME_NOTES[0]);
static const int THEME_STEP_SAMPLES = SFX_RATE * 2;      // one note every 2 s

static inline float sfxNote(int midi, float phase)
{
    if (midi <= 0) return 0.0f;
    float f = 440.0f * powf(2.0f, (float)(midi - 69) / 12.0f);
    float ph = 6.2831853f * f * phase;
    // a detuned second oscillator: the interval is what makes a lullaby wrong
    float ph2 = 6.2831853f * f * 1.007f * phase;
    return (sinf(ph) * 0.6f + sinf(ph2) * 0.4f);
}

static inline float sfxTheme(uint32_t t, uint32_t start)
{
    if (t < start) return 0.0f;
    uint32_t d = t - start;
    int step = (int)(d / THEME_STEP_SAMPLES) % THEME_STEPS;
    uint32_t inStep = d % THEME_STEP_SAMPLES;
    float x = (float)inStep / (float)THEME_STEP_SAMPLES;
    // slow attack, long decay: each note breathes rather than plucks
    float env = sinf(3.14159f * powf(x, 0.7f)) * 0.5f;
    float note = sfxNote(THEME_NOTES[step], (float)inStep / (float)SFX_RATE);

    // heartbeat: two thumps every 2 s, always
    float beat = 0.0f;
    uint32_t per = SFX_RATE * 2;
    uint32_t ph = d % per;
    auto thump = [](uint32_t q) -> float {
        if (q > 2400) return 0.0f;
        float xx = (float)q / 2400.0f;
        return sinf(6.2831853f * (58.0f - 18.0f * xx) * (float)q / SFX_RATE) *
               expf(-xx * 9.0f);
    };
    beat += thump(ph) * 0.55f;
    beat += thump(ph > per / 2 ? ph - per / 2 : 0xFFFFFFFF) * 0.4f;

    return note * env * 0.7f + beat * 0.5f;
}

// ---------------------------------------------------------------------------
//  the mix
// ---------------------------------------------------------------------------
struct SfxState
{
    uint32_t t = 0;
    uint32_t screamAt = 0xFFFFFFFF;
    uint32_t buzzAt = 0xFFFFFFFF;
    uint32_t knockAt = 0xFFFFFFFF;
    uint32_t chimeAt = 0xFFFFFFFF;
    uint32_t themeAt = 0xFFFFFFFF;
    int      knockCount = 3;
    float    gain = 1.7f;
};

static inline short sfxSample(SfxState& s)
{
    float m = 0.0f;

    if (s.themeAt != 0xFFFFFFFF)
        m += sfxTheme(s.t, s.themeAt) * 0.8f;

    if (s.screamAt != 0xFFFFFFFF)
        m += sfxScream(s.t, s.screamAt);

    if (s.buzzAt != 0xFFFFFFFF)
        m += sfxBuzz(s.t, s.buzzAt) * 0.55f;

    if (s.chimeAt != 0xFFFFFFFF)
        m += sfxChime(s.t, s.chimeAt);

    if (s.knockAt != 0xFFFFFFFF)
    {
        // three knocks, 700 ms apart
        for (int i = 0; i < s.knockCount; ++i)
            m += sfxKnock(s.t, s.knockAt + (uint32_t)i * (SFX_RATE * 7 / 10), i);
    }

    // a gentle master soft-clip so the scream and the buzz do not pierce
    if (m > 0.92f) m = 0.92f + (m - 0.92f) / (1.0f + (m - 0.92f) * 4.0f);
    if (m < -0.92f) m = -0.92f + (m + 0.92f) / (1.0f + (-m - 0.92f) * 4.0f);
    m *= s.gain;

    int v = (int)(m * 24000.0f);
    if (v > 32767) v = 32767;
    if (v < -32768) v = -32768;
    s.t++;
    return (short)v;
}

// how long a cue lasts, so the state machine can wait exactly as long
static inline int sfxScreamMs() { return 3000; }
static inline int sfxBuzzMs()   { return 6000; }
static inline int sfxKnockMs()  { return 2600; }
