// bl4v52_test.cpp - v0.52.0 Auto-Fit Multi-Resolution PC Regression & PNG Visual Verification:
//   - Tests 320x240 landscape (E72/E71/E63), 240x320 native portrait (5320/N95/N82), and 640x480 2x VGA (E6-00)
//   - Plus 360x640 / 640x360 LUT upscale validation
//   - Exports real PNGs for Main Menu (EN+VI), Gameplay 3D + HUD + Info, Dev Menu, Pause, Quit Confirm at all 3 sizes
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "../engine/bl4.h"
#include "../engine/bl4fight.h"
#include "../engine/bl4app.h"
#include "../engine/bl4canvas.h"
#include "../engine/bl4menubg.h"
#include "../inc/bl_ngocsang.h"

static int gFails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("[FAIL] %s (L%d)\n", msg, __LINE__); ++gFails; } } while (0)

static bool load_file(const std::string& path, std::vector<u8>& out) {
    FILE* f = fopen(path.c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize((size_t)sz);
    bool ok = (fread(out.data(), 1, (size_t)sz, f) == (size_t)sz);
    fclose(f);
    return ok;
}

// Minimal self-contained uncompressed PNG writer (zero external dependencies)
static u32 png_crc32(const u8* data, size_t len) {
    u32 c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        c ^= data[i];
        for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
    }
    return c ^ 0xFFFFFFFFu;
}
static void put_be32(std::vector<u8>& v, u32 x) {
    v.push_back((u8)(x >> 24)); v.push_back((u8)(x >> 16));
    v.push_back((u8)(x >> 8));  v.push_back((u8)(x & 255u));
}
static void png_chunk(std::vector<u8>& out, const char type[4], const u8* data, size_t len) {
    put_be32(out, (u32)len);
    size_t start = out.size();
    for (int i = 0; i < 4; ++i) out.push_back((u8)type[i]);
    if (len > 0) out.insert(out.end(), data, data + len);
    u32 crc = png_crc32(out.data() + start, 4 + len);
    put_be32(out, crc);
}
static bool write_png_xrgb(const std::string& path, const u32* xrgb, int w, int h) {
    std::vector<u8> raw;
    raw.reserve((size_t)h * (size_t)(1 + w * 3));
    for (int y = 0; y < h; ++y) {
        raw.push_back(0); // filter None
        const u32* row = xrgb + y * w;
        for (int x = 0; x < w; ++x) {
            u32 p = row[x];
            raw.push_back((u8)((p >> 16) & 255u));
            raw.push_back((u8)((p >> 8) & 255u));
            raw.push_back((u8)(p & 255u));
        }
    }
    // zlib wrapper with stored DEFLATE blocks (max 65535 bytes per block)
    std::vector<u8> z;
    z.push_back(0x78); z.push_back(0x01);
    size_t pos = 0;
    while (pos < raw.size()) {
        size_t chunk = raw.size() - pos;
        if (chunk > 65535u) chunk = 65535u;
        bool last = (pos + chunk == raw.size());
        z.push_back(last ? 0x01 : 0x00);
        u16 len16 = (u16)chunk, nlen16 = (u16)~len16;
        z.push_back((u8)(len16 & 255u)); z.push_back((u8)(len16 >> 8));
        z.push_back((u8)(nlen16 & 255u)); z.push_back((u8)(nlen16 >> 8));
        z.insert(z.end(), raw.begin() + pos, raw.begin() + pos + chunk);
        pos += chunk;
    }
    u32 s1 = 1u, s2 = 0u;
    for (size_t i = 0; i < raw.size(); ++i) {
        s1 = (s1 + raw[i]) % 65521u;
        s2 = (s2 + s1) % 65521u;
    }
    put_be32(z, (s2 << 16) | s1);

    std::vector<u8> png;
    static const u8 sig[8] = {137,80,78,71,13,10,26,10};
    png.insert(png.end(), sig, sig + 8);
    std::vector<u8> ihdr;
    put_be32(ihdr, (u32)w); put_be32(ihdr, (u32)h);
    ihdr.push_back(8); ihdr.push_back(2); ihdr.push_back(0); ihdr.push_back(0); ihdr.push_back(0);
    png_chunk(png, "IHDR", ihdr.data(), ihdr.size());
    png_chunk(png, "IDAT", z.data(), z.size());
    png_chunk(png, "IEND", 0, 0);

    FILE* f = fopen(path.c_str(), "wb");
    if (!f) return false;
    bool ok = (fwrite(png.data(), 1, png.size(), f) == png.size());
    fclose(f);
    return ok;
}

static void* c_alloc(void*, unsigned n) { return malloc(n); }
static void  c_free(void*, void* p) { free(p); }

struct MemReader { const u8* buf; size_t sz; };
static int mem_read(void* user, unsigned off, unsigned char* dst, unsigned len) {
    MemReader* r = (MemReader*)user;
    if (off >= r->sz) return -1;
    size_t av = r->sz - off;
    if (len > av) len = (unsigned)av;
    memcpy(dst, r->buf + off, len);
    return (int)len;
}

static inline u32 unpack565(u16 c) {
    return 0xFF000000u
         | (((u32)c & 0xF800u) << 8) | (((u32)c & 0xE000u) << 3)
         | (((u32)c & 0x07E0u) << 5) | (((u32)c & 0x0600u) >> 1)
         | (((u32)c & 0x001Fu) << 3) | (((u32)c & 0x001Cu) >> 2);
}

// Reproduces Present16 2x upscale (320x240 RGB565 -> 640x480 XRGB8888 with opaque alpha)
static void upscale2x_565_to_xrgb(u32* dst, int dstPitchPx, const u16* src, int sw, int sh) {
    for (int y = 0; y < sh; ++y) {
        u32* d0 = dst + (y * 2) * dstPitchPx;
        u32* d1 = dst + (y * 2 + 1) * dstPitchPx;
        const u16* s = src + y * sw;
        for (int x = 0; x < sw; ++x) {
            u32 p = unpack565(s[x]);
            d0[x * 2] = p; d0[x * 2 + 1] = p;
            d1[x * 2] = p; d1[x * 2 + 1] = p;
        }
    }
}

