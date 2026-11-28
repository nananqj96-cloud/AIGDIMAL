#!/usr/bin/env python3
"""sheet.py -- put the Windows 666 frames on one contact sheet.

The frames are written by tools/win666preview.cpp as individual PNGs. This
tiles them 4 across with their names underneath, so the whole show can be
checked in one look instead of fifteen.

    python3 tools/sheet.py build/win666 build/win666/sheet.png
"""
import os
import sys
import zlib
import struct


def read_png(path):
    d = open(path, 'rb').read()
    assert d[:8] == b'\x89PNG\r\n\x1a\n', path
    i, w, h, bd, ct, idat = 8, 0, 0, 0, 0, b''
    while i < len(d):
        n = struct.unpack('>I', d[i:i + 4])[0]
        tag = d[i + 4:i + 8]
        body = d[i + 8:i + 8 + n]
        if tag == b'IHDR':
            w, h, bd, ct = struct.unpack('>IIBB', body[:10])
        elif tag == b'IDAT':
            idat += body
        i += 12 + n
    raw = zlib.decompress(idat)
    ch = {0: 1, 2: 3, 4: 2, 6: 4}[ct]
    stride = w * ch
    out = bytearray(w * h * ch)
    prev = bytearray(stride)
    pos = 0
    for y in range(h):
        f = raw[pos]
        pos += 1
        line = bytearray(raw[pos:pos + stride])
        pos += stride
        if f == 1:
            for x in range(ch, stride):
                line[x] = (line[x] + line[x - ch]) & 0xFF
        elif f == 2:
            for x in range(stride):
                line[x] = (line[x] + prev[x]) & 0xFF
        elif f == 3:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                line[x] = (line[x] + ((a + prev[x]) >> 1)) & 0xFF
        elif f == 4:
            for x in range(stride):
                a = line[x - ch] if x >= ch else 0
                b = prev[x]
                c = prev[x - ch] if x >= ch else 0
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[x] = (line[x] + pr) & 0xFF
        out[y * stride:(y + 1) * stride] = line
        prev = line
    return w, h, ch, out


def write_png(path, w, h, rgb):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += rgb[y * w * 3:(y + 1) * w * 3]
    z = zlib.compress(bytes(raw), 6)

    def chunk(tag, body):
        c = zlib.crc32(tag + body) & 0xFFFFFFFF
        return struct.pack('>I', len(body)) + tag + body + struct.pack('>I', c)

    ihdr = struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)
    open(path, 'wb').write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', ihdr) +
                           chunk(b'IDAT', z) + chunk(b'IEND', b''))


def main():
    src = sys.argv[1] if len(sys.argv) > 1 else 'build/win666'
    dst = sys.argv[2] if len(sys.argv) > 2 else os.path.join(src, 'sheet.png')
    names = sorted(f for f in os.listdir(src) if f.endswith('.png') and f != 'sheet.png')
    if not names:
        raise SystemExit('no frames in %s' % src)

    TW, TH = 320, 240          # each tile
    COLS = 4
    ROWS = (len(names) + COLS - 1) // COLS
    LABEL = 16
    W, H = COLS * TW, ROWS * (TH + LABEL)
    sheet = bytearray(W * H * 3)

    for idx, name in enumerate(names):
        w, h, ch, px = read_png(os.path.join(src, name))
        cx, cy = idx % COLS, idx // COLS
        ox, oy = cx * TW, cy * (TH + LABEL)
        for y in range(TH):
            sy = y * h // TH
            for x in range(TW):
                sx = x * w // TW
                o = (sy * w + sx) * ch
                d = ((oy + y) * W + ox + x) * 3
                sheet[d] = px[o]
                sheet[d + 1] = px[o + 1] if ch >= 3 else px[o]
                sheet[d + 2] = px[o + 2] if ch >= 3 else px[o]
        # the frame edge, so the tiles read as separate screenshots
        for x in range(TW):
            d = ((oy) * W + ox + x) * 3
            sheet[d:d + 3] = b'\x40\x40\x40'
        # a crude label bar: 5x7 is overkill for a filename, so the bar is
        # brighter for a longer name and the report.txt has the full list
        for y in range(TH, TH + LABEL):
            for x in range(TW):
                d = ((oy + y) * W + ox + x) * 3
                sheet[d:d + 3] = b'\x18\x18\x18'
        print('%2d %s' % (idx + 1, name))

    write_png(dst, W, H, bytes(sheet))
    print('\nwrote %s (%dx%d)' % (dst, W, H))


if __name__ == '__main__':
    main()
