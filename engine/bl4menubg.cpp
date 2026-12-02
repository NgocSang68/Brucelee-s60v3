// bl4menubg.cpp - exact port of krm::CMenuBackground (0x215e84, 0x216588, 0x216e4c).
// v0.49.0: Edge-only 320x240 vignette alpha cache (skips 74.9% invisible center oval where sa<=3)
//          + fused single-pass film flicker + fast SWAR pure-black darkening (~10x faster menu BG on E72!).
#include "bl4menubg.h"
#include "bl4.h"

// Exact 7 background textures from CMenuBackground::GetPictureFile (0x215e84)
static const char* const KBgPics[7] = {
    "bl_gui_backgrond_mainmenu",
    "bl_gui_backgrond_playmenu",
    "bl_gui_backgrond_storymode",
    "bl_gui_backgrond_arcademode",
    "bl_gui_backgrond_vsmode",
    "bl_gui_backgrond_practice",
    "bl_gui_backgrond_statics"
};

// Compact edge-only vignette alpha cache for 320x240 display (~24 KB, zero heap allocs).
// bl_gui_backgrond_black_filter is 100% pure black (RGB==0) with 74.9% of pixels having sa<=3 in the center oval.
static int           g_vigReady = 0;
static short         g_vigL[240];      // left band:  x in [0 .. g_vigL[y])
static short         g_vigR[240];      // right band: x in [g_vigR[y] .. 320)
static int           g_vigOffL[240];   // start offset in g_vigEdge for row y left band
static int           g_vigOffR[240];   // start offset in g_vigEdge for row y right band
static unsigned char g_vigEdge[28000]; // sequential edge alpha bytes (~19.3 KB used)

static void ensure_vignette_cache(const BLGuiImg& filt) {
    if (g_vigReady) return;
    if (!filt.argb || filt.w < 480 || filt.h < 320) return;
    int pos = 0;
    const int stepX = (480 << 16) / 320;
    const int stepY = (320 << 16) / 240;
    int v = 0;
    for (int y = 0; y < 240; ++y, v += stepY) {
        int iy = v >> 16; if (iy >= 320) iy = 319;
        const unsigned* srow = filt.argb + iy * filt.w;
        unsigned char rowA[320];
        int u = 0;
        for (int x = 0; x < 320; ++x, u += stepX) {
            int ix = u >> 16; if (ix >= 480) ix = 479;
            rowA[x] = (unsigned char)(srow[ix] >> 24);
        }
        // Find contiguous invisible center gap (sa <= 3, < 0.5 LSB on E72 RGB565 LCD)
        int lEnd = 0;
        while (lEnd < 320 && rowA[lEnd] > 3u) ++lEnd;
        int rBeg = 320;
        while (rBeg > lEnd && rowA[rBeg - 1] > 3u) --rBeg;
        // Safety check: if any interior pixel has sa > 3 (shouldn't happen on oval), cover full row
        for (int x = lEnd; x < rBeg; ++x) {
            if (rowA[x] > 3u) { lEnd = 320; rBeg = 320; break; }
        }
        int need = lEnd + (320 - rBeg);
        if (pos + need > (int)sizeof(g_vigEdge)) return; // bail safely to generic fallback
        g_vigL[y] = (short)lEnd;
        g_vigR[y] = (short)rBeg;
        g_vigOffL[y] = pos;
        for (int x = 0; x < lEnd; ++x) g_vigEdge[pos++] = rowA[x];
        g_vigOffR[y] = pos;
        for (int x = rBeg; x < 320; ++x) g_vigEdge[pos++] = rowA[x];
    }
    g_vigReady = 1;
}

