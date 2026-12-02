/* bl4gtxfx.cpp - see bl4gtxfx.h. Mirrors tools/text_effects.py (bit exact with the original). */
#include "bl4gtxfx.h"
#define TXW 1024
static unsigned gRing[4][TXW];
static inline unsigned AlphaAt(const unsigned* px, int st, int w, int h, int x, int y) { return (x < 0 || y < 0 || x >= w || y >= h) ? 0u : (px[y * st + x] >> 24); }
static inline unsigned Blend(unsigned col, unsigned src, unsigned wgt) {      /* 32-bit wrap arithmetic, exactly as the ARM code */
    unsigned t1 = (((col & 0xff00ffu) * (0xffffu - wgt)) >> 8) & 0xffff00ffu;
    unsigned t2 = (((src & 0xff00ffu) * wgt) >> 8) & 0xffff00ffu;
    unsigned g1 = (((col & 0xff00u) * (0xffffu - wgt)) >> 8) & 0xff00u;
    unsigned g2 = (((src & 0xff00u) * wgt) >> 8) & 0xff00u;
    return (t1 + t2) | (g1 + g2);
}
static unsigned StrokeRow(const unsigned* px, int st, int w, int h, int x, int y, unsigned col) {
    int interior = (y >= 2 && y <= h - 3 && x >= 2 && x <= w - 3); unsigned s = 0;
    if (interior) { for (int dy = -2; dy <= 2; dy++) for (int dx = -2; dx <= 2; dx++) s += AlphaAt(px, st, w, h, x + dx, y + dy); }
    else { for (int dy = -2; dy <= 0; dy++) for (int dx = -2; dx <= 0; dx++) s += AlphaAt(px, st, w, h, x + dx, y + dy); }
    unsigned p = px[y * st + x], a = p >> 24, na = a + (s >> 2); if (na > 255) na = 255;
    unsigned wg = interior ? ((a * na) >> 8) : (((na * a + a) >> 8) + 1);
    return Blend(col & 0xffffffu, p, wg) | (na << 24);
}
static unsigned StrongPix(const unsigned* px, int st, int w, int h, int x, int y) {
    unsigned n = 0;
    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) if (dy || dx) n += AlphaAt(px, st, w, h, x + dx, y + dy);
    int interior = (y >= 2 && y <= h - 3 && x >= 2 && x <= w - 3);
    unsigned p = px[y * st + x], na = (p >> 24) + (interior ? ((n >> 6) + (n >> 5)) : (n >> 4)); if (na > 255) na = 255;
    return (p & 0xffffffu) | (na << 24);
}
static unsigned DownPix(const unsigned* px, int st, int w, int h, int x, int y) {
    unsigned p = px[y * st + x], a = p >> 24, s = 0, na;
    for (int k = 0; k <= 3 && k <= y; k++) s += AlphaAt(px, st, w, h, x, y - k);
    if (y == 0) na = (a >> 2) + (a >> 3) + (a >> 4); else na = (s >> 2) + (s >> 3) + (s >> 4);
    if (na > 255) na = 255;
    unsigned wg = (y >= 3) ? ((a * na) >> 8) : (((na * a + a) >> 8) + 1);
    return ((((p & 0xff00ffu) * wg) >> 8) & 0xffff00ffu) | ((((p & 0xff00u) * wg) >> 8) & 0xff00u) | (na << 24);
}
static unsigned ShadowPix(const unsigned* px, int st, int w, int h, int x, int y, unsigned col) {
    unsigned s = 0;
    for (int dy = -2; dy <= 0; dy++) for (int dx = -2; dx <= 0; dx++) s += AlphaAt(px, st, w, h, x + dx, y + dy);
    unsigned p = px[y * st + x], a = p >> 24, na = a + (s >> 2); if (na > 255) na = 255;
    int interior = (y >= 2 && y <= h - 3 && x >= 2 && x <= w - 3);
    unsigned wg = interior ? ((a * na) >> 8) : (((na * a + a) >> 8) + 1);
    return Blend(col & 0xffffffu, p, wg) | (na << 24);
}
/* one pass over the image: row y is computed into the ring and written back 3 rows later, so every source row is still unmodified when needed */
static void Pass(unsigned* px, int w, int h, int st, int kind, unsigned col) {
    for (int y = 0; y < h + 3; y++) {
        if (y < h) for (int x = 0; x < w; x++) {
            unsigned v = 0;
            switch (kind) { case 1: v = StrokeRow(px, st, w, h, x, y, col); break; case 2: v = StrongPix(px, st, w, h, x, y); break;
                            case 3: v = DownPix(px, st, w, h, x, y); break; default: v = ShadowPix(px, st, w, h, x, y, col); break; }
            gRing[y & 3][x] = v;
        }
        if (y >= 3) { int r = y - 3; for (int x = 0; x < w; x++) px[r * st + x] = gRing[r & 3][x]; }
    }
}
void BL4TxApply(unsigned* px, int w, int h, int st, int effect, unsigned rgb) {
    if (w <= 0 || h <= 0 || w > TXW) return;
    switch (effect) {
        case 1: Pass(px, w, h, st, 1, rgb); break;
        case 2: Pass(px, w, h, st, 2, 0); break;
        case 3: Pass(px, w, h, st, 1, 0); Pass(px, w, h, st, 3, 0); break;
        case 4: Pass(px, w, h, st, 4, rgb); break;
        default: break;
    }
}
