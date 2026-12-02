#include "bl4font.h"
#include "bl_digits.h"
static unsigned U32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static int S32(const unsigned char* p) { return (int)U32(p); }

bool BLFont_Open(BLFont* f, const unsigned char* d, unsigned size, unsigned* storage) {
    if (size < 44 || d[0] != 'B' || d[1] != 'F' || d[2] != 'N' || d[3] != 'T' || U32(d + 4) != 1) return false;
    f->count = U32(d + 8); f->metHeight = S32(d + 12); f->metAsc = S32(d + 16); f->metDesc = S32(d + 20);
    f->kernCount = U32(d + 24); f->iconCount = U32(d + 28);
    unsigned iconData = U32(d + 32), dataSize = U32(d + 36);
    const unsigned char* p = d + 40; unsigned n = f->count;
    #define PAD(x) (((x) + 3) & ~3u)
    f->codes = (const unsigned short*)p; p += PAD(2 * n);
    f->dataOff = (const unsigned*)p;     p += 4 * n;
    f->offX = (const signed char*)p;     p += PAD(n);
    f->offY = (const signed char*)p;     p += PAD(n);
    f->width = p;                        p += PAD(n);
    f->height = p;                       p += PAD(n);
    f->adv = (const signed char*)p;      p += PAD(n);
    f->kern = p;                         p += PAD(8 * f->kernCount);
    f->iconSize = (const unsigned short*)p; p += PAD(2 * f->iconCount);
    f->iconData = iconData ? (const unsigned short*)p : 0;
    p += PAD(iconData);
    f->data = p; (void)dataSize;
    #undef PAD
    // bang bam (0x472a00): theo byte cao, giu thu tu chi so glyph
    for (int i = 0; i < 257; i++) f->pageStart[i] = 0;
    for (unsigned i = 0; i < n; i++) f->pageStart[(f->codes[i] >> 8) + 1]++;
    for (int i = 0; i < 256; i++) f->pageStart[i + 1] += f->pageStart[i];
    unsigned fill[256]; for (int i = 0; i < 256; i++) fill[i] = f->pageStart[i];
    f->entries = storage;
    for (unsigned i = 0; i < n; i++) { unsigned pg = f->codes[i] >> 8; storage[fill[pg]++] = (f->codes[i] & 0xff) | (i << 8); }
    // chi muc kerng (CFont::Init, dong 810-850)
    int idx = 0, cur = 0;
    for (unsigned e = 0; e < f->kernCount; e++) {
        int first = f->kern[8 * e] | (f->kern[8 * e + 1] << 8);
        if (cur <= first) { for (; cur < first && cur < 256; cur++) f->kernIndex[cur] = -1; if (first < 256) f->kernIndex[first] = (int)e; cur = first + 1; }
        (void)idx;
    }
    for (; cur < 256; cur++) f->kernIndex[cur] = -1;
    int sp = BLFont_FindGlyph(f, 0x20);
    f->spaceAdv = (sp < 0) ? 0 : f->adv[sp];
    return true;
}

int BLFont_FindGlyph(const BLFont* f, unsigned code) {
    unsigned pg;
    if (code >> 16) return -1;
    if (code >= 0xe000 && code < f->iconCount + 0xe000u) return (int)code;
    pg = code >> 8;
    for (unsigned i = f->pageStart[pg]; i < f->pageStart[pg + 1]; i++)
        if ((f->entries[i] & 0xff) == (code & 0xff)) return (int)(f->entries[i] >> 8);
    return -1;
}

unsigned BLFont_Utf8Next(const unsigned char** pp) {                   // 0x473030 (cung doan trong RenderTextRGBA32)
    const unsigned char* p = *pp; unsigned c = p[0], r;
    if ((c & 0x80) == 0) { *pp = p + 1; return c; }
    if ((c & 0xe0) == 0xc0) {
        r = (p[1] & 0x3f) | ((c & 0x1f) << 6); *pp = p + 1; if (p[1] != 0) *pp = p + 2; return r;
    }
    if ((c & 0xf0) == 0xe0) {
        r = (p[2] & 0x3f) | ((c & 0xf) << 12) | ((p[1] & 0x3f) << 6);
        *pp = p + 1; if (p[1] != 0) { *pp = p + 2; if (p[2] != 0) *pp = p + 3; } return r;
    }
    if ((c & 0xf8) == 0xf0) {
        r = (p[3] & 0x3f) | ((c & 7) << 18) | ((p[1] & 0x3f) << 12) | ((p[2] & 0x3f) << 6);
        *pp = p + 1; if (p[1] != 0) { *pp = p + 2; if (p[2] != 0) { *pp = p + 3; if (p[3] != 0) *pp = p + 4; } } return r;
    }
    *pp = p + 1; return 0x3f;
}
static bool More(const unsigned char* p, const unsigned char* end) {    // dieu kien lap goc (0x473030): *p != 0 va
    if (*p == 0) return false;                                           // (end == 0 | end >= 2 va p < end); end == 1 dung ngay
    if (end == 0) return true;
    if (end == (const unsigned char*)1) return false;
    return p < end;
}

