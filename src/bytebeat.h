// ============================================================================
//  bytebeat.h -- the soundtrack.
//
//  These are salinewin's own formulas, copied from salinewin-safety.cpp
//  (sound1 .. sound10) rather than invented, because they are half of what
//  people remember about the thing. 8 kHz, 8-bit, mono; sound10 is the noisy
//  one and the original runs it at 32 kHz.
//
//  The original plays each buffer with CALLBACK_NULL and no wait, which is why
//  its audio drops out and overlaps. This version feeds a ring of four 100 ms
//  buffers through waveOut instead, so a stage's track stays up for the whole
//  stage.
// ============================================================================
#pragma once

#include <cstdint>

static const int BEAT_RATE = 8000;        // Hz, as in the original

// style index matches the stage index (0..9)
static inline int beatSample(uint32_t t, int style)
{
    uint32_t v = 0;
    switch (style)
    {
    case 0:  v = t & t >> 8;                                                    break;
    case 1:  v = t >> 5 | (t >> 2) * (t >> 5);                                  break;
    case 2:  v = 2 * (t >> 5 & t) - (t >> 5) + t * (t >> 14 & 14);              break;
    case 3:  v = t + ((t & t) ^ (t >> 6)) - t * ((t >> 9) & (t % 16 ? 2 : 6) & (t >> 9)); break;
    case 4:  v = t * (t ^ t + (t >> 15 | 1) ^ (t - 1280 ^ t) >> 10);            break;
    case 5:  v = t * ((t / 2 >> 10 | t % 16 * t >> 8) & 8 * t >> 12 & 18)
                 | -(t / 16) + 64;                                              break;
    case 6:  v = t * (t & 16384 ? 6 : 5) * (4 - (1 & t >> 8)) >> (3 & t >> 9)
                 | (t | t * 3) >> 5;                                            break;
    case 7:  v = t * ((t & 4096 ? 6 : 16) + (1 & t >> 14)) >> (3 & t >> 8)
                 | t >> (t & 4096 ? 3 : 4);                                     break;
    case 8:  v = t * ((t & 4096 ? t % 65536 < 59392 ? 7 : t & 7 : 16)
                 ^ (1 & t >> 14)) >> (3 & -t >> (t & 2048 ? 2 : 10));           break;
    default: v = t * 1664525u + 1013904223u;                                    break; // sound10
    }
    return (int)(int8_t)(v & 0xFF);
}
