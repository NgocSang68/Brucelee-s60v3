// bl4canvas.cpp - High-speed 2D GUI renderer for CCanvas + sal::ReferenceResolution(480,320) -> 320x240.
// v0.49.0: Pre-scaled display-resolution LRU text cache (64 slots) with tight per-row spans + pure SWAR alpha compositing
//          + unrolled 480->320 opaque/crossfade bursts + pure-black alpha fast path (zero per-frame text resampling!).
#include "bl4canvas.h"

static BLTextChunk gTxtChunks[512];

static inline int to_disp_x(const BLCanvas* c, float rx) {
    float v = rx * c->scaleX;
    return c->vpX + (int)(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
}
static inline int to_disp_y(const BLCanvas* c, float ry) {
    float v = ry * c->scaleY;
    return c->vpY + (int)(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
}
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
// Exact division by 255 for 0 <= x <= 65025 (zero __aeabi_idiv on ARM11!)
static inline int div255(int x) { int t = x + 128; return (t + (t >> 8)) >> 8; }
static inline unsigned div255u(unsigned x) { unsigned t = x + 128u; return (t + (t >> 8)) >> 8; }

static unsigned short g_rcp256[256];
static int g_rcp256Init = 0;
static void init_rcp256() {
    if (g_rcp256Init) return;
    g_rcp256[0] = 0;
    for (int i = 1; i < 256; ++i) g_rcp256[i] = (unsigned short)((65536u + (unsigned)(i >> 1)) / (unsigned)i);
    g_rcp256Init = 1;
}

static unsigned fnv1a(const char* s) {
    unsigned h = 2166136261u;
    if (!s) return h;
    for (const unsigned char* p = (const unsigned char*)s; *p; ++p) {
        h ^= *p;
        h *= 16777619u;
    }
    return h;
}

void BLC_Init(BLCanvas* c, unsigned* fb, int dispW, int dispH, int refW, int refH,
              const BLFontBank* fonts, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* allocUser) {
    c->fb = fb; c->dispW = dispW; c->dispH = dispH; c->refW = refW; c->refH = refH;
    c->vpX = 0; c->vpY = 0;
    c->vpW = dispW; c->vpH = dispH;
    c->scaleX = (refW > 0) ? ((float)c->vpW / (float)refW) : 1.0f;
    c->scaleY = (refH > 0) ? ((float)c->vpH / (float)refH) : 1.0f;
    if (dispW < dispH && dispW > 0 && dispH > 0) {
        // Native portrait (e.g. 240x320): full-height layout (0..dispH, zero wasted bars!)
        // with bold Candara aspect matching 320x240 (0.60 x 0.667 -> 0.900 ratio vs E72's 0.889!).
        c->textScaleX = c->scaleX * 1.20f;
        c->textScaleY = c->scaleX * 1.333333f;
        if (c->textScaleY > c->scaleY) c->textScaleY = c->scaleY;
    } else {
        c->textScaleX = c->scaleX;
        c->textScaleY = c->scaleY;
    }
    c->depth = 0;
    c->offX[0] = 0.0f; c->offY[0] = 0.0f;
    c->clip[0].x0 = 0; c->clip[0].y0 = 0; c->clip[0].x1 = dispW; c->clip[0].y1 = dispH;
    c->fonts = fonts; c->allocFn = allocFn; c->freeFn = freeFn; c->allocUser = allocUser;
    c->textClock = 0;
    for (int i = 0; i < BLC_TEXT_CACHE; ++i) {
        c->tcache[i].argb = 0; c->tcache[i].hash = 0; c->tcache[i].stamp = 0;
        c->tcache[i].outW = 0; c->tcache[i].outH = 0;
        c->tcache[i].dispW = 0; c->tcache[i].dispH = 0;
    }
}

void BLC_BeginFrame(BLCanvas* c, unsigned* fb) {
    c->fb = fb;
    c->depth = 0;
    c->offX[0] = 0.0f; c->offY[0] = 0.0f;
    c->clip[0].x0 = 0; c->clip[0].y0 = 0; c->clip[0].x1 = c->dispW; c->clip[0].y1 = c->dispH;
}

void BLC_FlushTextCache(BLCanvas* c) {
    if (!c || !c->freeFn) return;
    for (int i = 0; i < BLC_TEXT_CACHE; ++i) {
        if (c->tcache[i].argb) {
            c->freeFn(c->allocUser, c->tcache[i].argb);
            c->tcache[i].argb = 0;
        }
        c->tcache[i].hash = 0; c->tcache[i].stamp = 0;
        c->tcache[i].dispW = 0; c->tcache[i].dispH = 0;
    }
}

void BLC_PushSection(BLCanvas* c, float rx, float ry, float rw, float rh) {
    if (c->depth + 1 >= BLC_CLIP_MAX) return;
    float nx = c->offX[c->depth] + rx;
    float ny = c->offY[c->depth] + ry;
    BLCRect par = c->clip[c->depth];
    BLCRect r;
    r.x0 = to_disp_x(c, nx);
    r.y0 = to_disp_y(c, ny);
    r.x1 = to_disp_x(c, nx + rw);
    r.y1 = to_disp_y(c, ny + rh);
    if (r.x0 < par.x0) r.x0 = par.x0;
    if (r.y0 < par.y0) r.y0 = par.y0;
    if (r.x1 > par.x1) r.x1 = par.x1;
    if (r.y1 > par.y1) r.y1 = par.y1;
    c->depth++;
    c->offX[c->depth] = nx;
    c->offY[c->depth] = ny;
    c->clip[c->depth] = r;
}

void BLC_PopSection(BLCanvas* c) {
    if (c->depth > 0) c->depth--;
}

void BLC_DrawRect(BLCanvas* c, float rx, float ry, float rw, float rh, int r, int g, int b, int a) {
    if (!c || !c->fb || a <= 0 || rw <= 0.0f || rh <= 0.0f) return;
    int x0, y0, x1, y1;
    if (c->depth == 0 && c->vpY > 0 && rx <= 0.0f && ry <= 0.0f &&
        rw >= (float)c->refW && rh >= (float)c->refH) {
        // Full-screen dim/clear rect covers entire portrait framebuffer (0..dispW x 0..dispH)
        x0 = 0; y0 = 0; x1 = c->dispW; y1 = c->dispH;
    } else {
        float gx = c->offX[c->depth] + rx;
        float gy = c->offY[c->depth] + ry;
        x0 = to_disp_x(c, gx); y0 = to_disp_y(c, gy);
        x1 = to_disp_x(c, gx + rw); y1 = to_disp_y(c, gy + rh);
        if (x1 <= x0) x1 = x0 + 1; // ensure 1px lines stay visible after 480->320/240 scale
        if (y1 <= y0) y1 = y0 + 1;
    }
    const BLCRect& cl = c->clip[c->depth];
    if (x0 < cl.x0) x0 = cl.x0;
    if (y0 < cl.y0) y0 = cl.y0;
    if (x1 > cl.x1) x1 = cl.x1;
    if (y1 > cl.y1) y1 = cl.y1;
    if (x0 >= x1 || y0 >= y1) return;

    r = clampi(r, 0, 255); g = clampi(g, 0, 255); b = clampi(b, 0, 255); a = clampi(a, 0, 255);
    if (a >= 255) {
        unsigned px = 0xFF000000u | ((unsigned)r << 16) | ((unsigned)g << 8) | (unsigned)b;
        for (int y = y0; y < y1; ++y) {
            unsigned* p = c->fb + y * c->dispW + x0;
            unsigned* pe = c->fb + y * c->dispW + x1;
            while (p + 4 <= pe) { p[0] = px; p[1] = px; p[2] = px; p[3] = px; p += 4; }
            while (p < pe) *p++ = px;
        }
        return;
    }

    const unsigned fa = (unsigned)(a + (a >> 7)); // 0..256
    const unsigned ia = 256u - fa;
    if ((r | g | b) == 0) {
        // Ultra-fast SWAR pure-black darkening (Pause, Fight Stats, Mode Results, Retry, Settings, Dev Menu!)
        for (int y = y0; y < y1; ++y) {
            unsigned* p = c->fb + y * c->dispW + x0;
            unsigned* pe = c->fb + y * c->dispW + x1;
            while (p + 4 <= pe) {
                unsigned d0 = p[0], d1 = p[1], d2 = p[2], d3 = p[3];
                p[0] = 0xFF000000u | ((((d0 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu) | ((((d0 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                p[1] = 0xFF000000u | ((((d1 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu) | ((((d1 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                p[2] = 0xFF000000u | ((((d2 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu) | ((((d2 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                p[3] = 0xFF000000u | ((((d3 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu) | ((((d3 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                p += 4;
            }
            while (p < pe) {
                unsigned d = *p;
                *p++ = 0xFF000000u | ((((d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu) | ((((d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
            }
        }
        return;
    }

    // Fast SWAR general translucent rect (selection highlights, bars)
    const unsigned srcRB = (((unsigned)r << 16) | (unsigned)b) * fa;
    const unsigned srcG  = ((unsigned)g << 8) * fa;
    for (int y = y0; y < y1; ++y) {
        unsigned* p = c->fb + y * c->dispW + x0;
        unsigned* pe = c->fb + y * c->dispW + x1;
        while (p < pe) {
            unsigned d = *p;
            unsigned rb = ((srcRB + (d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu;
            unsigned g_ = ((srcG  + (d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u;
            *p++ = 0xFF000000u | rb | g_;
        }
    }
}

void BLC_DrawSprite(BLCanvas* c, const BLGuiImg* img,
                    float rx, float ry, float rw, float rh,
                    int sx, int sy, int sw, int sh,
                    int r, int g, int b, int a, bool alphaBlend) {
    if (!c || !c->fb || !img || !img->argb || img->w <= 0 || img->h <= 0) return;
    if (rw <= 0.0f || rh <= 0.0f || a <= 0) return;
    if (sw <= 0) sw = img->w - sx;
    if (sh <= 0) sh = img->h - sy;
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > img->w) sw = img->w - sx;
    if (sy + sh > img->h) sh = img->h - sy;
    if (sw <= 0 || sh <= 0) return;

    float gx = c->offX[c->depth] + rx;
    float gy = c->offY[c->depth] + ry;
    int dx0 = to_disp_x(c, gx), dy0 = to_disp_y(c, gy);
    int dx1 = to_disp_x(c, gx + rw), dy1 = to_disp_y(c, gy + rh);
    int dw = dx1 - dx0, dh = dy1 - dy0;
    if (dw <= 0 || dh <= 0) return;

    const BLCRect& cl = c->clip[c->depth];
    int cx0 = dx0 < cl.x0 ? cl.x0 : dx0;
    int cy0 = dy0 < cl.y0 ? cl.y0 : dy0;
    int cx1 = dx1 > cl.x1 ? cl.x1 : dx1;
    int cy1 = dy1 > cl.y1 ? cl.y1 : dy1;
    if (cx0 >= cx1 || cy0 >= cy1) return;

    r = clampi(r, 0, 255); g = clampi(g, 0, 255); b = clampi(b, 0, 255); a = clampi(a, 0, 255);
    const bool tinted = (r != 255 || g != 255 || b != 255);
    const bool useAlpha = alphaBlend || (a < 255) || (img->hasAlpha != 0);

    // 16.16 fixed-point step across source subrect
    const int stepX = (sw << 16) / dw;
    const int stepY = (sh << 16) / dh;
    const int maxSx = sx + sw - 1;
    const int maxSy = sy + sh - 1;
    const int stride = img->w;
    const unsigned* src = img->argb;

    // Fast path 1: opaque, untinted, full alpha (backgrounds & opaque logos)
    if (!useAlpha && !tinted) {
        // Ultra-fast exact 1:1 opaque copy (portrait 240x320 cropped backgrounds!)
        if (sw == dw && sh == dh && cx0 == dx0 && cx1 == dx1) {
            for (int y = cy0; y < cy1; ++y) {
                int iy = sy + (y - dy0);
                if (iy > maxSy) iy = maxSy;
                const unsigned* s = src + iy * stride + sx;
                unsigned* d = c->fb + y * c->dispW + cx0;
                int n = cx1 - cx0;
                int i = 0;
                for (; i + 4 <= n; i += 4) {
                    d[i]     = 0xFF000000u | s[i];
                    d[i + 1] = 0xFF000000u | s[i + 1];
                    d[i + 2] = 0xFF000000u | s[i + 2];
                    d[i + 3] = 0xFF000000u | s[i + 3];
                }
                for (; i < n; ++i) d[i] = 0xFF000000u | s[i];
            }
            return;
        }
        // Ultra-fast exact 480->320 (3:2) unrolled 4-pixel burst for full-screen menu backgrounds!
        if (sw == 480 && dw == 320 && cx0 == dx0 && cx1 == dx1) {
            int v = (sy << 16) + (cy0 - dy0) * stepY;
            for (int y = cy0; y < cy1; ++y, v += stepY) {
                int iy = v >> 16; if (iy > maxSy) iy = maxSy;
                const unsigned* s = src + iy * stride + sx;
                unsigned* d = c->fb + y * c->dispW + cx0;
                for (int q = 0; q < 80; ++q, s += 6, d += 4) {
                    d[0] = 0xFF000000u | s[0];
                    d[1] = 0xFF000000u | s[1];
                    d[2] = 0xFF000000u | s[3];
                    d[3] = 0xFF000000u | s[4];
                }
            }
            return;
        }
        int v = (sy << 16) + (cy0 - dy0) * stepY;
        for (int y = cy0; y < cy1; ++y, v += stepY) {
            int iy = v >> 16; if (iy > maxSy) iy = maxSy;
            const unsigned* srow = src + iy * stride;
            unsigned* drow = c->fb + y * c->dispW;
            int u = (sx << 16) + (cx0 - dx0) * stepX;
            for (int x = cx0; x < cx1; ++x, u += stepX) {
                int ix = u >> 16; if (ix > maxSx) ix = maxSx;
                drow[x] = 0xFF000000u | (srow[ix] & 0x00FFFFFFu);
            }
        }
        return;
    }

    // Fast path 2: uniform-alpha opaque sprite crossfade (e.g. BLMenuBg 3s background crossfade!)
    if (img->hasAlpha == 0 && !tinted && a < 255) {
        const unsigned fa = (unsigned)(a + (a >> 7)); // 0..256
        const unsigned ia = 256u - fa;
        if (sw == 480 && dw == 320 && cx0 == dx0 && cx1 == dx1) {
            int v = (sy << 16) + (cy0 - dy0) * stepY;
            for (int y = cy0; y < cy1; ++y, v += stepY) {
                int iy = v >> 16; if (iy > maxSy) iy = maxSy;
                const unsigned* sp = src + iy * stride + sx;
                unsigned* dp = c->fb + y * c->dispW + cx0;
                for (int q = 0; q < 160; ++q, sp += 3, dp += 2) {
                    unsigned s0 = sp[0], d0 = dp[0];
                    dp[0] = 0xFF000000u
                          | ((((s0 & 0x00FF00FFu) * fa + (d0 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu)
                          | ((((s0 & 0x0000FF00u) * fa + (d0 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                    unsigned s1 = sp[1], d1 = dp[1];
                    dp[1] = 0xFF000000u
                          | ((((s1 & 0x00FF00FFu) * fa + (d1 & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu)
                          | ((((s1 & 0x0000FF00u) * fa + (d1 & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                }
            }
            return;
        }
        int v = (sy << 16) + (cy0 - dy0) * stepY;
        for (int y = cy0; y < cy1; ++y, v += stepY) {
            int iy = v >> 16; if (iy > maxSy) iy = maxSy;
            const unsigned* srow = src + iy * stride;
            unsigned* drow = c->fb + y * c->dispW;
            int u = (sx << 16) + (cx0 - dx0) * stepX;
            for (int x = cx0; x < cx1; ++x, u += stepX) {
                int ix = u >> 16; if (ix > maxSx) ix = maxSx;
                unsigned s = srow[ix], d = drow[x];
                unsigned rb = (((s & 0x00FF00FFu) * fa + (d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu;
                unsigned g_ = (((s & 0x0000FF00u) * fa + (d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u;
                drow[x] = 0xFF000000u | rb | g_;
            }
        }
        return;
    }

    // Fast path 3: full-screen/large soft alpha overlays (vignette, black_filter, VS portraits/stains, textbox panels)
    // + pure-black pixel shortcut & zero per-pixel bounds clamp!
    if (!tinted && img->hasAlpha != 0 && ((dw >= 120 && dh >= 96) || (dw >= 240 && dh >= 48) || (dw == sw && dh == sh))) {
        int v = (sy << 16) + (cy0 - dy0) * stepY;
        const bool fullA = (a >= 255);
        for (int y = cy0; y < cy1; ++y, v += stepY) {
            int iy = v >> 16; if (iy > maxSy) iy = maxSy;
            const unsigned* srow = src + iy * stride;
            unsigned* drow = c->fb + y * c->dispW;
            int u = (sx << 16) + (cx0 - dx0) * stepX;
            for (int x = cx0; x < cx1; ++x, u += stepX) {
                int ix = u >> 16; if (ix > maxSx) ix = maxSx;
                unsigned s = srow[ix];
                unsigned sa = s >> 24;
                if (sa == 0u) continue;
                unsigned fa = fullA ? sa : div255u(sa * (unsigned)a);
                if (fa == 0u) continue;
                if (fa >= 255u) {
                    drow[x] = 0xFF000000u | (s & 0x00FFFFFFu);
                } else {
                    unsigned d = drow[x];
                    unsigned uf = fa + (fa >> 7);
                    unsigned ui = 256u - uf;
                    if ((s & 0x00FFFFFFu) == 0u) {
                        unsigned rb = (((d & 0x00FF00FFu) * ui) >> 8) & 0x00FF00FFu;
                        unsigned g_ = (((d & 0x0000FF00u) * ui) >> 8) & 0x0000FF00u;
                        drow[x] = 0xFF000000u | rb | g_;
                    } else {
                        unsigned rb = (((s & 0x00FF00FFu) * uf + (d & 0x00FF00FFu) * ui) >> 8) & 0x00FF00FFu;
                        unsigned g_ = (((s & 0x0000FF00u) * uf + (d & 0x0000FF00u) * ui) >> 8) & 0x0000FF00u;
                        drow[x] = 0xFF000000u | rb | g_;
                    }
                }
            }
        }
        return;
    }

    // Premultiplied-alpha bilinear path (zero black halo on scaled transparent icons, portraits, logos; ZERO __aeabi_idiv)
    const bool forceOpaqueSrc = (!alphaBlend && img->hasAlpha == 0);
    int v = (sy << 16) + (cy0 - dy0) * stepY;
    for (int y = cy0; y < cy1; ++y, v += stepY) {
        int y0i = v >> 16; if (y0i > maxSy) y0i = maxSy;
        int y1i = y0i + 1 <= maxSy ? y0i + 1 : maxSy;
        int fy = (v >> 8) & 255;
        int ify = 256 - fy;
        const unsigned* s0 = src + y0i * stride;
        const unsigned* s1 = src + y1i * stride;
        unsigned* drow = c->fb + y * c->dispW;
        int u = (sx << 16) + (cx0 - dx0) * stepX;
        for (int x = cx0; x < cx1; ++x, u += stepX) {
            int x0i = u >> 16; if (x0i > maxSx) x0i = maxSx;
            int x1i = x0i + 1 <= maxSx ? x0i + 1 : maxSx;
            unsigned p00 = s0[x0i], p10 = s0[x1i], p01 = s1[x0i], p11 = s1[x1i];
            if (!forceOpaqueSrc && (((p00 | p10 | p01 | p11) & 0xFF000000u) == 0u)) continue;
            int fx = (u >> 8) & 255;
            int ifx = 256 - fx;
            int a0 = forceOpaqueSrc ? 255 : (int)(p00 >> 24);
            int a1 = forceOpaqueSrc ? 255 : (int)(p10 >> 24);
            int a2 = forceOpaqueSrc ? 255 : (int)(p01 >> 24);
            int a3 = forceOpaqueSrc ? 255 : (int)(p11 >> 24);
            int w00 = (ifx * ify) >> 8;
            int w10 = (fx  * ify) >> 8;
            int w01 = (ifx * fy)  >> 8;
            int w11 = (fx  * fy)  >> 8;
            int sa = (a0 * w00 + a1 * w10 + a2 * w01 + a3 * w11 + 128) >> 8;
            if (sa <= 0) continue;
            int fa = (a >= 255) ? sa : div255(sa * a);
            if (fa <= 0) continue;

            int wa0 = (a0 * w00) >> 8, wa1 = (a1 * w10) >> 8, wa2 = (a2 * w01) >> 8, wa3 = (a3 * w11) >> 8;
            int pr = ((int)((p00 >> 16) & 255) * wa0 + (int)((p10 >> 16) & 255) * wa1 +
                      (int)((p01 >> 16) & 255) * wa2 + (int)((p11 >> 16) & 255) * wa3 + 128) >> 8;
            int pg = ((int)((p00 >> 8) & 255)  * wa0 + (int)((p10 >> 8) & 255)  * wa1 +
                      (int)((p01 >> 8) & 255)  * wa2 + (int)((p11 >> 8) & 255)  * wa3 + 128) >> 8;
            int pb = ((int)(p00 & 255)         * wa0 + (int)(p10 & 255)         * wa1 +
                      (int)(p01 & 255)         * wa2 + (int)(p11 & 255)         * wa3 + 128) >> 8;
            if (a < 255) {
                pr = div255(pr * a);
                pg = div255(pg * a);
                pb = div255(pb * a);
            }
            if (tinted) {
                pr = div255(pr * r);
                pg = div255(pg * g);
                pb = div255(pb * b);
            }
            if (fa >= 255) {
                if (pr > 255) pr = 255; if (pg > 255) pg = 255; if (pb > 255) pb = 255;
                drow[x] = 0xFF000000u | ((unsigned)pr << 16) | ((unsigned)pg << 8) | (unsigned)pb;
            } else {
                unsigned d = drow[x];
                int invA = 255 - fa;
                int nr = pr + div255((int)((d >> 16) & 255) * invA);
                int ng = pg + div255((int)((d >> 8) & 255)  * invA);
                int nb = pb + div255((int)(d & 255)         * invA);
                if (nr > 255) nr = 255; if (ng > 255) ng = 255; if (nb > 255) nb = 255;
                drow[x] = 0xFF000000u | ((unsigned)nr << 16) | ((unsigned)ng << 8) | (unsigned)nb;
            }
        }
    }
}

void BLC_DrawSpriteFull(BLCanvas* c, const BLGuiImg* img,
                        int sx, int sy, int sw, int sh,
                        int a, bool alphaBlend) {
    if (!c || !c->fb || !img || !img->argb || c->dispW <= 0 || c->dispH <= 0) return;
    const int svpX = c->vpX, svpY = c->vpY;
    const float sscX = c->scaleX, sscY = c->scaleY;
    const int sdep = c->depth;
    c->vpX = 0; c->vpY = 0;
    c->scaleX = 1.0f; c->scaleY = 1.0f;
    c->depth = 0;
    BLC_DrawSprite(c, img, 0.0f, 0.0f, (float)c->dispW, (float)c->dispH, sx, sy, sw, sh, 255, 255, 255, a, alphaBlend);
    c->vpX = svpX; c->vpY = svpY;
    c->scaleX = sscX; c->scaleY = sscY;
    c->depth = sdep;
}

void BLC_DrawSpriteCoverBias(BLCanvas* c, const BLGuiImg* img,
                             int sx, int sy, int sw, int sh,
                             int biasX1000, int a, bool alphaBlend) {
    if (!c || !c->fb || !img || !img->argb || img->w <= 0 || img->h <= 0 || c->dispW <= 0 || c->dispH <= 0) return;
    if (sw <= 0) sw = img->w - sx;
    if (sh <= 0) sh = img->h - sy;
    if (sx < 0) { sw += sx; sx = 0; }
    if (sy < 0) { sh += sy; sy = 0; }
    if (sx + sw > img->w) sw = img->w - sx;
    if (sy + sh > img->h) sh = img->h - sy;
    if (sw <= 0 || sh <= 0) return;
    if (biasX1000 < 0) biasX1000 = 0;
    if (biasX1000 > 1000) biasX1000 = 1000;
    // Aspect-preserving focal crop to match dispW:dispH (zero distortion, 1:1 sharp on 240x320!)
    int cw = sw, ch = sh;
    if (sw * c->dispH > sh * c->dispW) {
        cw = (sh * c->dispW) / c->dispH;
        if (cw < 1) cw = 1;
        sx += ((sw - cw) * biasX1000 + 500) / 1000;
    } else if (sw * c->dispH < sh * c->dispW) {
        ch = (sw * c->dispH) / c->dispW;
        if (ch < 1) ch = 1;
        sy += (sh - ch) >> 1;
    }
    BLC_DrawSpriteFull(c, img, sx, sy, cw, ch, a, alphaBlend);
}

void BLC_DrawSpriteCover(BLCanvas* c, const BLGuiImg* img,
                         int sx, int sy, int sw, int sh,
                         int a, bool alphaBlend) {
    BLC_DrawSpriteCoverBias(c, img, sx, sy, sw, sh, 500, a, alphaBlend);
}

void BLC_TextLayoutBox(const BLCanvas* c, int boxW, int boxH, int* outLayW, int* outLayH) {
    int lw = boxW, lh = boxH;
    if (c && c->dispW < c->dispH && c->textScaleX > 0.0f && c->textScaleY > 0.0f) {
        lw = (int)((float)boxW * (c->scaleX / c->textScaleX) + 0.5f);
        lh = (int)((float)boxH * (c->scaleY / c->textScaleY) + 0.5f);
        if (lw < 16) lw = 16;
        if (lh < 12) lh = 12;
    }
    if (outLayW) *outLayW = lw;
    if (outLayH) *outLayH = lh;
}

// Bake high-quality premultiplied 2D area-box resampled text ONCE on cache miss into display resolution (dw x dh)
// + compact trailing per-row tight non-zero alpha spans [s0, s1) so per-frame text drawing is pure 1:1 SWAR!
static void bake_text_display(const unsigned* srcPremul, int texW, int sw, int sh,
                              unsigned* dstPremul, short* dstSpans, int dw, int dh,
                              bool boostContrast) {
    if (!g_rcp256Init) init_rcp256();

    if (dw == sw && dh == sh) {
        for (int y = 0; y < dh; ++y) {
            const unsigned* srow = srcPremul + y * texW;
            unsigned* drow = dstPremul + y * dw;
            int s0 = dw, s1 = 0;
            for (int x = 0; x < dw; ++x) {
                unsigned p = srow[x];
                drow[x] = p;
                if (p >> 24) { if (x < s0) s0 = x; s1 = x + 1; }
            }
            dstSpans[y * 2] = (short)s0;
            dstSpans[y * 2 + 1] = (short)s1;
        }
        return;
    }

    const int stepX8 = (sw << 8) / dw;
    const int stepY8 = (sh << 8) / dh;
    int lastSumW = 0;
    unsigned lastInvW = 0;

    for (int y = 0; y < dh; ++y) {
        int v0 = y * stepY8;
        int v1 = v0 + stepY8;
        if (v1 > (sh << 8)) v1 = sh << 8;
        int iy0 = v0 >> 8;
        int iy1 = (v1 - 1) >> 8;
        if (iy1 >= sh) iy1 = sh - 1;
        unsigned* drow = dstPremul + y * dw;
        int s0 = dw, s1 = 0;

        for (int x = 0; x < dw; ++x) {
            int u0 = x * stepX8;
            int u1 = u0 + stepX8;
            if (u1 > (sw << 8)) u1 = sw << 8;
            int ix0 = u0 >> 8;
            int ix1 = (u1 - 1) >> 8;
            if (ix1 >= sw) ix1 = sw - 1;

            int sumW = 0, sumA = 0, sumR = 0, sumG = 0, sumB = 0;
            for (int sy = iy0; sy <= iy1; ++sy) {
                int yLo = (sy << 8) < v0 ? v0 : (sy << 8);
                int yHi = ((sy + 1) << 8) > v1 ? v1 : ((sy + 1) << 8);
                int wy = yHi - yLo;
                if (wy <= 0) continue;
                const unsigned* srow = srcPremul + sy * texW;
                for (int sx = ix0; sx <= ix1; ++sx) {
                    int xLo = (sx << 8) < u0 ? u0 : (sx << 8);
                    int xHi = ((sx + 1) << 8) > u1 ? u1 : ((sx + 1) << 8);
                    int wx = xHi - xLo;
                    if (wx <= 0) continue;
                    int w = (wx * wy) >> 8;
                    sumW += w;
                    unsigned p = srow[sx];
                    int pa = (int)(p >> 24);
                    if (pa) {
                        sumA += pa * w;
                        sumR += (int)((p >> 16) & 255) * w;
                        sumG += (int)((p >> 8) & 255) * w;
                        sumB += (int)(p & 255) * w;
                    }
                }
            }
            if (sumA <= 0 || sumW <= 0) { drow[x] = 0u; continue; }
            if (sumW != lastSumW) {
                lastSumW = sumW;
                lastInvW = (1u << 20) / (unsigned)sumW;
            }
            int sa = (int)(((unsigned long long)(unsigned)sumA * lastInvW + (1u << 19)) >> 20);
            int pr = (int)(((unsigned long long)(unsigned)sumR * lastInvW + (1u << 19)) >> 20);
            int pg = (int)(((unsigned long long)(unsigned)sumG * lastInvW + (1u << 19)) >> 20);
            int pb = (int)(((unsigned long long)(unsigned)sumB * lastInvW + (1u << 19)) >> 20);
            if (sa > 255) sa = 255;
            if (boostContrast && sa > 0 && sa < 255) {
                int sa2 = sa + ((sa * (255 - sa)) >> 8);
                if (sa2 > 255) sa2 = 255;
                unsigned scale16 = ((unsigned)sa2 * (unsigned)g_rcp256[sa]);
                pr = (int)((((unsigned)pr * scale16) + 32768u) >> 16);
                pg = (int)((((unsigned)pg * scale16) + 32768u) >> 16);
                pb = (int)((((unsigned)pb * scale16) + 32768u) >> 16);
                sa = sa2;
            }
            // Enforce premultiplied invariant pr,pg,pb <= sa so 1:1 SWAR over-blend NEVER overflows!
            if (pr > sa) pr = sa;
            if (pg > sa) pg = sa;
            if (pb > sa) pb = sa;
            drow[x] = ((unsigned)sa << 24) | ((unsigned)pr << 16) | ((unsigned)pg << 8) | (unsigned)pb;
            if (x < s0) s0 = x;
            s1 = x + 1;
        }
        dstSpans[y * 2] = (short)s0;
        dstSpans[y * 2 + 1] = (short)s1;
    }
}

// Blazing-fast 1:1 display-resolution premultiplied text blit with per-row tight spans (~10x faster on ARM11!)
static void blit_text_cached_1to1(BLCanvas* c, const BLCTextEntry* te,
                                  float rx, float ry, int r, int g, int b, int a) {
    if (!c || !c->fb || !te || !te->argb || te->dispW <= 0 || te->dispH <= 0 || a <= 0) return;
    float gx = c->offX[c->depth] + rx;
    float gy = c->offY[c->depth] + ry;
    int dx0 = to_disp_x(c, gx), dy0 = to_disp_y(c, gy);
    int dw = te->dispW, dh = te->dispH;
    const BLCRect& cl = c->clip[c->depth];
    int cy0 = dy0 < cl.y0 ? cl.y0 : dy0;
    int cy1 = (dy0 + dh) > cl.y1 ? cl.y1 : (dy0 + dh);
    if (cy0 >= cy1 || dx0 >= cl.x1 || dx0 + dw <= cl.x0) return;

    r = clampi(r, 0, 255); g = clampi(g, 0, 255); b = clampi(b, 0, 255); a = clampi(a, 0, 255);
    const unsigned* src = te->argb;
    const short* spans = (const short*)(src + dw * dh);

    // Fast path 1: Full-opacity white or pure yellow (90%+ of all menu, Dev Menu, Move List, Fight Stats text!)
    if (a >= 255 && ((r == 255 && g == 255 && b == 255) || (r == 255 && g == 255 && b == 0))) {
        const unsigned colMask = (b == 0) ? 0xFFFFFF00u : 0xFFFFFFFFu;
        for (int y = cy0; y < cy1; ++y) {
            int sy = y - dy0;
            int sx0 = (int)spans[sy * 2];
            int sx1 = (int)spans[sy * 2 + 1];
            if (sx0 >= sx1) continue;
            int x0 = dx0 + sx0;
            int x1 = dx0 + sx1;
            if (x0 < cl.x0) { sx0 += (cl.x0 - x0); x0 = cl.x0; }
            if (x1 > cl.x1) { x1 = cl.x1; }
            if (x0 >= x1) continue;
            const unsigned* sp = src + sy * dw + sx0;
            unsigned* dp = c->fb + y * c->dispW + x0;
            unsigned* dpe = c->fb + y * c->dispW + x1;
            while (dp < dpe) {
                unsigned p = *sp++;
                unsigned pa = p >> 24;
                if (pa == 0u) { ++dp; continue; }
                p &= colMask;
                if (pa >= 255u) {
                    *dp++ = p;
                } else {
                    unsigned ia = 256u - (pa + (pa >> 7));
                    unsigned d = *dp;
                    unsigned rb = (p & 0x00FF00FFu) + ((((d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu);
                    unsigned g_ = (p & 0x0000FF00u) + ((((d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u);
                    *dp++ = 0xFF000000u | rb | g_;
                }
            }
        }
        return;
    }

    // Fast path 2: General color tint & alpha (fade/blink/green/red status text)
    const unsigned fr = (a >= 255) ? (unsigned)r : div255u((unsigned)r * (unsigned)a);
    const unsigned fg = (a >= 255) ? (unsigned)g : div255u((unsigned)g * (unsigned)a);
    const unsigned fb = (a >= 255) ? (unsigned)b : div255u((unsigned)b * (unsigned)a);
    const bool fullA = (a >= 255);
    for (int y = cy0; y < cy1; ++y) {
        int sy = y - dy0;
        int sx0 = (int)spans[sy * 2];
        int sx1 = (int)spans[sy * 2 + 1];
        if (sx0 >= sx1) continue;
        int x0 = dx0 + sx0;
        int x1 = dx0 + sx1;
        if (x0 < cl.x0) { sx0 += (cl.x0 - x0); x0 = cl.x0; }
        if (x1 > cl.x1) { x1 = cl.x1; }
        if (x0 >= x1) continue;
        const unsigned* sp = src + sy * dw + sx0;
        unsigned* dp = c->fb + y * c->dispW + x0;
        unsigned* dpe = c->fb + y * c->dispW + x1;
        while (dp < dpe) {
            unsigned p = *sp++;
            unsigned pa = p >> 24;
            if (pa == 0u) { ++dp; continue; }
            unsigned fa = fullA ? pa : div255u(pa * (unsigned)a);
            if (fa == 0u) { ++dp; continue; }
            unsigned pr = div255u(((p >> 16) & 255u) * fr);
            unsigned pg = div255u(((p >> 8) & 255u) * fg);
            unsigned pb = div255u((p & 255u) * fb);
            if (fa >= 255u) {
                *dp++ = 0xFF000000u | (pr << 16) | (pg << 8) | pb;
            } else {
                unsigned ia = 256u - (fa + (fa >> 7));
                unsigned d = *dp;
                unsigned nr = pr + (((d >> 16) & 255u) * ia >> 8);
                unsigned ng = pg + (((d >> 8) & 255u) * ia >> 8);
                unsigned nb = pb + ((d & 255u) * ia >> 8);
                if (nr > 255u) nr = 255u;
                if (ng > 255u) ng = 255u;
                if (nb > 255u) nb = 255u;
                *dp++ = 0xFF000000u | (nr << 16) | (ng << 8) | nb;
            }
        }
    }
}

static const BLCTextEntry* get_or_render_text(BLCanvas* c, int fontId, const char* utf8,
                                              int boxW, int boxH, int align, int effect, unsigned strokeColBGR) {
    if (!c || !c->fonts || !utf8 || !utf8[0] || boxW <= 0 || boxH <= 0) return 0;
    unsigned h = fnv1a(utf8);
    // Search 64-slot LRU cache
    int freeSlot = -1, oldest = 0;
    unsigned oldestStamp = 0xffffffffu;
    for (int i = 0; i < BLC_TEXT_CACHE; ++i) {
        BLCTextEntry& e = c->tcache[i];
        if (e.argb && e.hash == h && e.fontId == fontId && e.boxW == boxW && e.boxH == boxH &&
            e.align == align && e.effect == effect && e.strokeCol == strokeColBGR) {
            e.stamp = ++c->textClock;
            return &e;
        }
        if (!e.argb && freeSlot < 0) freeSlot = i;
        if (e.argb && e.stamp < oldestStamp) { oldestStamp = e.stamp; oldest = i; }
    }

    int layW = boxW, layH = boxH;
    BLC_TextLayoutBox(c, boxW, boxH, &layW, &layH);

    int nChunks = 0, ow = 0, oh = 0, tw = 0, th = 0;
    if (!BLText_Layout(c->fonts, fontId, (const unsigned char*)utf8, layW, layH, align, effect,
                       1.0f, 1.0f, 1.0f, 1.0f, gTxtChunks, 512, &nChunks, &ow, &oh, &tw, &th))
        return 0;
    if (ow <= 0 || oh <= 0 || tw <= 0 || th <= 0) return 0;

    unsigned* tmpBuf = (unsigned*)c->allocFn(c->allocUser, (unsigned)tw * (unsigned)th * 4u);
    if (!tmpBuf) {
        BLC_FlushTextCache(c);
        freeSlot = 0;
        tmpBuf = (unsigned*)c->allocFn(c->allocUser, (unsigned)tw * (unsigned)th * 4u);
        if (!tmpBuf) return 0;
    }
    if (!BLText_Render(c->fonts, fontId, (const unsigned char*)utf8, layW, layH, align, effect,
                       1.0f, 1.0f, 1.0f, 1.0f, strokeColBGR, gTxtChunks, 512,
                       tmpBuf, tw * th, &ow, &oh, &tw, &th)) {
        c->freeFn(c->allocUser, tmpBuf);
        return 0;
    }
    // Convert ABGR (CFont native) -> premultiplied ARGB inside active (ow x oh) region only!
    for (int y = 0; y < oh; ++y) {
        unsigned* row = tmpBuf + y * tw;
        for (int x = 0; x < ow; ++x) {
            unsigned p = row[x];
            unsigned pa = p >> 24;
            if (pa == 0u) {
                row[x] = 0u;
            } else if (pa == 255u) {
                row[x] = 0xFF000000u | ((p & 0x000000FFu) << 16) | (p & 0x0000FF00u) | ((p & 0x00FF0000u) >> 16);
            } else {
                unsigned pr = div255u((p & 0xFFu) * pa);
                unsigned pg = div255u(((p >> 8) & 0xFFu) * pa);
                unsigned pb = div255u(((p >> 16) & 0xFFu) * pa);
                row[x] = (pa << 24) | (pr << 16) | (pg << 8) | pb;
            }
        }
    }

    // Compute exact pre-scaled display-resolution dimensions & allocate compact buffer (+ trailing row spans)
    int dw, dh, refOutW, refOutH;
    if (c->dispW < c->dispH && c->scaleX > 0.0f && c->scaleY > 0.0f) {
        dw = (int)((float)ow * c->textScaleX + 0.5f);
        dh = (int)((float)oh * c->textScaleY + 0.5f);
        int maxDw = (int)((float)boxW * c->scaleX + 0.5f);
        int maxDh = (int)((float)boxH * c->scaleY + 0.5f);
        if (maxDw > 0 && dw > maxDw) dw = maxDw;
        if (maxDh > 0 && dh > maxDh) dh = maxDh;
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        refOutW = (int)((float)dw / c->scaleX + 0.5f);
        refOutH = (int)((float)dh / c->scaleY + 0.5f);
    } else {
        dw = (c->refW > 0) ? ((ow * c->vpW + (c->refW >> 1)) / c->refW) : ow;
        dh = (c->refH > 0) ? ((oh * c->vpH + (c->refH >> 1)) / c->refH) : oh;
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        refOutW = ow;
        refOutH = oh;
    }

    int slot = freeSlot >= 0 ? freeSlot : oldest;
    if (c->tcache[slot].argb) { c->freeFn(c->allocUser, c->tcache[slot].argb); c->tcache[slot].argb = 0; }
    unsigned compactBytes = (unsigned)(dw * dh) * 4u + (unsigned)(dh * 2) * (unsigned)sizeof(short);
    unsigned* compactBuf = (unsigned*)c->allocFn(c->allocUser, compactBytes);
    if (!compactBuf) {
        BLC_FlushTextCache(c);
        slot = 0;
        compactBuf = (unsigned*)c->allocFn(c->allocUser, compactBytes);
        if (!compactBuf) {
            c->freeFn(c->allocUser, tmpBuf);
            return 0;
        }
    }

    const bool boostContrast = (effect == BLTXT_NONE) && (dw < ow || dh < oh);
    bake_text_display(tmpBuf, tw, ow, oh, compactBuf, (short*)(compactBuf + dw * dh), dw, dh, boostContrast);
    c->freeFn(c->allocUser, tmpBuf);

    c->tcache[slot].hash = h;
    c->tcache[slot].fontId = fontId;
    c->tcache[slot].boxW = boxW;
    c->tcache[slot].boxH = boxH;
    c->tcache[slot].align = align;
    c->tcache[slot].effect = effect;
    c->tcache[slot].strokeCol = strokeColBGR;
    c->tcache[slot].outW = refOutW;
    c->tcache[slot].outH = refOutH;
    c->tcache[slot].dispW = dw;
    c->tcache[slot].dispH = dh;
    c->tcache[slot].stamp = ++c->textClock;
    c->tcache[slot].argb = compactBuf;
    return &c->tcache[slot];
}

bool BLC_MeasureTextCached(BLCanvas* c, int fontId, const char* utf8,
                           int boxW, int boxH, int align, int effect,
                           unsigned strokeColBGR, int* outW, int* outH) {
    if (outW) *outW = 0;
    if (outH) *outH = 0;
    const BLCTextEntry* te = get_or_render_text(c, fontId, utf8, boxW, boxH, align, effect, strokeColBGR);
    if (!te) return false;
    if (outW) *outW = te->outW;
    if (outH) *outH = te->outH;
    return true;
}

void BLC_DrawText(BLCanvas* c, int fontId, const char* utf8,
                  float rx, float ry, int boxW, int boxH,
                  int align, int effect, unsigned strokeColBGR,
                  int r, int g, int b, int a,
                  bool anchorAlign, int* outW, int* outH) {
    if (outW) *outW = 0;
    if (outH) *outH = 0;
    // CCanvas::DrawText (0x48a4ac): always generates text with LEFT align inside box, then shifts x by 0 / -w/2 / -w
    const BLCTextEntry* te = get_or_render_text(c, fontId, utf8, boxW, boxH,
                                                anchorAlign ? BLTXT_LEFT : align, effect, strokeColBGR);
    if (!te) return;
    if (outW) *outW = te->outW;
    if (outH) *outH = te->outH;
    float dx = rx;
    if (anchorAlign) {
        if (align == BLTXT_CENTER) dx -= (float)te->outW * 0.5f;
        else if (align == BLTXT_RIGHT) dx -= (float)te->outW;
    }
    blit_text_cached_1to1(c, te, dx, ry, r, g, b, a);
}

void BLC_DrawTextBox(BLCanvas* c, int fontId, const char* utf8,
                     float rx, float ry, int boxW, int boxH,
                     int align, int effect, unsigned strokeColBGR,
                     int r, int g, int b, int a,
                     int* outW, int* outH) {
    BLC_DrawText(c, fontId, utf8, rx, ry, boxW, boxH, align, effect, strokeColBGR, r, g, b, a, false, outW, outH);
}