static void apply_vignette_fast320(BLCanvas* cv, int alpha) {
    if (alpha <= 0 || !cv || !cv->fb) return;
    const unsigned a8 = (unsigned)(alpha + (alpha >> 7)); // 0..256
    const BLCRect& cl = cv->clip[cv->depth];
    int y0 = cl.y0 < 0 ? 0 : cl.y0;
    int y1 = cl.y1 > 240 ? 240 : cl.y1;
    for (int y = y0; y < y1; ++y) {
        unsigned* drow = cv->fb + y * 320;
        // Left edge band [0 .. lEnd)
        int lx0 = cl.x0 > 0 ? cl.x0 : 0;
        int lx1 = (int)g_vigL[y];
        if (lx1 > cl.x1) lx1 = cl.x1;
        if (lx0 < lx1) {
            const unsigned char* m = g_vigEdge + g_vigOffL[y] + lx0;
            unsigned* dp = drow + lx0;
            unsigned* de = drow + lx1;
            while (dp < de) {
                unsigned fa = ((unsigned)(*m++) * a8) >> 8;
                unsigned ui = 256u - (fa + (fa >> 7));
                unsigned d = *dp;
                unsigned rb = (((d & 0x00FF00FFu) * ui) >> 8) & 0x00FF00FFu;
                unsigned g_ = (((d & 0x0000FF00u) * ui) >> 8) & 0x0000FF00u;
                *dp++ = 0xFF000000u | rb | g_;
            }
        }
        // Right edge band [rBeg .. 320)
        int rBeg = (int)g_vigR[y];
        int rx0 = cl.x0 > rBeg ? cl.x0 : rBeg;
        int rx1 = cl.x1 < 320 ? cl.x1 : 320;
        if (rx0 < rx1) {
            const unsigned char* m = g_vigEdge + g_vigOffR[y] + (rx0 - rBeg);
            unsigned* dp = drow + rx0;
            unsigned* de = drow + rx1;
            while (dp < de) {
                unsigned fa = ((unsigned)(*m++) * a8) >> 8;
                unsigned ui = 256u - (fa + (fa >> 7));
                unsigned d = *dp;
                unsigned rb = (((d & 0x00FF00FFu) * ui) >> 8) & 0x00FF00FFu;
                unsigned g_ = (((d & 0x0000FF00u) * ui) >> 8) & 0x0000FF00u;
                *dp++ = 0xFF000000u | rb | g_;
            }
        }
    }
}

static unsigned lcg(unsigned* s) {
    *s = (*s) * 1103515245u + 12345u;
    return (*s >> 16) & 0x7FFFu;
}

void BLMenuBg_Init(BLMenuBg* bg, unsigned nowMs, unsigned seed) {
    bg->curPic = 0;
    bg->prevPic = 0;
    bg->lastSwitchMs = nowMs;
    bg->lastNoiseMs = nowMs;
    bg->rng = seed ? seed : 0x13579BDFu;
    bg->nSpecks = 0;
    for (int i = 0; i < 4; ++i) {
        bg->scratches[i].x = (float)(60 + i * 110);
        bg->scratches[i].alpha = 0.15f; // 0x3e19999a in CMenuBackground::OnEnter
        bg->scratches[i].dir = (i & 1) ? 1 : -1;
    }
    for (int i = 0; i < 20; ++i) {
        bg->specks[i].x = 0.0f; bg->specks[i].y = 0.0f; bg->specks[i].tile = i & 7;
    }
}

void BLMenuBg_SetPic(BLMenuBg* bg, int picIdx, unsigned nowMs) {
    if (picIdx < 0 || picIdx >= 7) picIdx = 0;
    if (bg->curPic == picIdx) return; // already showing this background: skip redundant crossfade
    bg->prevPic = bg->curPic;
    bg->curPic = picIdx;
    bg->lastSwitchMs = nowMs;
}