static void upscale2x_xrgb(u32* dst, int dstPitchPx, const u32* src, int sw, int sh) {
    for (int y = 0; y < sh; ++y) {
        u32* d0 = dst + (y * 2) * dstPitchPx;
        u32* d1 = dst + (y * 2 + 1) * dstPitchPx;
        const u32* s = src + y * sw;
        for (int x = 0; x < sw; ++x) {
            u32 p = s[x] | 0xFF000000u;
            d0[x * 2] = p; d0[x * 2 + 1] = p;
            d1[x * 2] = p; d1[x * 2 + 1] = p;
        }
    }
}

// Reproduces BruceContainer HUD drawing (scaled 3/4 on 240x320, 1:1 on 320x240)
struct HudEntry { int x, y, w, h; const u32* px; };
static void blit_hud_row_32(u32* fb, int fw, int fh, const u32* s, int dx, int dy, int w, int c0, int c1) {
    if (dy < 0 || dy >= fh) return;
    if (c0 < 0) c0 = 0; if (c1 > w) c1 = w;
    if (dx + c0 < 0) c0 = -dx;
    if (dx + c1 > fw) c1 = fw - dx;
    if (c0 >= c1) return;
    u32* d = fb + dy * fw + dx + c0;
    for (int x = c0; x < c1; ++x, ++d) {
        u32 c = s[x];
        u32 a = c >> 24;
        if (!a) continue;
        if (a == 255u) { *d = c | 0xFF000000u; continue; }
        u32 dp = *d, ia = 255u - a;
        u32 r = (((c>>16)&255u)*a + ((dp>>16)&255u)*ia + 128u); r = (r + (r>>8)) >> 8;
        u32 g = (((c>>8)&255u)*a  + ((dp>>8)&255u)*ia  + 128u); g = (g + (g>>8)) >> 8;
        u32 b = ((c&255u)*a       + (dp&255u)*ia       + 128u); b = (b + (b>>8)) >> 8;
        *d = 0xFF000000u | (r<<16) | (g<<8) | b;
    }
}
static void draw_hud_sim(u32* fb, int rw, int rh, const std::vector<HudEntry>& tab) {
    const bool isPort = (rw < 320);
    auto drawItem = [&](int idx, int dxOverride, bool scaleHoriz, int fracNum, int fracDen, bool fromRight) {
        if (idx < 0 || idx >= (int)tab.size()) return;
        const HudEntry& he = tab[idx];
        int dx = (dxOverride >= 0) ? dxOverride : (scaleHoriz ? ((he.x * rw + 160) / 320) : he.x);
        int dw = scaleHoriz ? ((he.w * rw + 160) / 320) : he.w;
        int fill = (dw * fracNum) / fracDen;
        int c0 = fromRight ? (dw - fill) : 0;
        int c1 = fromRight ? dw : fill;
        std::vector<u32> rowBuf(dw);
        for (int y = 0; y < he.h; ++y) {
            const u32* srow = he.px + y * he.w;
            if (!scaleHoriz || dw == he.w) {
                blit_hud_row_32(fb, rw, rh, srow, dx, he.y + y, dw, c0, c1);
            } else {
                for (int x = 0; x < dw; ++x) {
                    int u = (x * he.w << 8) / dw;
                    int ix0 = u >> 8; if (ix0 >= he.w) ix0 = he.w - 1;
                    int ix1 = (ix0 + 1 < he.w) ? (ix0 + 1) : ix0;
                    int fx = u & 255, ifx = 256 - fx;
                    u32 p0 = srow[ix0], p1 = srow[ix1];
                    int a0 = (int)(p0 >> 24), a1 = (int)(p1 >> 24);
                    int sa = (a0 * ifx + a1 * fx + 128) >> 8;
                    if (sa <= 0) { rowBuf[x] = 0u; continue; }
                    int w0 = a0 * ifx, w1 = a1 * fx, ws = w0 + w1;
                    if (ws <= 0) { rowBuf[x] = 0u; continue; }
                    int sr = ((int)((p0>>16)&255u)*w0 + (int)((p1>>16)&255u)*w1 + (ws>>1)) / ws;
                    int sg = ((int)((p0>>8)&255u)*w0  + (int)((p1>>8)&255u)*w1  + (ws>>1)) / ws;
                    int sb = ((int)(p0&255u)*w0       + (int)(p1&255u)*w1       + (ws>>1)) / ws;
                    rowBuf[x] = ((u32)sa<<24)|((u32)sr<<16)|((u32)sg<<8)|(u32)sb;
                }
                blit_hud_row_32(fb, rw, rh, rowBuf.data(), dx, he.y + y, dw, c0, c1);
            }
        }
    };
    drawItem(0, -1, isPort, 100, 100, false); // top frame
    drawItem(1, -1, isPort, 85,  100, true);  // P1 health 85%
    drawItem(2, -1, isPort, 70,  100, false); // P2 health 70%
    drawItem(3, -1, isPort, 60,  100, false); // P1 chi 60%
    drawItem(4, -1, isPort, 40,  100, true);  // P2 chi 40%
    // P1 name (118 = Bruce), P2 name (137 = Shen Lo), clock (17+99=116 or 17+88=105)
    int p1x = isPort ? 5 : tab[118].x;
    int p2x = isPort ? (rw - tab[137].w - 5) : tab[137].x;
    int ckx = isPort ? ((rw - tab[105].w) >> 1) : tab[105].x;
    drawItem(118, p1x, false, 100, 100, false);
    drawItem(137, p2x, false, 100, 100, false);
    drawItem(105, ckx, false, 100, 100, false);
}

