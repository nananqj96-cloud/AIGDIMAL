// ============================================================================
//  clock.h -- one clock for the ears and the eyes.
//
//  The thing that made salinewin feel like a "GDI-ware" rather than a
//  screensaver is that the picture and the track change together: each stage
//  started a thread and fired a sound at the same instant. This does the same
//  job without the thread juggling: everything is derived from an integer
//  sample counter at 8 kHz.
//
//      sample     0 ....... LEAD        movements of SPMOVE samples
//                 |<- lead-in ->|  m0  |  m1  |  m2  | ...
//
//  The audio thread computes its movement from the sample it is about to
//  write. The render thread computes the same movement from the same formula
//  and the same elapsed time. They therefore switch on the same sample, not
//  "about the same time".
//
//  120 BPM, 4/4:
//      beat   = 4000 samples = 0.5 s
//      bar    = 16000 samples = 2.0 s
//      move   = 64000 samples = 8.0 s  (four bars)
// ============================================================================
#pragma once

#include <cstdint>

static const int  BEAT_RATE      = 8000;          // Hz
static const int  BPM            = 120;
static const int  SPB            = BEAT_RATE * 60 / BPM;   // samples per beat, 4000
static const int  BEATS_PER_BAR  = 4;
static const int  SPBAR          = SPB * BEATS_PER_BAR;    // 16000
static const int  BARS_PER_MOVE  = 4;
static const int  SPMOVE         = SPBAR * BARS_PER_MOVE;  // 64000
static const uint32_t LEAD       = 32000;                  // 4 s of lead-in
static const int  MOVE_COUNT     = 7;
static const uint32_t SHOW_SAMPLES = LEAD + (uint32_t)MOVE_COUNT * SPMOVE;  // 60 s

static const double SHOW_LENGTH  = (double)SHOW_SAMPLES / (double)BEAT_RATE;

struct Clock
{
    uint32_t t      = 0;      // samples since start
    int      move   = -1;     // -1 during the lead-in
    int      beat   = 0;      // beats since the start of this movement
    int      bar    = 0;      // bars since the start of this movement
    int      beatInBar = 0;
    float    beatPhase = 0;   // 0..1 within the current beat
    float    barPhase  = 0;   // 0..1 within the current bar
    float    movePhase = 0;   // 0..1 within the current movement
    bool     onBeat    = false;   // true for the first 6% of a beat
    float    kick      = 0;       // 1 on a beat, decaying to 0

    void at(uint32_t samples)
    {
        t = samples;
        if (samples < LEAD)
        {
            move = -1;
            beat = bar = beatInBar = 0;
            beatPhase = barPhase = movePhase = 0.0f;
            onBeat = false;
            kick = 0.0f;
            return;
        }
        uint32_t lm = (samples - LEAD) % (uint32_t)SPMOVE;
        move = (int)((samples - LEAD) / (uint32_t)SPMOVE);
        if (move >= MOVE_COUNT) move = MOVE_COUNT - 1;

        beat       = (int)(lm / (uint32_t)SPB);
        bar        = (int)(lm / (uint32_t)SPBAR);
        beatInBar  = beat - bar * BEATS_PER_BAR;
        beatPhase  = (float)(lm % (uint32_t)SPB) / (float)SPB;
        barPhase   = (float)(lm % (uint32_t)SPBAR) / (float)SPBAR;
        movePhase  = (float)lm / (float)SPMOVE;
        onBeat     = beatPhase < 0.06f;

        // percussive envelope shared with the audio side so the picture can
        // breathe with the kick instead of guessing at it
        kick = beatPhase < 0.5f ? (1.0f - beatPhase * 2.0f) : 0.0f;
        kick *= kick;
    }

    void atSeconds(double sec) { at((uint32_t)(sec * (double)BEAT_RATE)); }
};

static inline const wchar_t* moveName(int m)
{
    static const wchar_t* names[MOVE_COUNT] = {
        L"drift",        // desktop starts sliding out of alignment
        L"pulse",        // hue cycle, screen kicks on every beat
        L"moire",        // xor gradient + ball that jumps on the beat
        L"buzz",         // screen fights itself, loudest on the downbeat
        L"fold",         // doubled and wrapped round the edges
        L"interference", // index arithmetic, pattern changes every bar
        L"static",       // noise gates open on the beat, then it ends
    };
    if (m < 0 || m >= MOVE_COUNT) return L"lead-in";
    return names[m];
}
