// PNG writing for the previews, without zlib: stored (uncompressed) deflate
#include <vector>
#include <cstdio>
#include <cstdint>
#include <cstring>
// blocks are legal DEFLATE, and these files are throwaway.
#include <cstdio>
#include <cstring>
#include <cstdint>
static uint32_t crcTab[256];
static void crcInit()
{
    for (uint32_t n = 0; n < 256; ++n)
    {
        uint32_t c = n;
        for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        crcTab[n] = c;
    }
}
static uint32_t crc(const unsigned char* p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < n; ++i) c = crcTab[(c ^ p[i]) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}
static void be32(unsigned char* p, uint32_t v)
{
    p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16);
    p[2] = (unsigned char)(v >> 8);  p[3] = (unsigned char)v;
}
static void chunk(FILE* f, const char* tag, const unsigned char* body, uint32_t len)
{
    unsigned char hdr[8];
    be32(hdr, len);
    memcpy(hdr + 4, tag, 4);
    fwrite(hdr, 1, 8, f);
    if (len) fwrite(body, 1, len, f);
    // the CRC covers the chunk type AND the body, not just the body
    std::vector<unsigned char> sig((size_t)4 + (size_t)len);
    memcpy(sig.data(), tag, 4);
    if (len) memcpy(sig.data() + 4, body, len);
    uint32_t c = crc(sig.data(), sig.size());
    unsigned char tail[4];
    be32(tail, c);
    fwrite(tail, 1, 4, f);
}
void pngWrite(const char* path, int w, int h, const unsigned char* rgb)
{
    crcInit();
    FILE* f = fopen(path, "wb");
    if (!f) return;
    static const unsigned char sig[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    fwrite(sig, 1, 8, f);

    unsigned char ihdr[13];
    be32(ihdr, (uint32_t)w);
    be32(ihdr + 4, (uint32_t)h);
    ihdr[8] = 8; ihdr[9] = 2; ihdr[10] = 0; ihdr[11] = 0; ihdr[12] = 0;
    chunk(f, "IHDR", ihdr, 13);

    // raw scanlines with filter byte 0
    size_t rows = (size_t)h * (1 + (size_t)w * 3);
    std::vector<unsigned char> raw(rows);
    for (int y = 0; y < h; ++y)
    {
        size_t o = (size_t)y * (1 + (size_t)w * 3);
        raw[o] = 0;
        memcpy(&raw[o + 1], rgb + (size_t)y * w * 3, (size_t)w * 3);
    }
    // zlib wrapper around stored deflate blocks
    std::vector<unsigned char> z;
    z.push_back(0x78); z.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size())
    {
        size_t n = raw.size() - pos;
        if (n > 65535) n = 65535;
        bool last = (pos + n == raw.size());
        z.push_back(last ? 1 : 0);
        z.push_back((unsigned char)(n & 0xFF));
        z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)(~n & 0xFF));
        z.push_back((unsigned char)((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + n);
        pos += n;
    }
    uint32_t s1 = 1, s2 = 0;
    for (unsigned char b : raw) { s1 = (s1 + b) % 65521; s2 = (s2 + s1) % 65521; }
    uint32_t adler = (s2 << 16) | s1;
    unsigned char a4[4];
    be32(a4, adler);
    z.push_back(a4[0]); z.push_back(a4[1]); z.push_back(a4[2]); z.push_back(a4[3]);

    chunk(f, "IDAT", z.data(), (uint32_t)z.size());
    chunk(f, "IEND", nullptr, 0);
    fclose(f);
}
