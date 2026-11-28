// ============================================================================
//  bytebeat.h -- the soundtrack.
//
//  8 kHz, 8-bit, mono, one integer expression over a sample counter. This is
//  the form the genre has used since salinewin.exe and HE0450-2958 shipped
//  formulas like (t/8)>>(t>>9)*t/((t>>14&3)+4) at 8 kHz.
//
//  Portable on purpose: no Windows in here, so the preview can render the same
//  samples the exe feeds to waveOut.
// ============================================================================
#pragma once

#include <cstdint>

static const int BEAT_RATE = 8000;     // Hz

// t is the sample counter at 8 kHz. returns a signed 8-bit sample.
static inline int beatSample(uint32_t t, int style)
{
    uint32_t v = 0;
    switch (style)
    {
    case 0:  // slow wide drone -- the quiet opening
        v = ((t >> 3) | (t >> 6)) * 3 + ((t >> 9) * (t >> 11 & 7));
        break;
    case 1:  // the banger
        v = (t * 5 & t >> 7) | (t * 3 & t >> 10);
        break;
    case 2:  // EAS-alarm-adjacent, wobbly
        v = (t >> 7 | t | t >> 6) * 10 + 4 * ((t & t >> 13) | t >> 6);
        break;
    case 3:  // sierpinski melody (outro)
        v = (t * (t >> 5 | t >> 8)) >> ((t >> 16) & 3);
        break;
    case 4:  // bitcrushed chords
        v = (t * t >> 7) & (t >> 3) & 0x7F;
        break;
    case 5:  // the loud one: crunchy, wide, unpleasant in a fun way
        v = ((t >> 2) & 255) * ((t >> 11) & 3) + (t >> 4 & 0x30);
        break;
    case 6:  // static storm
        v = (t >> 1) ^ (t >> 5) ^ (t * 7 >> 9);
        break;
    default:
        v = t * 5 & t >> 7;
        break;
    }
    return (int)(int8_t)(v & 0xFF);
}