// Fallback baseline normalization for any non-standard font size outside Candara 16/20/25
static inline int GlyphOffY(const BLFont* f, unsigned g) {
    int oy = (int)f->offY[g];
    unsigned code = f->codes[g];
    if (code >= '0' && code <= '9') {
        int h = (int)f->height[g];
        if (h > oy) oy = h;
    }
    return oy;
}

static void DrawLiningGlyph(const BLLiningGlyph* lg, unsigned* dst, unsigned stride, unsigned color, int cl, int cr, int ct, int cb) {
    int w = (int)lg->w, h = (int)lg->h;
    int rowBytes = (w + 1) >> 1;
    const unsigned char* base = KBlLiningAlpha4 + lg->dataOff;
    int r1 = h - cb;
    int c1 = w - cr;
    for (int row = ct; row < r1; ++row) {
        const unsigned char* srow = base + row * rowBytes;
        unsigned* drow = dst + row * (int)stride;
        for (int col = cl; col < c1; ++col) {
            unsigned nib = (col & 1) ? (srow[col >> 1] & 0x0Fu) : ((unsigned)srow[col >> 1] >> 4);
            if (nib) drow[col] = color | ((nib * 17u) << 24);
        }
    }
}

void BLFont_GetTextExtents(const BLFont* f, const unsigned char* text, const unsigned char* end, int x, int y, int mn[2], int mx[2]) {
    mn[0] = mx[0] = x; mn[1] = mx[1] = y;
    while (More(text, end)) {
        unsigned ch = BLFont_Utf8Next(&text);
        const BLLiningGlyph* lg = BLFont_FindLiningDigit(f->metHeight, ch);
        if (lg) {
            int l = (int)lg->offX + x, t = y - (int)lg->offY;
            if (l < mn[0]) mn[0] = l;
            if (t < mn[1]) mn[1] = t;
            int rr = l + (int)lg->w, bb = t + (int)lg->h;
            if (rr > mx[0]) mx[0] = rr;
            if (bb > mx[1]) mx[1] = bb;
            x += (int)lg->adv;
            continue;
        }
        int g = BLFont_FindGlyph(f, ch);
        if (g < 0) continue;
        if ((unsigned)g < 0xe000 || f->iconCount + 0xe000u <= (unsigned)g) {
            int oy = GlyphOffY(f, (unsigned)g);
            int l = f->offX[g] + x, t = y - oy;
            if (l < mn[0]) mn[0] = l;
            if (t < mn[1]) mn[1] = t;
            int rr = l + f->width[g], bb = t + f->height[g];
            if (rr > mx[0]) mx[0] = rr;
            if (bb > mx[1]) mx[1] = bb;
            x += f->adv[g];
        } else {
            unsigned short s = f->iconSize[g - 0xe000];
            if (x < mn[0]) mn[0] = x;
            int h = s >> 8; x += s & 0xff;
            int t = y - h;
            if (t < mn[1]) mn[1] = t;
            if (x > mx[0]) mx[0] = x;
            if (t + h > mx[1]) mx[1] = t + h;
        }
    }
}

// _DrawGlyphRGBA32NoClip 0x47250c / _DrawGlyphRGBA32Clip 0x47267c: cung dong bit, Clip chi bo qua viec ghi.
// cl/cr/ct/cb = so cot trai / cot phai / hang tren / hang duoi bi cat.
static void DrawGlyph(const BLFont* f, unsigned g, unsigned* dst, unsigned stride, unsigned color, int cl, int cr, int ct, int cb) {
    unsigned h = f->height[g], w = f->width[g];
    unsigned bit = f->dataOff[g];
    const unsigned char* d = f->data;
    #define BIT() (((d[bit >> 3] >> (bit & 7)) & 1) ? (bit++, 1) : (bit++, 0))
    for (unsigned row = 0; row < h; row++) {
        for (unsigned col = 0; col < w; col++) {
            unsigned px = 0; bool has = false;
            if (BIT()) {
                has = true;
                if (!BIT()) px = 0xff000000u;
                else { unsigned a = BIT(); unsigned b = BIT(); px = a ? (b ? 0xd0000000u : 0xa0000000u) : (b ? 0x70000000u : 0x40000000u); }
            }
            if (has && (int)col >= cl && (int)col < (int)w - cr && (int)row >= ct && (int)row < (int)h - cb)
                dst[row * stride + col] = color | px;
        }
    }
    #undef BIT
}

