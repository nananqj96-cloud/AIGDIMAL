// ============================================================================
//  src/win666/scare.h -- the jumpscares, as a system rather than a draw call.
//
//  Read from Endermanch's published work (docs_endermanch_reference.txt): he
//  never draws one thing at one alpha. A scare in his programs is several
//  rhythms at once -- motion, text, opacity and a blackout layer each on their
//  own timer -- and the copy stays in the operating system's own flat register
//  while the machine does something appalling.
//
//  Mine was: one still image, squashed, tinted pink. Three things were wrong and
//  all three are fixed here:
//
//    1. COVER, NOT STRETCH. The face is 768x1376 (portrait). Drawing it into
//       1024x768 squashed it 2.4x horizontally and made a wide grinning mask.
//       It is now cropped so it fills the screen at its own aspect.
//    2. BLACK POINT FIRST. The source has deep blacks; a dark red wash over it
//       lifted them. The wash now goes in *after* a clamp that puts the darkest
//       pixels back to zero, and the exposure flickers, so the eye never gets a
//       settled image to look at.
//    3. SCALE AND STROBE. The face slams in from smaller, and a small number of
//       frames are inverted white or dropped to red. That beat is what makes a
//       jumpscare read as an event instead of a wallpaper.
// ============================================================================
#pragma once

#include "canvas.h"

// a single held scare: cover-cropped, exposed, tinted, strobing
struct Scare
{
    // t is milliseconds since the scare started
    static void frame(Canvas& c, const Art& face, int W, int H, int t,
                      int zoomPct, int shakePx, Px tint, int strobeSeed)
    {
        // ---- what is on screen this instant
        // A strobe of four phases over ~600 ms. This is not a fade: each frame
        // is a different image, which is what stops the eye settling.
        int phase = (t / 50) % 12;
        bool invert   = (phase == 2);
        bool redOnly  = (phase == 5 || phase == 6);
        bool blackOut = (phase == 9);

        c.rect(0, 0, W, H, px(0, 0, 0));
        if (blackOut) return;

        // ---- geometry: cover, at the image's own aspect, zooming in
        int z = zoomPct < 100 ? 100 : zoomPct;
        int ih = H * z / 100;
        int iw = ih * face.w / face.h;
        if (iw < W * z / 100) { iw = W * z / 100; ih = iw * face.h / face.w; }

        // the crop is centred on the face's eyes: the eyes are at ~30% of the
        // image height, and a centred crop puts the mouth dead centre and the
        // eyes near the top edge
        int ox = (W - iw) / 2;
        int oy = (H - ih) * 38 / 100;

        // the shake is per-frame and irregular: a square wave reads as a pan
        int jx = 0, jy = 0;
        if (shakePx > 0)
        {
            int k = (t / 33) + strobeSeed;
            jx = ((k * 7) % 5 - 2) * shakePx / 2;
            jy = ((k * 11) % 5 - 2) * shakePx / 2;
        }

        // ---- the image, with the black point put back and the tint applied
        const unsigned char* bits = face.bits;
        int fw = face.w, fh = face.h;
        for (int y = 0; y < H; ++y)
        {
            int sy = (y - oy) * fh / (ih > 0 ? ih : 1);
            if (sy < 0) sy = 0;
            if (sy >= fh) sy = fh - 1;
            const unsigned char* row = bits + (size_t)sy * fw;
            for (int x = 0; x < W; ++x)
            {
                int sx = (x - ox) * fw / (iw > 0 ? iw : 1);
                if (sx < 0) sx = 0;
                if (sx >= fw) sx = fw - 1;

                int g = row[sx];
                // black point: everything under 26 goes to true black, then the
                // remainder is stretched. Without this the tint lifts the
                // shadows and the whole thing turns to dusty pink.
                g = g <= 26 ? 0 : (g - 26) * 255 / (255 - 26);
                // exposure flicker: +-12%, on its own beat
                int expo = 100 + ((t / 40) % 5 - 2) * 6;
                g = g * expo / 100;
                if (g > 255) g = 255;

                int r, gg, b;
                if (invert)
                {
                    r = gg = b = 255 - g;
                }
                else if (redOnly)
                {
                    r = g; gg = g / 8; b = g / 10;
                }
                else
                {
                    r = g * pxR(tint) / 255;
                    gg = g * pxG(tint) / 255;
                    b = g * pxB(tint) / 255;
                    // the lit skin stays hot: keep a little of the original
                    // grey in the highlights so the face does not go monochrome
                    if (g > 150) { r += (g - 150) / 3; gg += (g - 150) / 5; b += (g - 150) / 5; }
                }
                c.rect(x + jx, y + jy, 1, 1, px(r, gg, b));
            }
        }

        // ---- a vignette, so the edges crush to black and the face is the only
        // thing lit. Cheap: four gradients rather than a per-pixel falloff.
        int vw = W / 5, vh = H / 6;
        for (int i = 0; i < 24; ++i)
        {
            int a = 30 - i;
            if (a <= 0) continue;
            c.frame(-i, -i, W + i * 2, H + i * 2, px(0, 0, 0), 1);
        }
        c.rectA(0, 0, vw, H, px(0, 0, 0), 40);
        c.rectA(W - vw, 0, vw, H, px(0, 0, 0), 40);
        c.rectA(0, 0, W, vh, px(0, 0, 0), 40);
        (void)vh;
    }

    // the words over a scare: heavy, shadowed, and not shouting
    static void line(Canvas& c, int W, int H, const wchar_t* text, Px colour,
                     int y, FontKind k)
    {
        int x = W / 2 - c.tw(text, k) / 2;
        // shadow, first, offset -- Endermanch's ShadowLabel. Text over a photo
        // is unreadable without it, and an outlined glyph set is what the eye
        // reads as "something is being written at me".
        c.put(x + 3, y + 3, text, px(0, 0, 0), k);
        c.put(x + 1, y + 1, text, px(0, 0, 0), k);
        c.put(x, y, text, colour, k);
    }
};