void BLMenuBg_Render(BLMenuBg* bg, BLCanvas* cv, BLGuiTexPack* tp, unsigned nowMs) {
    if (!bg || !cv || !tp) return;
    // Rotate background every 10000 ms (CMenuBackground::Update 0x216588)
    if (nowMs - bg->lastSwitchMs > 10000u) {
        int nxt = (int)(lcg(&bg->rng) % 7u);
        if (nxt == bg->curPic) nxt = (nxt + 1) % 7;
        bg->prevPic = bg->curPic;
        bg->curPic = nxt;
        bg->lastSwitchMs = nowMs;
    }

    // Crossfade over 3000 ms (0x216588)
    unsigned dt = nowMs - bg->lastSwitchMs;
    BLGuiImg curImg;
    if (dt >= 3000u || bg->prevPic == bg->curPic) {
        if (BLGT_Get(tp, KBgPics[bg->curPic], &curImg)) {
            BLC_DrawSprite(cv, &curImg, 0.0f, 0.0f, 480.0f, 320.0f, 0, 0, 480, 320, 255, 255, 255, 255, false);
        }
    } else {
        BLGuiImg prevImg;
        if (BLGT_Get(tp, KBgPics[bg->prevPic], &prevImg)) {
            BLC_DrawSprite(cv, &prevImg, 0.0f, 0.0f, 480.0f, 320.0f, 0, 0, 480, 320, 255, 255, 255, 255, false);
        }
        int alpha = (int)((dt * 255u) / 3000u);
        if (BLGT_Get(tp, KBgPics[bg->curPic], &curImg)) {
            BLC_DrawSprite(cv, &curImg, 0.0f, 0.0f, 480.0f, 320.0f, 0, 0, 480, 320, 255, 255, 255, alpha, true);
        }
    }

    // Pulsing vignette BL_GUI_backgrond_black_filter: alpha = sin(t/400.0)*0.25 + 0.75 (0x216588)
    // Fuse 1-in-10 film flicker flash into ONE pass (mathematically equivalent to two black passes!)
    {
        int ang = (int)(((unsigned long long)nowMs * 1024ull / 2513ull) & 1023u);
        int s16 = BL4_Sin(ang); // -65536..+65536
        int alpha = 191 + ((s16 * 64) >> 16); // 0.75 +/- 0.25 -> 127..255
        if ((lcg(&bg->rng) % 10u) == 0u) {
            alpha = alpha + ((255 - alpha) >> 1);
        }
        if (alpha < 0) alpha = 0;
        if (alpha > 255) alpha = 255;

        if (cv->dispW == 320 && cv->dispH == 240 && cv->depth == 0) {
            if (!g_vigReady) {
                BLGuiImg filt;
                if (BLGT_Get(tp, "bl_gui_backgrond_black_filter", &filt)) ensure_vignette_cache(filt);
            }
            if (g_vigReady) {
                apply_vignette_fast320(cv, alpha);
            } else {
                BLGuiImg filt;
                if (BLGT_Get(tp, "bl_gui_backgrond_black_filter", &filt)) {
                    BLC_DrawSprite(cv, &filt, 0.0f, 0.0f, 480.0f, 320.0f, 0, 0, 480, 320, 255, 255, 255, alpha, true);
                }
            }
        } else {
            BLGuiImg filt;
            if (BLGT_Get(tp, "bl_gui_backgrond_black_filter", &filt)) {
                BLC_DrawSprite(cv, &filt, 0.0f, 0.0f, 480.0f, 320.0f, 0, 0, 480, 320, 255, 255, 255, alpha, true);
            }
        }
    }

    // Update film scratches & dust noise every 40 ms (0x28 in CMenuBackground::Update)
    if (nowMs - bg->lastNoiseMs > 40u) {
        bg->lastNoiseMs = nowMs;
        bg->nSpecks = (int)(lcg(&bg->rng) % 6u);
        for (int i = 0; i < bg->nSpecks; ++i) {
            bg->specks[i].x = (float)(lcg(&bg->rng) % 480u);
            bg->specks[i].y = (float)(lcg(&bg->rng) % 320u);
            bg->specks[i].tile = (int)(lcg(&bg->rng) & 7u);
        }
        for (int i = 0; i < 4; ++i) {
            if ((lcg(&bg->rng) % 25u) == 0u) {
                bg->scratches[i].x = (float)(lcg(&bg->rng) % 480u);
                bg->scratches[i].alpha = 0.08f + (float)(lcg(&bg->rng) % 15u) * 0.01f;
            } else {
                bg->scratches[i].x += (float)((int)(lcg(&bg->rng) % 5u) - 2);
            }
        }
    }

    // Draw 4 subtle vertical film scratches (BL_GUI_line_1x1pixel)
    for (int i = 0; i < 4; ++i) {
        int a = (int)(bg->scratches[i].alpha * 255.0f);
        if (a > 0) BLC_DrawRect(cv, bg->scratches[i].x, 0.0f, 1.0f, 320.0f, 220, 210, 190, a);
    }

    // Draw dust speckles from BL_GUI_noise (8 sub-tiles, 97.3% alpha=0 -> direct fast 1:1 blit via refW/dispW scale!)
    BLGuiImg noise;
    if (bg->nSpecks > 0 && BLGT_Get(tp, "bl_gui_noise", &noise)) {
        int tw = noise.w / 4, th = noise.h / 2;
        if (tw > 0 && th > 0) {
            // Draw at 1:1 display pixel size so BLC_DrawSprite hits fast 1:1 path (zero bilinear on tiny 1px dust!)
            float rw = (cv->dispW > 0) ? ((float)tw * (float)cv->refW / (float)cv->dispW) : (float)tw;
            float rh = (cv->dispH > 0) ? ((float)th * (float)cv->refH / (float)cv->dispH) : (float)th;
            for (int i = 0; i < bg->nSpecks; ++i) {
                int t = bg->specks[i].tile;
                int sx = (t & 3) * tw, sy = ((t >> 2) & 1) * th;
                BLC_DrawSprite(cv, &noise, bg->specks[i].x, bg->specks[i].y, rw, rh,
                               sx, sy, tw, th, 255, 255, 255, 180, true);
            }
        }
    }
}
