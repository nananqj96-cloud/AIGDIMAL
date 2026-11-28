"""RLE for the mode 13h boot image: two-byte codes of (count, value) with
   counts capped at 127. The face is mostly black, so the run encoder does most
   of the work; what is left is a few KB and has to fit in the sector's free
   space together with the code that plays it back."""

def encode(data, maxrun=127):
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        v = data[i]
        run = 1
        while i + run < n and data[i + run] == v and run < maxrun:
            run += 1
        out.append(run)
        out.append(v)
        i += run
    return bytes(out)

def decode(blob, size, out=None):
    out = bytearray(size) if out is None else out
    p = 0
    o = 0
    while p < len(blob) and o < size:
        run = blob[p]; v = blob[p + 1]; p += 2
        out[o:o + run] = bytes([v]) * run
        o += run
    return out

if __name__ == "__main__":
    d = open('/tmp/face320.bin', 'rb').read()
    e = encode(d)
    print("raw", len(d), "rle", len(e), "ratio %.2fx" % (len(d) / len(e)))
    assert decode(e, len(d)) == d, "round trip failed"
    print("round trip ok")