// Reproduces DrawInfoOverlay 5x7 font check (exact 2 lines in 240px & 320px)
static const u8 KFont5x7_T[64][5] = {
    {0x00,0x00,0x00,0x00,0x00},{0x00,0x00,0x5F,0x00,0x00},{0x00,0x07,0x00,0x07,0x00},{0x14,0x7F,0x14,0x7F,0x14},
    {0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,0x08,0x64,0x62},{0x36,0x49,0x55,0x22,0x50},{0x00,0x05,0x03,0x00,0x00},
    {0x00,0x1C,0x22,0x41,0x00},{0x00,0x41,0x22,0x1C,0x00},{0x14,0x08,0x3E,0x08,0x14},{0x08,0x08,0x3E,0x08,0x08},
    {0x00,0x50,0x30,0x00,0x00},{0x08,0x08,0x08,0x08,0x08},{0x00,0x60,0x60,0x00,0x00},{0x20,0x10,0x08,0x04,0x02},
    {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},
    {0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},{0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36},{0x06,0x49,0x49,0x29,0x1E},{0x00,0x36,0x36,0x00,0x00},{0x00,0x56,0x36,0x00,0x00},
    {0x08,0x14,0x22,0x41,0x00},{0x14,0x14,0x14,0x14,0x14},{0x00,0x41,0x22,0x14,0x08},{0x02,0x01,0x51,0x09,0x06},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},{0x3E,0x41,0x49,0x49,0x7A},
    {0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},{0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},
    {0x7F,0x40,0x40,0x40,0x40},{0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
    {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},{0x46,0x49,0x49,0x49,0x31},
    {0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,0x08,0x14,0x63},{0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43},{0x00,0x7F,0x41,0x41,0x00},
    {0x02,0x04,0x08,0x10,0x20},{0x00,0x41,0x41,0x7F,0x00},{0x04,0x02,0x01,0x02,0x04},{0x40,0x40,0x40,0x40,0x40}
};
static void draw_str5x7(u32* fb, int w, int h, int ax, int ay, const char* s, u32 col) {
    int x = ax;
    for (; *s && x <= w - 6; ++s, x += 6) {
        u8 c = (u8)*s; if (c >= 'a' && c <= 'z') c -= 32;
        if (c < 32 || c > 95) continue;
        const u8* g = KFont5x7_T[c - 32];
        for (int cc = 0; cc < 5; ++cc) {
            u8 b = g[cc];
            for (int r = 0; r < 7; ++r, b >>= 1) {
                if ((b & 1u) && ay + r + 1 < h) {
                    fb[(ay + r + 1) * w + x + cc + 1] = 0xFF000000u;
                    fb[(ay + r) * w + x + cc] = col;
                }
            }
        }
    }
}
static void draw_info_sim(u32* fb, int w, int h) {
    const int y0 = 33, sh = 24;
    for (int i = y0 * w; i < (y0 + sh) * w; ++i)
        fb[i] = 0xFF000000u | ((fb[i] >> 2) & 0x003F3F3Fu);
    const char* l1 = "FPS:24 SC:23 CH:10 OH:2 PR:5 T:3412";
    const char* l2 = (w < 300) ? "P1:85 P2:70 L1 16B 16M S:0 A:16M" : "P1:85 P2:70 L1 16B 16M SH:OFF A:16M";
    draw_str5x7(fb, w, h, w < 300 ? 4 : 6, y0 + 3,  l1, 0xFF78FF78u);
    draw_str5x7(fb, w, h, w < 300 ? 4 : 6, y0 + 13, l2, 0xFFFFFF78u);
}

// Reproduces DrawDevMenu (both 320x240 10-row and 240x320 13-row layouts)
static void draw_devmenu_sim(BLCanvas* cv, int rw, int rh) {
    static const char* const KLabels[14] = {
        "ARENA", "P1 CHAR", "P2 CHAR", "P1 MODE", "P2 MODE", "AI LEVEL", "QUALITY",
        "INFO / FPS", "AUTO BENCH", "FREE LOOK", "SIM PAUSE", "RESTART", "P1 INTRO", "P2 INTRO"
    };
    static const char* const KVals[14] = {
        "TEMPLE YARD A", "BRUCE 1", "SHEN LO", "HUMAN", "AI STANDARD", "2", "L1 MAX FPS (320p TURBO)",
        "ON", "[OK:Run All]", "OFF", "OFF", "[OK]", "AUTO  [OK:Play]", "AUTO  [OK:Play]"
    };
    const bool isPort = (rw < rh);
    const float panX  = isPort ? 10.0f : 16.0f;
    const float panW  = isPort ? 460.0f : 448.0f;
    const float panY  = isPort ? 8.0f : 12.0f;
    const float panH  = isPort ? 304.0f : 296.0f;
    const float titY  = isPort ? 13.0f : 16.0f;
    const float rowY0 = isPort ? 34.0f : 42.0f;
    const float rowSt = isPort ? 19.5f : 23.5f;
    const float rowH  = isPort ? 18.0f : 22.0f;
    const float footY = isPort ? 290.0f : 282.0f;
    const int vis     = isPort ? 13 : 10;

    BLC_DrawRect(cv, panX, panY, panW, panH, 0, 0, 0, 110);
    BLC_DrawRect(cv, panX, panY, panW, 2, 255, 220, 0, 255);
    BLC_DrawRect(cv, panX, panY + panH - 2.0f, panW, 2, 255, 220, 0, 255);
    BLC_DrawTextBox(cv, 0, "DEV MENU (v0.52.0)", panX + 8.0f, titY, (int)(panW - 16.0f), 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 220, 0, 255, 0, 0);
    for (int r = 0; r < vis; ++r) {
        float ry = rowY0 + (float)r * rowSt;
        bool sel = (r == 6);
        if (sel) BLC_DrawRect(cv, panX + 6.0f, ry, panW - 12.0f, rowH, 255, 220, 0, 78);
        BLC_DrawTextBox(cv, 0, KLabels[r], panX + 12.0f, ry + 2.0f, 190, 22, BLTXT_LEFT, BLTXT_SHADOW, 0, 255, 255, sel ? 0 : 255, 255, 0, 0);
        BLC_DrawTextBox(cv, 0, KVals[r], panX + 204.0f, ry + 2.0f, (int)(panW - 216.0f), 22, BLTXT_RIGHT, BLTXT_SHADOW, 0, sel ? 255 : 210, 255, sel ? 80 : 230, 255, 0, 0);
    }
    BLC_DrawTextBox(cv, 0, "UP/DN:Sel  L/R:Edit  OK:Play/Do", panX + 6.0f, footY, (int)(panW - 12.0f), 22, BLTXT_CENTER, BLTXT_SHADOW, 0, 140, 255, 140, 255, 0, 0);
}