// krm::gui::CFont::_DrawIconRGBA32NoClip (0x4722f8) & _DrawIconRGBA32Clip (0x4723d8):
// Icons are stored RGBA4444 (u16) horizontally mirrored in .font (NoClip scans col w-1..0 so U+E002=LEFT, U+E003=RIGHT, U+E008=Chi bar).
static void DrawIcon(const BLFont* f, unsigned code, unsigned* dst, unsigned stride,
                     int pen, int ax, int ay, int bx, int by) {
    if (!f->iconData || !f->iconSize) return;
    unsigned idx = code - 0xe000u;
    if (idx >= f->iconCount) return;
    unsigned off = 0;
    for (unsigned i = 0; i < idx; ++i) {
        unsigned short sz = f->iconSize[i];
        off += (unsigned)(sz & 0xffu) * (unsigned)(sz >> 8);
    }
    unsigned short s = f->iconSize[idx];
    int w = (int)(s & 0xffu), h = (int)(s >> 8);
    if (w <= 0 || h <= 0) return;
    const unsigned short* src = f->iconData + off;
    for (int row = 0; row < h; ++row) {
        int ry = row - h;
        if (ry < ay || ry > by) continue;
        unsigned* drow = dst + ry * (int)stride + pen;
        const unsigned short* srow = src + row * w;
        for (int col = 0; col < w; ++col) {
            int rx = pen + col;
            if (rx < ax || rx > bx) continue;
            unsigned v = (unsigned)srow[w - 1 - col];
            unsigned px = ((v & 0x000fu) << 4)
                        | ((v & 0x00f0u) << 8)
                        | ((v & 0x0f00u) << 12)
                        | ((v & 0xf000u) << 16);
            if (px & 0xff000000u) drow[col] = px;
        }
    }
}

void BLFont_RenderText(const BLFont* f, const unsigned char* text, const unsigned char* end, unsigned* dst, unsigned stride,
                       int ax, int ay, int bx, int by, float r, float g, float b) {
    int pen = 0; unsigned prev = 0xffffffffu;
    unsigned color = ((unsigned)(int)(b * 255.0f) << 16) | ((unsigned)(int)(g * 255.0f) << 8) | (unsigned)(int)(r * 255.0f);
    int nby = ~by; int clipBottomBase = (nby < 0) ? 0 : nby; (void)clipBottomBase;
    int pbot = ~by;                                                // param_9 = ~param_9
    int nbx = ~bx;                                                 // ~param_8
    while (More(text, end)) {
        unsigned ch = BLFont_Utf8Next(&text);
        const BLLiningGlyph* lg = BLFont_FindLiningDigit(f->metHeight, ch);
        if (lg) {
            int oy = (int)lg->offY;
            int top = ay + oy; if (top < 0) top = 0;
            int gx = pen + (int)lg->offX;
            int bot = pbot + (int)lg->h - oy; if (bot < 0) bot = 0;
            int rgt = nbx + (int)lg->w + gx; if (rgt < 0) rgt = 0;
            int lft = ax - gx; if (lft < 0) lft = 0;
            unsigned* d = dst + ((int)stride * (-oy) + gx);
            if (bot + top < (int)lg->h && lft + rgt < (int)lg->w)
                DrawLiningGlyph(lg, d, stride, color, lft, rgt, top, bot);
            pen += (int)lg->adv;
            prev = 0xffffffffu;
            continue;
        }
        unsigned cur = (unsigned)BLFont_FindGlyph(f, ch);
        if (!(prev == 0xffffffffu || f->kernCount == 0 || prev > 0xff || cur > 0xff)) {
            int i = f->kernIndex[prev];
            if (i != -1 && i < (int)f->kernCount) {
                const unsigned char* e = f->kern + 8 * i;
                unsigned first = e[0] | (e[1] << 8);
                if (first == prev) {
                    int j = i; bool found = false;
                    for (;;) {
                        e = f->kern + 8 * j;
                        if ((unsigned)(e[0] | (e[1] << 8)) != prev) break;
                        if ((unsigned)(e[2] | (e[3] << 8)) == cur) { found = true; break; }
                        j++; if (j >= (int)f->kernCount) break;
                    }
                    if (found) pen += (short)(e[4] | (e[5] << 8));
                }
            }
        }
        if (cur != 0xffffffffu) {
            if (cur < 0xe000 || f->iconCount + 0xe000u <= cur) {
                int oy = GlyphOffY(f, cur);
                int top = ay + oy; if (top < 0) top = 0;
                int gx = pen + f->offX[cur];
                int bot = pbot + (int)f->height[cur] - oy; if (bot < 0) bot = 0;
                int rgt = nbx + (int)f->width[cur] + gx; if (rgt < 0) rgt = 0;
                int lft = ax - gx; if (lft < 0) lft = 0;
                unsigned* d = dst + ((int)stride * (-oy) + gx);
                if (lft == 0 && rgt == 0 && top == 0 && bot == 0) DrawGlyph(f, cur, d, stride, color, 0, 0, 0, 0);
                else if (bot + top < (int)f->height[cur] && lft + rgt < (int)f->width[cur]) DrawGlyph(f, cur, d, stride, color, lft, rgt, top, bot);
                pen += f->adv[cur];
            } else {
                DrawIcon(f, cur, dst, stride, pen, ax, ay, bx, by);
                pen += (int)(f->iconSize[cur - 0xe000u] & 0xffu);
                cur = 0xffffffffu;
            }
        }
        prev = cur;
    }
}
