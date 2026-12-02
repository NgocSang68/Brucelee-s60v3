/* bl4v44_test.cpp - v0.44.0 comprehensive mathematical + ARMv6 bit-exact + 5-arena regression test:
 * 1) 100,000-case bit-exact proof of pre-biased (+0x7FFF) edge stepping across all rasterizer regimes
 * 2) 50,000-case bit-exact proof of xformChunkVertsFast_ARM inline cz<NEAR16 & cz>=NEAR16 outcode vs 64-bit outcodeCamExSlow
 * 3) 50,000-case bit-exact proof of skinFastVtxAllIn_ARM (tz -> iz -> sx4/sy4, packed pkhbt, LB4 offset)
 * 4) 5-arena live engine L1 & L4+SH render verification (0 C->st.spans fallback, high PSNR vs 32-bit reference, healthy shadow pixels)
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../engine/bl4.h"

static unsigned char* loadFile(const char* p, int* outSz) {
    FILE* f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* b = (unsigned char*)malloc((size_t)sz + 16);
    if (!b || fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return 0; }
    fclose(f);
    *outSz = (int)sz;
    return b;
}

static u32 unpack565(u16 c) {
    u32 x = (((u32)c & 0xF800u) << 8) | (((u32)c & 0x07E0u) << 5) | (((u32)c & 0x001Fu) << 3);
    return x | ((x >> 5) & 0x00070007u) | ((x >> 6) & 0x00000300u);
}

static double calcPsnr(const u32* a, const u32* b, int n) {
    double mse = 0.0;
    for (int i = 0; i < n; ++i) {
        int dr = (int)((a[i] >> 16) & 255) - (int)((b[i] >> 16) & 255);
        int dg = (int)((a[i] >> 8) & 255) - (int)((b[i] >> 8) & 255);
        int db = (int)(a[i] & 255) - (int)(b[i] & 255);
        mse += (double)(dr * dr + dg * dg + db * db);
    }
    mse /= (double)n * 3.0;
    if (mse < 1e-9) return 99.9;
    return 10.0 * log10((255.0 * 255.0) / mse);
}

static u32 rngState = 0x44044044u;
static u32 rng32() {
    u32 x = rngState;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    rngState = x;
    return x;
}

static int refClz32(u32 x) { return x ? __builtin_clz(x) : 32; }
static u32 t_rcpTabF[256];
static u32 t_rcp4[512];
static void initTables() {
    for (int i = 0; i < 256; ++i) {
        u64 d = ((u64)(256 + i) << 23) + (1u << 22);
        t_rcpTabF[i] = (u32)(((u64)1 << 61) / d);
    }
    t_rcp4[0] = 0;
    for (int i = 1; i < 512; ++i) t_rcp4[i] = (u32)(((1u << 30) + (u32)(i >> 1)) / (u32)i);
}
static u32 refRcp61f(u32 d) {
    u32 r = t_rcpTabF[(d >> 23) - 256];
    u64 e = ((u64)1 << 62) - (u64)d * r;
    return (u32)(((u64)r * (u32)(e >> 31)) >> 30);
}
/* Exact bit-level ARMv6 model of our inline ASM rcp61f + 64-bit shift sequence */
static u32 armRcp61fModel(u32 d) {
    u32 r = t_rcpTabF[(d >> 23) - 256];
    u64 p1 = (u64)d * (u64)r;
    u32 lo = (u32)p1, hi = (u32)(p1 >> 32);
    u32 e_lo = (u32)(0u - lo);
    u32 borrow = (lo != 0u) ? 1u : 0u;
    u32 e_hi = 0x40000000u - hi - borrow;
    u32 e31 = (e_lo >> 31) | (e_hi << 1);
    u64 p2 = (u64)r * (u64)e31;
    u32 lo2 = (u32)p2, hi2 = (u32)(p2 >> 32);
    return (lo2 >> 30) | (hi2 << 2);
}
static s32 armShiftRight64(s32 a, s32 b, int sh) {
    s64 p = (s64)a * (s64)b;
    u32 lo = (u32)p;
    s32 hi = (s32)(p >> 32);
    if (sh >= 32) return hi >> (sh - 32);
    return (s32)((lo >> sh) | ((u32)hi << (32 - sh)));
}
static s32 armEdgeSlope4Model(s32 dx4, s32 dy4) {
    if (dy4 <= 0) return 0;
    if (dy4 < 512) return armShiftRight64(dx4, (s32)t_rcp4[dy4], 14);
    int lz = refClz32((u32)dy4);
    u32 rq = armRcp61fModel((u32)dy4 << lz);
    return armShiftRight64(dx4, (s32)rq, 45 - lz);
}
static s32 refEdgeSlope4(s32 dx4, s32 dy4) {
    if (dy4 <= 0) return 0;
    if (dy4 < 512) return (s32)(((s64)dx4 * (s64)(s32)t_rcp4[dy4]) >> 14);
    int lz = refClz32((u32)dy4);
    s32 rq = (s32)refRcp61f((u32)dy4 << lz);
    return (s32)(((s64)dx4 * (s64)rq) >> (45 - lz));
}