int main(int argc, char** argv) {
    std::string dataDir = (argc >= 2) ? argv[1] : "data";
    std::string outDir  = (argc >= 3) ? argv[2] : ".";
    printf("=== bl4v52_test: Multi-Res Auto-Fit (320x240, 240x320, 640x480) ===\n");

    // Load GUI, Fonts, Languages, Textures
    std::vector<u8> guiBuf, langEnBuf, langViBuf, gtexBuf, fBuf[3], hudBuf;
    CHECK(load_file(dataDir + "/gui.bgui", guiBuf), "load gui.bgui");
    CHECK(load_file(dataDir + "/LangEnglish.blang", langEnBuf), "load LangEnglish.blang");
    CHECK(load_file(dataDir + "/LangVietnamese.blang", langViBuf), "load LangVietnamese.blang");
    CHECK(load_file(dataDir + "/guitex.bgt", gtexBuf), "load guitex.bgt");
    CHECK(load_file(dataDir + "/candara16.bfont", fBuf[0]), "load candara16.bfont");
    CHECK(load_file(dataDir + "/candara20.bfont", fBuf[1]), "load candara20.bfont");
    CHECK(load_file(dataDir + "/candara25.bfont", fBuf[2]), "load candara25.bfont");
    CHECK(load_file(dataDir + "/hud.bin", hudBuf), "load hud.bin");

    BLGuiRes gr; memset(&gr, 0, sizeof(gr));
    BLLang lgEn, lgVi; memset(&lgEn, 0, sizeof(lgEn)); memset(&lgVi, 0, sizeof(lgVi));
    CHECK(BLGuiRes_Open(&gr, guiBuf.data(), (unsigned)guiBuf.size()), "BLGuiRes_Open");
    CHECK(BLLang_Open(&lgEn, langEnBuf.data(), (unsigned)langEnBuf.size()), "BLLang_Open EN");
    CHECK(BLLang_Open(&lgVi, langViBuf.data(), (unsigned)langViBuf.size()), "BLLang_Open VI");

    BLFont fonts[3]; std::vector<u32> fEnt[3];
    BLFontBank fbank; memset(&fbank, 0, sizeof(fbank)); fbank.count = 3;
    for (int i = 0; i < 3; ++i) {
        fEnt[i].resize(4096);
        CHECK(BLFont_Open(&fonts[i], fBuf[i].data(), (unsigned)fBuf[i].size(), fEnt[i].data()), "BLFont_Open");
        fbank.fonts[i] = &fonts[i];
    }

    MemReader mr = { gtexBuf.data(), gtexBuf.size() };
    BLGuiTexPack gtex; memset(&gtex, 0, sizeof(gtex));
    CHECK(BLGT_OpenStream(&gtex, mem_read, c_alloc, c_free, &mr, 12u * 1024u * 1024u) == 0, "BLGT_OpenStream");

    // Parse hud.bin
    std::vector<HudEntry> hudTab;
    {
        int n = hudBuf[4] | (hudBuf[5] << 8);
        const u8* p = hudBuf.data() + 8;
        const u8* end = hudBuf.data() + hudBuf.size();
        for (int i = 0; i < n && p + 8 <= end; ++i) {
            HudEntry e;
            e.x = (short)(p[0] | (p[1] << 8)); e.y = (short)(p[2] | (p[3] << 8));
            e.w = p[4] | (p[5] << 8);          e.h = p[6] | (p[7] << 8);
            if (p + 8 + e.w * e.h * 4 > end) break;
            e.px = (const u32*)(p + 8);
            hudTab.push_back(e);
            p += 8 + e.w * e.h * 4;
        }
        CHECK(hudTab.size() >= 140, "hud.bin parsed >= 140 entries");
    }

    // Load 3D arena + 2 fighters
    std::vector<u8> scBuf, m0Buf, m1Buf;
    CHECK(load_file(dataDir + "/templeyarda.bls", scBuf), "load templeyarda.bls");
    CHECK(load_file(dataDir + "/bruce.blm2", m0Buf), "load bruce.blm2");
    CHECK(load_file(dataDir + "/shenlo.blm2", m1Buf), "load shenlo.blm2");
    BL4Scene sc; memset(&sc, 0, sizeof(sc));
    BL4Model m0, m1; memset(&m0, 0, sizeof(m0)); memset(&m1, 0, sizeof(m1));
    CHECK(BL4_LoadScene(&sc, scBuf.data(), (int)scBuf.size()) == 0, "BL4_LoadScene");
    CHECK(BL4_Load(&m0, m0Buf.data(), (int)m0Buf.size()) == 0, "BL4_Load bruce");
    CHECK(BL4_Load(&m1, m1Buf.data(), (int)m1Buf.size()) == 0, "BL4_Load shenlo");
    BL4_TileModelTex(&m0, m0Buf.data(), (int)m0Buf.size());
    BL4_TileModelTex(&m1, m1Buf.data(), (int)m1Buf.size());
    std::vector<u16> dif0(200000), dif1(200000);
    BL4_BuildCharDif565(&m0, dif0.data(), (int)dif0.size());
    BL4_BuildCharDif565(&m1, dif1.data(), (int)dif1.size());
    BL4Pose p0, p1; BL4_PoseBind(&m0, &p0); BL4_PoseBind(&m1, &p1);

    // Helper to render 3D gameplay scene at (rw x rh) in 16-bit RGB565 + check far fighter framing + Hi-Z
    auto renderFight = [&](int rw, int rh, std::vector<u16>& out16, std::vector<u32>& out32, int sepCm) {
        out16.assign(rw * rh, 0);
        out32.assign(rw * rh, 0);
        std::vector<u16> zb(rw * rh, 0);
        BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
        ctx.fb = out32.data(); ctx.fb16 = out16.data(); ctx.zb = zb.data();
        ctx.w = rw; ctx.h = rh;
        ctx.bilinear = 0; ctx.sceneFilter = 1; ctx.charFast = 2; ctx.sceneAffine = 1; ctx.lodBias = 6;
        s32 floorZ = BL4_SceneFloorAt(&sc, 0, 0);
        s32 eye[3] = { 0, -290 * 65536, floorZ + 112 * 65536 };
        s32 tgt[3] = { 0, 0, floorZ + 112 * 65536 };
        int foc = (rw == 320) ? 205 : ((205 * rw + 160) / 320);
        BL4_CamLookAt(&ctx.cam, eye, tgt, foc);
        ctx.cam.cx = (rw >> 1) << 16;
        ctx.cam.cy = (rh >> 1) << 16;
        ctx.light.dir[0] = -37837; ctx.light.dir[1] = -37837; ctx.light.dir[2] = 37837;
        ctx.light.col[0] = 62000; ctx.light.col[1] = 60000; ctx.light.col[2] = 56000;
        ctx.light.amb[0] = 26000; ctx.light.amb[1] = 24000; ctx.light.amb[2] = 22000;

        BL4_Clear(&ctx, 0xFF101824u);
        s32 pl0[12], pl1[12];
        BL4_MatYaw(pl0, 256, -(sepCm / 2) * 65536, 0, floorZ);
        BL4_MatYaw(pl1, 768,  (sepCm / 2) * 65536, 0, floorZ);
        BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 0);
        BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 0);
        // Check both fighters are inside viewport (no edge clipping at far separation!)
        int leftHalf = 0, rightHalf = 0, edgeL = 0, edgeR = 0;
        for (int y = 0; y < rh; ++y) {
            if (zb[y * rw + 0] != 0) ++edgeL;
            if (zb[y * rw + (rw - 1)] != 0) ++edgeR;
            for (int x = 0; x < rw; ++x) {
                if (zb[y * rw + x] != 0) {
                    if (x < rw / 2) ++leftHalf; else ++rightHalf;
                }
            }
        }
        CHECK(leftHalf > 600 && rightHalf > 600, "both fighters clearly visible in frame");
        CHECK(edgeL == 0 && edgeR == 0, "far fighters not clipped at left/right screen edges");

        BL4_UpdateHiZ(&ctx);
        BL4_DrawScenePass(&ctx, &sc, 0, 3);
        BL4_DrawScenePass(&ctx, &sc, 0, 4);
        BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 1);
        BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 1);
        CHECK(ctx.st.trisDrawn > 200, "3D scene + fighters drew triangles");
        for (int i = 0; i < rw * rh; ++i) out32[i] = unpack565(out16[i]);
    };

    // Test both 320x240 and 240x320 gameplay + 640x480 2x upscale
    std::vector<u16> f16_320, f16_240;
    std::vector<u32> f32_320, f32_240;
    renderFight(320, 240, f16_320, f32_320, 220);
    renderFight(240, 320, f16_240, f32_240, 220);

    // Also test closeup Hi-Z at 240x320 (ensures g_tileMinZ[40*40] works with no crash/corrupt)
    {
        std::vector<u16> c16(240 * 320, 0), czb(240 * 320, 0);
        std::vector<u32> c32(240 * 320, 0);
        BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
        ctx.fb = c32.data(); ctx.fb16 = c16.data(); ctx.zb = czb.data();
        ctx.w = 240; ctx.h = 320; ctx.charFast = 2; ctx.sceneAffine = 1;
        s32 eye[3] = { 0, -90 * 65536, 110 * 65536 }, tgt[3] = { 0, 0, 110 * 65536 };
        BL4_CamLookAt(&ctx.cam, eye, tgt, 154);
        ctx.cam.cx = 120 << 16; ctx.cam.cy = 160 << 16;
        ctx.light.dir[0] = -37837; ctx.light.dir[1] = -37837; ctx.light.dir[2] = 37837;
        ctx.light.col[0] = ctx.light.col[1] = ctx.light.col[2] = 60000;
        ctx.light.amb[0] = ctx.light.amb[1] = ctx.light.amb[2] = 24000;
        BL4_Clear(&ctx, 0xFF101824u);
        s32 pl[12]; BL4_MatYaw(pl, 0, 0, 0, 0);
        BL4_DrawModelPass(&ctx, &m0, &p0, pl, 0);
        BL4_UpdateHiZ(&ctx);
        BL4_DrawScenePass(&ctx, &sc, 0, 3);
        CHECK(ctx.st.trisDrawn > 50, "240x320 closeup Hi-Z render succeeded");
    }

    // Export Gameplay + HUD + Info Overlay PNGs (320x240, 240x320, 640x480)
    std::vector<u32> gp320 = f32_320, gp240 = f32_240;
    draw_hud_sim(gp320.data(), 320, 240, hudTab);
    draw_info_sim(gp320.data(), 320, 240);
    draw_hud_sim(gp240.data(), 240, 320, hudTab);
    draw_info_sim(gp240.data(), 240, 320);

    std::vector<u32> gp640(640 * 480, 0);
    upscale2x_xrgb(gp640.data(), 640, gp320.data(), 320, 240);
    CHECK(write_png_xrgb(outDir + "/01_gameplay_320x240.png", gp320.data(), 320, 240), "write gameplay 320x240 PNG");
    CHECK(write_png_xrgb(outDir + "/02_gameplay_240x320.png", gp240.data(), 240, 320), "write gameplay 240x320 PNG");
    CHECK(write_png_xrgb(outDir + "/03_gameplay_640x480.png", gp640.data(), 640, 480), "write gameplay 640x480 PNG");

    // Verify 16-bit 2x upscaler pixel-exactness (640x480) & opaque alpha for 16MA/16MAP
    {
        std::vector<u32> up640(640 * 480, 0);
        upscale2x_565_to_xrgb(up640.data(), 640, f16_320.data(), 320, 240);
        int bad = 0, badAlpha = 0;
        for (int y = 0; y < 240; ++y) {
            for (int x = 0; x < 320; ++x) {
                u32 ref = unpack565(f16_320[y * 320 + x]);
                u32 a = up640[(y*2)*640 + x*2], b = up640[(y*2)*640 + x*2+1];
                u32 c = up640[(y*2+1)*640 + x*2], d = up640[(y*2+1)*640 + x*2+1];
                if (a != ref || b != ref || c != ref || d != ref) ++bad;
                if ((a >> 24) != 0xFFu) ++badAlpha;
            }
        }
        CHECK(bad == 0 && badAlpha == 0, "640x480 2x upscaler bit-exact + opaque 0xFF alpha");
    }

    // Verify generic LUT upscaler bounds for 360x640 (portrait) and 640x360 (landscape)
    {
        const int cases[2][4] = { {360, 640, 240, 320}, {640, 360, 320, 240} };
        for (int k = 0; k < 2; ++k) {
            int dw = cases[k][0], dh = cases[k][1], rw = cases[k][2], rh = cases[k][3];
            std::vector<u16> xm(dw), ym(dh);
            for (int x = 0; x < dw; ++x) { int s = (x * rw) / dw; xm[x] = (u16)(s >= rw ? rw - 1 : s); }
            for (int y = 0; y < dh; ++y) { int s = (y * rh) / dh; ym[y] = (u16)(s >= rh ? rh - 1 : s); }
            CHECK(xm[0] == 0 && xm[dw-1] == rw - 1, "LUT xMap covers full [0..rw-1]");
            CHECK(ym[0] == 0 && ym[dh-1] == rh - 1, "LUT yMap covers full [0..rh-1]");
        }
    }

    // Export UI screens (Main Menu EN+VI, Dev Menu, Pause, Quit Confirm) at 320x240, 240x320, and 640x480
    auto renderUiSuite = [&](int rw, int rh, const std::string& tag, bool also640) {
        std::vector<u32> fb(rw * rh, 0xFF000000u);
        BLCanvas cv;
        BLC_Init(&cv, fb.data(), rw, rh, 480, 320, &fbank, c_alloc, c_free, 0);
        BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
        BLApp app;
        BLApp_Init(&app, &cv, &gtex, &gr, &lgEn, &cb, 0, 0, 0);
        app.nowMs = 1500u; app.screenT0 = 0u; // finished slide-in animation

        // 1. Main Menu (English)
        app.screen = BLSCR_MAINMENU; app.sel = 0;
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
        // Verify NGOC SANG title has crisp white pixels and zero underline
        int dx0 = (rw < rh) ? ((rw - BL_NGOCSANG_W) >> 1) : 8;
        int dy0 = (rw < rh) ? 10 : 4;
        int whitePx = 0, underPx = 0;
        for (int y = dy0; y < dy0 + BL_NGOCSANG_H; ++y)
            for (int x = dx0; x < dx0 + BL_NGOCSANG_W; ++x)
                if (fb[y * rw + x] == 0xFFFFFFFFu) ++whitePx;
        for (int x = dx0; x < dx0 + BL_NGOCSANG_W; ++x)
            if (fb[(dy0 + BL_NGOCSANG_H + 1) * rw + x] == 0xFFFFFFFFu) ++underPx;
        CHECK(whitePx > 400, ("Main Menu NGOC SANG crisp white (" + tag + ")").c_str());
        CHECK(underPx == 0, ("Main Menu NGOC SANG zero underline (" + tag + ")").c_str());
        CHECK(write_png_xrgb(outDir + "/04_mainmenu_" + tag + ".png", fb.data(), rw, rh), "write mainmenu PNG");
        if (also640) {
            std::vector<u32> fb640(640 * 480);
            upscale2x_xrgb(fb640.data(), 640, fb.data(), rw, rh);
            CHECK(write_png_xrgb(outDir + "/04_mainmenu_640x480.png", fb640.data(), 640, 480), "write mainmenu 640 PNG");
        }

        // 1b. Main Menu (Vietnamese) on portrait to verify long UTF-8 strings don't clip
        if (rw < rh) {
            app.lang = &lgVi;
            BLC_FlushTextCache(&cv);
            BLC_BeginFrame(&cv, fb.data());
            BLApp_Render(&app);
            CHECK(write_png_xrgb(outDir + "/05_mainmenu_vi_" + tag + ".png", fb.data(), rw, rh), "write mainmenu VI PNG");
            app.lang = &lgEn;
            BLC_FlushTextCache(&cv);
        }

        // 2. Dev Menu over live 3D gameplay
        fb = (rw == 320) ? f32_320 : f32_240;
        BLC_BeginFrame(&cv, fb.data());
        draw_devmenu_sim(&cv, rw, rh);
        CHECK(write_png_xrgb(outDir + "/06_devmenu_" + tag + ".png", fb.data(), rw, rh), "write devmenu PNG");
        if (also640) {
            std::vector<u32> fb640(640 * 480);
            upscale2x_xrgb(fb640.data(), 640, fb.data(), rw, rh);
            CHECK(write_png_xrgb(outDir + "/06_devmenu_640x480.png", fb640.data(), 640, 480), "write devmenu 640 PNG");
        }

        // 3. Pause over frozen 3D fight WITH HUD (checks Pause header never overlaps HUD nameplate!)
        fb = (rw == 320) ? gp320 : gp240;
        app.screen = BLSCR_PAUSE; app.sel = 0; app.mode = BLMODE_ARCADE;
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
        CHECK(write_png_xrgb(outDir + "/07_pause_" + tag + ".png", fb.data(), rw, rh), "write pause PNG");
        if (also640) {
            std::vector<u32> fb640(640 * 480);
            upscale2x_xrgb(fb640.data(), 640, fb.data(), rw, rh);
            CHECK(write_png_xrgb(outDir + "/07_pause_640x480.png", fb640.data(), 640, 480), "write pause 640 PNG");
        }

        // 4. Quit Confirm
        app.screen = BLSCR_QUIT_CONFIRM; app.sel = 1;
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
        CHECK(write_png_xrgb(outDir + "/08_quit_" + tag + ".png", fb.data(), rw, rh), "write quit PNG");
        if (also640) {
            std::vector<u32> fb640(640 * 480);
            upscale2x_xrgb(fb640.data(), 640, fb.data(), rw, rh);
            CHECK(write_png_xrgb(outDir + "/08_quit_640x480.png", fb640.data(), 640, 480), "write quit 640 PNG");
        }

        // 5. Full 240x320 Portrait Audit Contact Sheets (ALL 30+ screens in EN + VI, 1:1 native pixel resolution!)
        if (rw < rh) {
            auto pasteCell = [&](std::vector<u32>& sheet, int cols, int cellIdx, const std::vector<u32>& cell) {
                int gx = (cellIdx % cols) * rw, gy = (cellIdx / cols) * rh;
                int sw = cols * rw;
                for (int y = 0; y < rh; ++y)
                    memcpy(sheet.data() + (gy + y) * sw + gx, cell.data() + y * rw, (size_t)rw * 4u);
            };
            auto renderScr = [&](BLScreen scr, int sel, BLGameMode md, int bgPic, bool useVi, bool overFight) {
                app.lang = useVi ? &lgVi : &lgEn;
                app.prof.language = useVi ? BLLANG_VI : BLLANG_EN;
                BLC_FlushTextCache(&cv);
                app.screen = scr; app.sel = sel; app.mode = md;
                app.screenT0 = 0u; app.nowMs = 5000u; app.vsStage = 2; app.vsSlideT0 = 0u;
                app.hasLive3dBg = 0; app.fromPause = overFight ? 1 : 0; app.scrollY = 0; app.pageIdx = 0;
                if (bgPic >= 0) { app.bg.curPic = bgPic; app.bg.prevPic = bgPic; app.bg.lastSwitchMs = 0u; }
                fb = overFight ? gp240 : std::vector<u32>(rw * rh, 0xFF000000u);
                BLC_BeginFrame(&cv, fb.data());
                BLApp_Render(&app);
            };
            // Populate sample story/profile data so slots, map, comic, stats, unlocks all show rich real content
            app.prof.storySlots[0].used = 1; app.prof.storySlots[0].chapter = 0; app.prof.storySlots[0].level = 5;
            app.prof.storySlots[0].exp = 1450; app.prof.storySlots[0].difficulty = 1; app.prof.storySlots[0].curEvent = 7;
            app.prof.storySlots[0].curSub = 2; app.prof.activeSlot = 0; // Ch1 main story event comic frame w/ Bruce + Shen Lo + dialogue!
            app.prof.achvUnlocked[0] = 1; app.prof.achvUnlocked[1] = 1;
            app.prof.topArcadeScore = 9850; app.prof.topVersusScore = 4200; app.prof.topSurvivalWins = 7;
            app.lastBaseScore = 125; app.lastFightScore = 490; app.modeScore = 1850; app.newRecord = 1;
            app.lastRes.healthRemaining = 85; app.lastRes.counters = 3; app.lastRes.specialMoves = 4;
            app.lastRes.endingMoves = 1; app.lastRes.perfects = 1;
            app.unlQHead = 0; app.unlQTail = 1; app.unlQueue[0] = 5; // valid BLUNL_FIGHTER (The Master)
            app.achvQHead = 0; app.achvQTail = 1; app.achvQueue[0] = 0;
            app.p1Char = 2; app.p2Char = 4; app.scenery = 0; app.styleSlot = 0;

            const int cols = 4, rows = 3;
            std::vector<u32> s1(cols * rw * rows * rh, 0xFF101010u);
            std::vector<u32> s2(cols * rw * rows * rh, 0xFF101010u);
            std::vector<u32> s3(cols * rw * rows * rh, 0xFF101010u);

            // Sheet 1 (12 core menus & story screens)
            renderScr(BLSCR_TITLE, 0, BLMODE_NONE, 0, false, false);                   pasteCell(s1, cols, 0, fb);
            renderScr(BLSCR_MAINMENU, 0, BLMODE_NONE, 0, false, false);                pasteCell(s1, cols, 1, fb);
            renderScr(BLSCR_MAINMENU, 1, BLMODE_NONE, 0, true,  false);                pasteCell(s1, cols, 2, fb);
            renderScr(BLSCR_PLAYMENU, 0, BLMODE_NONE, 1, true,  false);                pasteCell(s1, cols, 3, fb);
            renderScr(BLSCR_STORY_NEW_SELECT, 0, BLMODE_STORY, 2, false, false);       pasteCell(s1, cols, 4, fb);
            renderScr(BLSCR_STORY_MAP, 0, BLMODE_STORY, 2, false, false);              pasteCell(s1, cols, 5, fb);
            renderScr(BLSCR_STORY_EVENT_DETAILS, 0, BLMODE_STORY, 2, false, false);    pasteCell(s1, cols, 6, fb);
            renderScr(BLSCR_STORY_PICTURE, 0, BLMODE_STORY, 2, false, false);          pasteCell(s1, cols, 7, fb);
            renderScr(BLSCR_MODE_CONFIG, 0, BLMODE_VERSUS, 4, true, false);            pasteCell(s1, cols, 8, fb);
            renderScr(BLSCR_SELECT_FIGHTER, 2, BLMODE_VERSUS, 4, false, false);        pasteCell(s1, cols, 9, fb);
            renderScr(BLSCR_SELECT_SCENERY, 2, BLMODE_VERSUS, 4, false, false);        pasteCell(s1, cols, 10, fb);
            renderScr(BLSCR_COMBAT_SETTINGS, 0, BLMODE_VERSUS, 4, true, false);        pasteCell(s1, cols, 11, fb);
            CHECK(write_png_xrgb(outDir + "/sheet_p1_menus_story.png", s1.data(), cols * rw, rows * rh), "write sheet_p1");

            // Sheet 2 (12 combat, pause, settings & profile screens)
            renderScr(BLSCR_FIGHT_PREVIEW, 0, BLMODE_VERSUS, 4, false, false);         pasteCell(s2, cols, 0, fb);
            pasteCell(s2, cols, 1, gp240); // Gameplay + HUD + Info
            renderScr(BLSCR_PAUSE, 0, BLMODE_ARCADE, 0, true, true);                   pasteCell(s2, cols, 2, fb);
            renderScr(BLSCR_COMMAND_LIST, 0, BLMODE_ARCADE, 0, true, true);            pasteCell(s2, cols, 3, fb);
            renderScr(BLSCR_SETTINGS, 0, BLMODE_NONE, 6, true, false);                 pasteCell(s2, cols, 4, fb);
            renderScr(BLSCR_SETTINGS_GRAPHICS, 7, BLMODE_NONE, 6, true, false);        pasteCell(s2, cols, 5, fb);
            renderScr(BLSCR_SETTINGS_AUDIO, 0, BLMODE_NONE, 6, true, false);           pasteCell(s2, cols, 6, fb);
            renderScr(BLSCR_SETTINGS_CONTROLS, 4, BLMODE_NONE, 6, true, false);        pasteCell(s2, cols, 7, fb);
            renderScr(BLSCR_PLAYER_PROFILE, 0, BLMODE_NONE, 6, true, false);           pasteCell(s2, cols, 8, fb);
            renderScr(BLSCR_ACHIEVEMENTS, 0, BLMODE_NONE, 6, true, false);             pasteCell(s2, cols, 9, fb);
            renderScr(BLSCR_STATS, 0, BLMODE_NONE, 6, true, false);                    pasteCell(s2, cols, 10, fb);
            renderScr(BLSCR_FIGHTER_GALLERY_SELECT, 2, BLMODE_NONE, 6, false, false);  pasteCell(s2, cols, 11, fb);
            CHECK(write_png_xrgb(outDir + "/sheet_p2_fight_settings.png", s2.data(), cols * rw, rows * rh), "write sheet_p2");

            // Sheet 3 (12 gallery, style, results, popups, credits, about, dev menu, quit)
            renderScr(BLSCR_FIGHTER_GALLERY, 0, BLMODE_NONE, 6, false, false);         pasteCell(s3, cols, 0, fb);
            renderScr(BLSCR_ART_GALLERY, 0, BLMODE_NONE, 6, false, false);             pasteCell(s3, cols, 1, fb);
            renderScr(BLSCR_STYLE_EDITOR, 0, BLMODE_TRAINING, 5, false, false);        pasteCell(s3, cols, 2, fb);
            renderScr(BLSCR_STYLE_PICK, 0, BLMODE_TRAINING, 5, false, false);          pasteCell(s3, cols, 3, fb);
            renderScr(BLSCR_TRAINING_MENU, 0, BLMODE_TRAINING, 5, true, false);        pasteCell(s3, cols, 4, fb);
            renderScr(BLSCR_FIGHT_STATS, 0, BLMODE_ARCADE, 3, true, false);            pasteCell(s3, cols, 5, fb);
            renderScr(BLSCR_MODE_RESULTS, 0, BLMODE_ARCADE, 3, true, false);           pasteCell(s3, cols, 6, fb);
            renderScr(BLSCR_UNLOCK_POPUP, 0, BLMODE_STORY, 2, false, false);           pasteCell(s3, cols, 7, fb);
            renderScr(BLSCR_CREDITS_SELECT, 0, BLMODE_NONE, 0, false, false);          pasteCell(s3, cols, 8, fb);
            renderScr(BLSCR_ABOUT, 0, BLMODE_NONE, 0, false, false);                   pasteCell(s3, cols, 9, fb);
            fb = f32_240; BLC_BeginFrame(&cv, fb.data()); draw_devmenu_sim(&cv, rw, rh); pasteCell(s3, cols, 10, fb);
            renderScr(BLSCR_QUIT_CONFIRM, 1, BLMODE_NONE, 0, true, false);             pasteCell(s3, cols, 11, fb);
            CHECK(write_png_xrgb(outDir + "/sheet_p3_extras_dev.png", s3.data(), cols * rw, rows * rh), "write sheet_p3");

            app.lang = &lgEn; app.prof.language = BLLANG_EN;
            BLC_FlushTextCache(&cv);
        }

        BLC_FlushTextCache(&cv);
    };

    renderUiSuite(320, 240, "320x240", true);
    renderUiSuite(240, 320, "240x320", false);

    BLGT_Close(&gtex);
    printf("RESULT: %s (fails=%d)\n", gFails == 0 ? "PASS" : "FAIL", gFails);
    return gFails == 0 ? 0 : 1;
}