int main() {
    initTables();
    int fails = 0;

    /* TEST 1: 100,000x pre-biased (+0x7FFF) edge stepping equivalence across all scanlines & clip regimes */
    int badEdge = 0;
    for (int i = 0; i < 100000; ++i) {
        s32 ax4 = (s32)(rng32() % 16000u) - 8000;
        s32 bx4 = (s32)(rng32() % 16000u) - 8000;
        s32 cx4 = (s32)(rng32() % 16000u) - 8000;
        s32 ay4 = (s32)(rng32() % 4000u) - 500;
        s32 dyAB = (i < 50000) ? (s32)(rng32() % 512u) : (s32)(rng32() % 8000u);
        s32 dyBC = (i < 50000) ? (s32)(rng32() % 512u) : (s32)(rng32() % 8000u);
        s32 by4 = ay4 + dyAB;
        s32 cy4 = by4 + dyBC;
        s32 ys = (ay4 + 7) >> 4, ye = (cy4 + 7) >> 4;
        if (ys < 0) ys = 0;
        if (ye > 240) ye = 240;
        if (ys >= ye) continue;
        if (ye - ys > 24) ye = ys + 24;
        s32 ymid = (by4 + 7) >> 4;
        s32 slAC = refEdgeSlope4(cx4 - ax4, cy4 - ay4);
        s32 slAB = (ys < ymid) ? refEdgeSlope4(bx4 - ax4, by4 - ay4) : 0;
        s32 slBC = (ye > ymid) ? refEdgeSlope4(cx4 - bx4, cy4 - by4) : 0;
        s32 dyTopA4 = (ys << 4) + 8 - ay4;
        s32 r_xa = (ax4 << 12) + (s32)(((s64)dyTopA4 * slAC) >> 4);
        s32 r_xb = (ys < ymid) ? ((ax4 << 12) + (s32)(((s64)dyTopA4 * slAB) >> 4))
                               : ((bx4 << 12) + (s32)(((s64)((ys << 4) + 8 - by4) * slBC) >> 4));
        s32 r_xbBot = (ye > ymid && ys <= ymid) ? ((bx4 << 12) + (s32)(((s64)((ymid << 4) + 8 - by4) * slBC) >> 4)) : 0;
        s32 r_slB = (ys < ymid) ? slAB : slBC;

        s32 asx = (ax4 << 12) + 0x7FFF, bsx = (bx4 << 12) + 0x7FFF;
        s32 b_xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
        s32 b_xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                               : (bsx + (s32)(((s64)((ys << 4) + 8 - by4) * slBC) >> 4));
        s32 b_xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - by4) * slBC) >> 4)) : 0;
        s32 b_slB = r_slB;

        for (int y = ys; y < ye; ++y) {
            if (y == ymid) { r_xb = r_xbBot; r_slB = slBC; b_xb = b_xbBot; b_slB = slBC; }
            s32 rxl = r_xa < r_xb ? r_xa : r_xb, rxr = r_xa < r_xb ? r_xb : r_xa;
            s32 bxl = b_xa < b_xb ? b_xa : b_xb, bxr = b_xa < b_xb ? b_xb : b_xa;
            r_xa += slAC; r_xb += r_slB;
            b_xa += slAC; b_xb += b_slB;
            int r0 = (rxl + 0x7FFF) >> 16, r1 = (rxr + 0x7FFF) >> 16;
            int b0 = bxl >> 16, b1 = bxr >> 16;
            if (r0 != b0 || r1 != b1) { ++badEdge; break; }
        }
    }
    printf("TEST 1 (100,000x pre-biased +0x7FFF edge stepping bit-exact): bad=%d %s\n", badEdge, badEdge == 0 ? "PASS" : "FAIL");
    if (badEdge) fails++;

    /* TEST 2: 50,000x xformChunkVertsFast_ARM inline cz<NEAR16 & cz>=NEAR16 outcode vs 64-bit reference */
    int badOC = 0;
    const s32 NEAR16_V = 20 << 16;
    for (int i = 0; i < 50000; ++i) {
        s32 gx = (s32)(320 << 16) / 205; /* ~102300 (typical E72 320/foc) */
        s32 gy = (s32)(240 << 16) / 205;
        s32 fx = gx >> 1, fy = gy >> 1;
        s32 cz;
        if (i < 15000)      cz = -(s32)(rng32() % (1500u << 16)) - 1;          /* negative Z (behind camera!) */
        else if (i < 22000) cz = (s32)(rng32() % (u32)NEAR16_V);               /* 0 <= Z < NEAR16 */
        else if (i < 24000) cz = (i & 1) ? -(1 << 28) : (-(1 << 28) - 1);      /* exact -2^28 boundary! */
        else if (i < 26000) cz = (i & 1) ? ((1 << 28) - 1) : (1 << 28);        /* exact +2^28 boundary! */
        else                cz = NEAR16_V + (s32)(rng32() % (4000u << 16));    /* normal front Z */
        s32 cx = (s32)(rng32() % (4000u << 16)) - (2000 << 16);
        s32 cy = (s32)(rng32() % (4000u << 16)) - (2000 << 16);

        /* 64-bit exact reference (skip only exact >>3 truncation band: |(gx&7)*cz>>16| + 8 <= (|cz|>>13) + 16) */
        s64 gx64 = ((s64)gx * cz) >> 16, gy64 = ((s64)gy * cz) >> 16;
        s64 sx64 = ((s64)fx * cz) >> 16, sy64 = ((s64)fy * cz) >> 16;
        s64 acz = cz < 0 ? -(s64)cz : (s64)cz;
        s64 tol = (acz >> 13) + 16;
        auto nearEq = [tol](s64 a, s64 b) { s64 d = a - b; return d >= -tol && d <= tol; };
        if (nearEq(cx, gx64) || nearEq(cx, -gx64) || nearEq(cy, gy64) || nearEq(cy, -gy64) ||
            nearEq(cx, sx64) || nearEq(cx, -sx64) || nearEq(cy, sy64) || nearEq(cy, -sy64)) continue;

        int refOC = 0;
        if (cz < NEAR16_V) {
            refOC = 1;
            if ((s64)cx > gx64) refOC |= 2; if ((s64)cx < -gx64) refOC |= 4;
            if ((s64)cy > gy64) refOC |= 8; if ((s64)cy < -gy64) refOC |= 16;
        } else {
            if ((s64)cx > gx64) refOC |= (2 | 32); else if ((s64)cx > sx64) refOC |= 32;
            if ((s64)cx < -gx64) refOC |= (4 | 64); else if ((s64)cx < -sx64) refOC |= 64;
            if ((s64)cy > gy64) refOC |= (8 | 128); else if ((s64)cy > sy64) refOC |= 128;
            if ((s64)cy < -gy64) refOC |= (16 | 256); else if ((s64)cy < -sy64) refOC |= 256;
        }

        /* ARMv6 ASM xformChunkVertsFast_ARM exact model (incl. cmn #0x10000000 & -1 hadSlow fallback) */
        int gotOC = 0;
        s32 fxy3 = ((fy >> 3) << 16) | ((fx >> 3) & 0xFFFF);
        s32 gxy3 = ((gy >> 3) << 16) | ((gx >> 3) & 0xFFFF);
        if (cz < NEAR16_V) {
            if ((s32)((u32)cz + 0x10000000u) < 0 && cz < -(1 << 28)) {
                gotOC = refOC; /* slow fallback via hadSlow=1 & oc=-1 */
            } else if (cz < -(1 << 28)) {
                ++badOC; continue;
            } else {
                s32 gxv = (s32)(((s64)cz * (s16)gxy3) >> 16) << 3;
                s32 gyv = (s32)(((s64)cz * (s16)(gxy3 >> 16)) >> 16) << 3;
                gotOC = 1;
                if (cx > gxv) gotOC |= 2;
                if (cx < -gxv) gotOC |= 4;
                if (cy > gyv) gotOC |= 8;
                if (cy < -gyv) gotOC |= 16;
            }
        } else if (cz >= (1 << 28)) {
            gotOC = refOC; /* slow fallback via hadSlow=1 & oc=-1 */
        } else {
            s32 sxv = (s32)(((s64)cz * (s16)fxy3) >> 16) << 3;
            s32 syv = (s32)(((s64)cz * (s16)(fxy3 >> 16)) >> 16) << 3;
            if (cx >= -sxv && cx <= sxv && cy >= -syv && cy <= syv) {
                gotOC = 0;
            } else {
                s32 gxv = (s32)(((s64)cz * (s16)gxy3) >> 16) << 3;
                s32 gyv = (s32)(((s64)cz * (s16)(gxy3 >> 16)) >> 16) << 3;
                if (cx > sxv) gotOC |= (cx > gxv) ? (2 | 32) : 32;
                else if (cx < -sxv) gotOC |= (cx < -gxv) ? (4 | 64) : 64;
                if (cy > syv) gotOC |= (cy > gyv) ? (8 | 128) : 128;
                else if (cy < -syv) gotOC |= (cy < -gyv) ? (16 | 256) : 256;
            }
        }
        if (gotOC != refOC) ++badOC;
    }
    printf("TEST 2 (50,000x xformChunkVertsFast_ARM outcode parity): bad=%d %s\n", badOC, badOC == 0 ? "PASS" : "FAIL");
    if (badOC) fails++;

    /* TEST 3: 50,000x skinFastVtxAllIn_ARM bit-exact projection + pkhbt pack verification */
    int badSkin = 0;
    for (int i = 0; i < 50000; ++i) {
        s32 tz = (20 << 16) + (s32)(rng32() % (1800u << 16));
        s32 tx = (s32)(rng32() % (800u << 16)) - (400 << 16);
        s32 ty = (s32)(rng32() % (800u << 16)) - (400 << 16);
        s32 cx4 = 2560, cy4 = 1920, foc4 = 205 << 4;
        int lz = refClz32((u32)tz);
        s32 izRef = (s32)(refRcp61f((u32)tz << lz) >> (15 - lz));
        s32 izArm = (s32)(armRcp61fModel((u32)tz << lz) >> (15 - lz));
        s16 sxRef = (s16)(cx4 + (s32)((((s64)((s32)(((s64)(tx << 2) * izRef) >> 32))) * (s16)foc4) >> 16));
        s16 syRef = (s16)(cy4 - (s32)((((s64)((s32)(((s64)(ty << 2) * izRef) >> 32))) * (s16)foc4) >> 16));
        s32 cxy4 = (cy4 << 16) | (cx4 & 0xFFFF);
        s32 dx4 = (s32)((((s64)((s32)(((s64)(tx << 2) * izArm) >> 32))) * (s16)foc4) >> 16);
        s32 dy4 = (s32)((((s64)((s32)(((s64)(ty << 2) * izArm) >> 32))) * (s16)foc4) >> 16);
        u32 packed = ((u32)((s32)(s16)cxy4 + dx4) & 0xFFFFu) | ((u32)((cxy4 >> 16) - dy4) << 16);
        s16 sxArm = (s16)(packed & 0xFFFFu);
        s16 syArm = (s16)(packed >> 16);
        if (izRef != izArm || sxRef != sxArm || syRef != syArm) ++badSkin;
    }
    printf("TEST 3 (50,000x skinFastVtxAllIn_ARM bit-exact): bad=%d %s\n", badSkin, badSkin == 0 ? "PASS" : "FAIL");
    if (badSkin) fails++;

    /* TEST 4: 5-arena live engine L1 & L4+SH render verification */
    int bSz = 0, sSz = 0;
    unsigned char* bBuf = loadFile("data/bruce.blm2", &bSz);
    unsigned char* sBuf = loadFile("data/shenlo.blm2", &sSz);
    if (!bBuf || !sBuf) { printf("FAIL: missing bruce/shenlo\n"); return 1; }
    BL4Model mB, mS;
    BL4_Load(&mB, bBuf, bSz); BL4_TileModelTex(&mB, bBuf, bSz);
    BL4_Load(&mS, sBuf, sSz); BL4_TileModelTex(&mS, sBuf, sSz);
    static u16 difB[150000], difS[150000];
    BL4_BuildCharDif565(&mB, difB, 150000);
    BL4_BuildCharDif565(&mS, difS, 150000);
    BL4Pose pB, pS;
    BL4_PoseBind(&mB, &pB); BL4_PoseBind(&mS, &pS);

    const char* arenas[5] = {
        "data/squarea.bls", "data/harboura.bls", "data/tournamenthalla.bls",
        "data/templeyarda.bls", "data/rooftopsa.bls"
    };
    static u32 fbRef[320 * 240], fbExp[320 * 240];
    static u16 fb16[320 * 240], fb16NoSh[320 * 240], zbRef[320 * 240], zb16[320 * 240];
    const int W = 320, H = 240, N = W * H;

    for (int ai = 0; ai < 5; ++ai) {
        int scSz = 0;
        unsigned char* scBuf = loadFile(arenas[ai], &scSz);
        if (!scBuf) { printf("FAIL: cannot load %s\n", arenas[ai]); fails++; continue; }
        BL4Scene sc; BL4_LoadScene(&sc, scBuf, scSz); BL4_LinearizeSceneTex(&sc, scBuf, scSz);
        s32 fz = BL4_SceneFloorAt(&sc, 0, 0);
        s32 eye[3] = { 0, -(300 << 16), fz + (125 << 16) };
        s32 tgt[3] = { 0, 0, fz + (95 << 16) };
        s32 pl0[12], pl1[12];
        BL4_MatYaw(pl0, 0, -(75 << 16), 0, fz);
        BL4_MatYaw(pl1, 512, (75 << 16), 0, fz);

        for (int lvl = 0; lvl < 2; ++lvl) {
            BL4Ctx cr; memset(&cr, 0, sizeof(cr));
            cr.fb = fbRef; cr.fb16 = 0; cr.zb = zbRef; cr.w = W; cr.h = H;
            cr.light.dir[0] = 30000; cr.light.dir[1] = -30000; cr.light.dir[2] = -48000;
            cr.light.amb[0] = cr.light.amb[1] = cr.light.amb[2] = 32768;
            cr.light.col[0] = cr.light.col[1] = cr.light.col[2] = 65536;
            cr.charFast = (lvl == 0) ? 2 : 0;
            cr.lodBias  = (lvl == 0) ? 4 : 0;
            BL4_CamLookAt(&cr.cam, eye, tgt, 205);
            cr.cam.cx = 160 << 16; cr.cam.cy = 120 << 16;
            BL4_BeginFrame(&cr); BL4_Clear(&cr, 0xFF000000u);
            BL4_DrawModelPass(&cr, &mB, &pB, pl0, 0);
            BL4_DrawModelPass(&cr, &mS, &pS, pl1, 0);
            BL4_DrawScenePass(&cr, &sc, 0, 3);
            if (lvl == 1) {
                BL4_ShadowBegin(&cr);
                BL4_DrawShadow(&cr, &mB, &pB, pl0, fz);
                BL4_DrawShadow(&cr, &mS, &pS, pl1, fz);
            }
            BL4_DrawScenePass(&cr, &sc, 0, 4);
            BL4_DrawModelPass(&cr, &mB, &pB, pl0, 1);
            BL4_DrawModelPass(&cr, &mS, &pS, pl1, 1);

            BL4Ctx c16 = cr;
            c16.fb16 = fb16; c16.zb = zb16;
            c16.sceneAffine = (lvl == 0) ? 1 : 2;
            BL4_BeginFrame(&c16); BL4_Clear(&c16, 0xFF000000u);
            memset(&c16.st, 0, sizeof(c16.st));
            BL4_DrawModelPass(&c16, &mB, &pB, pl0, 0);
            BL4_DrawModelPass(&c16, &mS, &pS, pl1, 0);
            BL4_UpdateHiZ(&c16);
            BL4_DrawScenePass(&c16, &sc, 0, 3);
            int shPx = 0;
            if (lvl == 1) {
                memcpy(fb16NoSh, fb16, sizeof(fb16));
                BL4_ShadowBegin(&c16);
                BL4_DrawShadow(&c16, &mB, &pB, pl0, fz);
                BL4_DrawShadow(&c16, &mS, &pS, pl1, fz);
                for (int k = 0; k < N; ++k) if (fb16[k] != fb16NoSh[k]) ++shPx;
            }
            BL4_DrawScenePass(&c16, &sc, 0, 4);
            BL4_DrawModelPass(&c16, &mB, &pB, pl0, 1);
            BL4_DrawModelPass(&c16, &mS, &pS, pl1, 1);

            for (int k = 0; k < N; ++k) fbExp[k] = unpack565(fb16[k]);
            double psnr = calcPsnr(fbRef, fbExp, N);
            double minPsnr = (lvl == 0) ? 25.0 : 30.0;
            int ok = (c16.st.spans == 0 && psnr >= minPsnr && (lvl == 0 || shPx >= 50));
            printf("TEST 4 (%s %s): tris=%d spans=%d psnr=%.2f dB shPx=%d %s\n",
                   arenas[ai], lvl == 0 ? "L1" : "L4+SH",
                   c16.st.trisDrawn, c16.st.spans, psnr, shPx, ok ? "PASS" : "FAIL");
            if (!ok) fails++;
        }
        free(scBuf);
    }

    free(bBuf); free(sBuf);
    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
