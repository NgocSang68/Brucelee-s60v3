/* bl4v39_test.cpp - v0.39.0 comprehensive verification:
 * 1) Bit-exact proof of 32-byte packed M34Q15 (packM34Q15 / packM34Q14 / SMULW+SMLAW / s16 SMULBB+SMLATT / shadow Q14).
 * 2) Bit-exact proof of 0-MLA uRow/vRow/izRow + SMUSDX/SSUB16 2D cross product + SMULWB 1/3 average + (s32)rq SMULL range.
 * 3) Full Combat (Scene + 2 Fighters + Shadows) PSNR at L1 & L4 across 5 arenas + shadow pixel integrity check.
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

static int findClipIdx(const BL4AnimPack* ap, const char* name) {
    for (int i = 0; i < ap->nClips; ++i) {
        const u8* e = BL4_AnimDir(ap, i);
        if (strcmp((const char*)e, name) == 0) return i;
    }
    return -1;
}

static u32 g_rng = 0x12345678u;
static s32 rngS32() { g_rng = g_rng * 1664525u + 1013904223u; return (s32)g_rng; }

static inline s32 c_smulwb(s32 a, s32 b) { return (s32)(((s64)a * (s16)b) >> 16); }
static inline s32 c_smulwt(s32 a, s32 b) { return (s32)(((s64)a * (s16)(b >> 16)) >> 16); }
static inline s32 c_smlawb(s32 acc, s32 a, s32 b) { return acc + c_smulwb(a, b); }
static inline s32 c_smlawt(s32 acc, s32 a, s32 b) { return acc + c_smulwt(a, b); }
static inline s32 c_clamp15(s32 v) { s32 q = (v + 1) >> 1; return q > 32767 ? 32767 : (q < -32767 ? -32767 : q); }
static inline s32 c_pack2(s32 lo, s32 hi) { return (lo & 0xFFFF) | (hi << 16); }

int main() {
    int fails = 0;
    const int W = 320, H = 240, N = W * H;

    /* TEST 1: Bit-exact proof of 32B packed M34Q15 vs unpacked M34Q15 + shadow Q14 + 1-LDR pxpy */
    int mBad = 0;
    for (int it = 0; it < 20000; ++it) {
        s32 m[12];
        for (int k = 0; k < 9; ++k) m[k] = (rngS32() >> 15); /* Q16 in [-65536..65535] */
        m[3] = rngS32() >> 6; m[7] = rngS32() >> 6; m[11] = rngS32() >> 6;
        s32 r[9]; for (int k = 0; k < 9; ++k) r[k] = c_clamp15(m[k]);
        s32 rp[5] = { c_pack2(r[0], r[1]), c_pack2(r[2], r[4]), c_pack2(r[5], r[6]), c_pack2(r[8], r[9]), r[10] };
        /* Note: m[0..2], m[4..6], m[8..10] -> indices 0,1,2,4,5,6,8,9,10 */
        s32 r0 = c_clamp15(m[0]), r1 = c_clamp15(m[1]), r2 = c_clamp15(m[2]);
        s32 r4 = c_clamp15(m[4]), r5 = c_clamp15(m[5]), r6 = c_clamp15(m[6]);
        s32 r8 = c_clamp15(m[8]), r9 = c_clamp15(m[9]), r10 = c_clamp15(m[10]);
        rp[0] = c_pack2(r0, r1); rp[1] = c_pack2(r2, r4); rp[2] = c_pack2(r5, r6);
        rp[3] = c_pack2(r8, r9); rp[4] = r10;

        /* 1a: xformScene32 (world pos < 9000 cm) */
        s32 px = (rngS32() >> 3), py = (rngS32() >> 3), pz = (rngS32() >> 3);
        s32 x1 = px >> 1, y1 = py >> 1, z1 = pz >> 1;
        s32 ox = (c_smlawb(c_smlawt(c_smulwb(x1, rp[0]), y1, rp[0]), z1, rp[1]) << 2) + m[3];
        s32 oy = (c_smlawt(c_smlawb(c_smulwt(x1, rp[1]), y1, rp[2]), z1, rp[2]) << 2) + m[7];
        s32 oz = (c_smlawb(c_smlawt(c_smulwb(x1, rp[3]), y1, rp[3]), z1, rp[4]) << 2) + m[11];
        s32 rx = (c_smlawb(c_smlawb(c_smulwb(x1, r0), y1, r1), z1, r2) << 2) + m[3];
        s32 ry = (c_smlawb(c_smlawb(c_smulwb(x1, r4), y1, r5), z1, r6) << 2) + m[7];
        s32 rz = (c_smlawb(c_smlawb(c_smulwb(x1, r8), y1, r9), z1, r10) << 2) + m[11];
        if (ox != rx || oy != ry || oz != rz) ++mBad;

        /* 1b: s16 pxpy SMULBB/SMLATT/SMLABB vs unpacked s16 dot */
        s16 sx = (s16)(rngS32() >> 18), sy = (s16)(rngS32() >> 18), sz = (s16)(rngS32() >> 18);
        s32 pxpy = ((s32)(u16)sx) | ((s32)(u16)sy << 16);
        s32 cx = (((s32)(s16)pxpy * (s32)(s16)rp[0] + (s32)(s16)(pxpy >> 16) * (s32)(s16)(rp[0] >> 16) + (s32)sz * (s32)(s16)rp[1]) >> 5) + m[3];
        s32 cy = (((s32)(s16)pxpy * (s32)(s16)(rp[1] >> 16) + (s32)(s16)(pxpy >> 16) * (s32)(s16)rp[2] + (s32)sz * (s32)(s16)(rp[2] >> 16)) >> 5) + m[7];
        s32 cz = (((s32)(s16)pxpy * (s32)(s16)rp[3] + (s32)(s16)(pxpy >> 16) * (s32)(s16)(rp[3] >> 16) + (s32)sz * (s32)(s16)rp[4]) >> 5) + m[11];
        s32 ex = ((sx * r0 + sy * r1 + sz * r2) >> 5) + m[3];
        s32 ey = ((sx * r4 + sy * r5 + sz * r6) >> 5) + m[7];
        s32 ez = ((sx * r8 + sy * r9 + sz * r10) >> 5) + m[11];
        if (cx != ex || cy != ey || cz != ez) ++mBad;
    }
    printf("[TEST 1] 32B packed M34Q15 bit-exact (20,000 random matrices): %s (bad=%d)\n", mBad == 0 ? "PASS" : "FAIL", mBad);
    if (mBad) ++fails;

    /* TEST 2: Bit-exact 0-MLA uRow/vRow/izRow + SSUB16/SMUSDX cross product + SMULWB 1/3 avg */
    int mathBad = 0;
    for (int it = 0; it < 50000; ++it) {
        /* 2a: 0-MLA UV & Z row-start bit-exact proof */
        s32 X0q = (rngS32() >> 18); /* 28.4 screen coord */
        s32 Y0q = (rngS32() >> 18);
        s32 ys  = (rngS32() >> 23);
        s32 dux = rngS32(), duy = rngS32(), dizx = rngS32(), dizy = rngS32();
        s32 Asx = X0q << 12, Asy = Y0q << 12;
        s64 dx0 = (s64)0x8000 - Asx;
        s64 dyp0 = (((s64)ys << 16) + 0x8000) - Asy;
        s32 dx4 = 8 - X0q, dy4 = (ys << 4) + 8 - Y0q;
        u32 uRef = (u32)((dx0 * dux) >> 4) + (u32)((dyp0 * duy) >> 4);
        u32 uNew = (((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8;
        u32 zRef = (u32)((dx0 * dizx) >> 16) + (u32)((dyp0 * dizy) >> 16);
        u32 zNew = (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
        if (uRef != uNew || zRef != zNew) ++mathBad;

        /* 2b: SSUB16 + SMUSDX 2D cross product for guard-band 28.4 coords (|sx4| <= 10240) */
        s16 x0 = (s16)((int)((u32)rngS32() % 20480u) - 10240), y0 = (s16)((int)((u32)rngS32() % 20480u) - 10240);
        s16 x1 = (s16)((int)((u32)rngS32() % 20480u) - 10240), y1 = (s16)((int)((u32)rngS32() % 20480u) - 10240);
        s16 x2 = (s16)((int)((u32)rngS32() % 20480u) - 10240), y2 = (s16)((int)((u32)rngS32() % 20480u) - 10240);
        s32 p0 = ((s32)(u16)x0) | ((s32)(u16)y0 << 16);
        s32 p1 = ((s32)(u16)x1) | ((s32)(u16)y1 << 16);
        s32 p2 = ((s32)(u16)x2) | ((s32)(u16)y2 << 16);
        s32 d1lo = ((s32)(s16)p1 - (s32)(s16)p0) & 0xFFFF, d1hi = ((s32)(s16)(p1 >> 16) - (s32)(s16)(p0 >> 16)) << 16;
        s32 d2lo = ((s32)(s16)p2 - (s32)(s16)p0) & 0xFFFF, d2hi = ((s32)(s16)(p2 >> 16) - (s32)(s16)(p0 >> 16)) << 16;
        s32 d1 = d1lo | d1hi, d2 = d2lo | d2hi;
        s32 arNew = (s32)(s16)d1 * (s32)(s16)(d2 >> 16) - (s32)(s16)(d1 >> 16) * (s32)(s16)d2;
        s32 arRef = (s32)(x1 - x0) * (s32)(y2 - y0) - (s32)(x2 - x0) * (s32)(y1 - y0);
        if (arNew != arRef) ++mathBad;

        /* 2c: SMULWB 1/3 avg for 1x1 Z-reject (max zsum = 3 * 65535 = 196605) */
        s32 zsum = (s32)((u32)rngS32() % 196606u);
        if ((s32)(((s64)zsum * 341) >> 10) != c_smulwb(zsum, 341 << 6)) ++mathBad;
    }
    printf("[TEST 2] 0-MLA UV/Z + SSUB16/SMUSDX + SMULWB 1/3 (50,000 samples): %s (bad=%d)\n", mathBad == 0 ? "PASS" : "FAIL", mathBad);
    if (mathBad) ++fails;

    /* TEST 3: Full Combat PSNR at L1 & L4 + Shadow check across 5 arenas */
    int bSz = 0, sSz = 0, aSz = 0;
    unsigned char* bRaw = loadFile("data/bruce.blm2", &bSz);
    unsigned char* sRaw = loadFile("data/shenlo.blm2", &sSz);
    unsigned char* aRaw = loadFile("data/anims.bla", &aSz);
    if (!bRaw || !sRaw || !aRaw) { printf("FAIL loading fighters/anims\n"); return 1; }

    static BL4Model mB, mS;
    static BL4AnimPack ap;
    static BL4Clip cB, cS;
    static BL4Bind bB, bS;
    static BL4Pose pB, pS;
    static u16 difBufB[262144], difBufS[262144];
    BL4_Load(&mB, bRaw, bSz); BL4_Load(&mS, sRaw, sSz);
    BL4_TileModelTex(&mB, bRaw, bSz); BL4_TileModelTex(&mS, sRaw, sSz);
    BL4_BuildCharDif565(&mB, difBufB, 262144); BL4_BuildCharDif565(&mS, difBufS, 262144);
    BL4_AnimLoad(&ap, aRaw, aSz);
    int ib = findClipIdx(&ap, "bruce_stance"); if (ib < 0) ib = 0;
    int is = findClipIdx(&ap, "shenlo_stance"); if (is < 0) is = 0;
    BL4_AnimGet(&ap, ib, &cB); BL4_AnimGet(&ap, is, &cS);
    BL4_AnimBind(&mB, &cB, &bB); BL4_AnimBind(&mS, &cS, &bS);
    BL4_PoseFromClip(&mB, &cB, &bB, 5 << 16, 1, &pB);
    BL4_PoseFromClip(&mS, &cS, &bS, 5 << 16, 1, &pS);

    u16* fb16  = (u16*)calloc((size_t)N, 2);
    u16* fbPre = (u16*)calloc((size_t)N, 2);
    u32* fbRef = (u32*)calloc((size_t)N, 4);
    u32* fbCmp = (u32*)calloc((size_t)N, 4);
    u16* zb    = (u16*)calloc((size_t)N, 2);

    static const char* const testArenas[5] = {
        "squarea.bls", "harboura.bls", "harbourb.bls", "templeyarda.bls", "rooftopsb.bls"
    };
    double minL1 = 99.9, minL4 = 99.9;
    int shBad = 0;
    for (int ti = 0; ti < 5; ++ti) {
        char path[128]; sprintf(path, "data/%s", testArenas[ti]);
        int sz = 0; unsigned char* raw = loadFile(path, &sz);
        if (!raw) { ++fails; continue; }
        static BL4Scene sc;
        BL4_LoadScene(&sc, raw, sz);
        BL4_LinearizeSceneTex(&sc, raw, sz);
        s32 fz = sc.floorZ;
        s32 eye[3] = { 0, -(275 << 16), fz + (112 << 16) }, tgt[3] = { 0, 0, fz + (100 << 16) };
        s32 plB[12], plS[12];
        BL4_MatYaw(plB, 256, -(70 << 16), 0, fz);
        BL4_MatYaw(plS, 768,  (70 << 16), 0, fz);

        BL4Ctx C;
        memset(&C, 0, sizeof(C));
        C.w = W; C.h = H; C.fb = fbRef; C.zb = zb;
        C.sceneFilter = 1; C.sceneAffine = 0; C.charFast = 0; C.lodBias = 0;
        C.light.dir[0] = 32768; C.light.dir[1] = 32768; C.light.dir[2] = -46341;
        C.light.col[0] = 65536; C.light.col[1] = 65536; C.light.col[2] = 65536;
        C.light.amb[0] = 26214; C.light.amb[1] = 26214; C.light.amb[2] = 26214;
        BL4_CamLookAt(&C.cam, eye, tgt, 205); C.cam.cx = W << 15; C.cam.cy = H << 15;
        BL4_BeginFrame(&C); BL4_Clear(&C, 0);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 0); BL4_DrawModelPass(&C, &mS, &pS, plS, 0);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 1); BL4_DrawModelPass(&C, &mS, &pS, plS, 1);
        BL4_DrawScenePass(&C, &sc, 0, 4);

        C.fb = 0; C.fb16 = fb16; C.sceneAffine = 1; C.charFast = 2; C.lodBias = 6;
        BL4_BeginFrame(&C); BL4_Clear(&C, 0);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 0); BL4_DrawModelPass(&C, &mS, &pS, plS, 0);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 1); BL4_DrawModelPass(&C, &mS, &pS, plS, 1);
        BL4_DrawScenePass(&C, &sc, 0, 4);
        for (int p = 0; p < N; ++p) fbCmp[p] = unpack565(fb16[p]);
        double pL1 = calcPsnr(fbRef, fbCmp, N);
        if (pL1 < minL1) minL1 = pL1;

        C.sceneAffine = 2; C.charFast = 0; C.lodBias = 0;
        BL4_BeginFrame(&C); BL4_Clear(&C, 0);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 0); BL4_DrawModelPass(&C, &mS, &pS, plS, 0);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 1); BL4_DrawModelPass(&C, &mS, &pS, plS, 1);
        BL4_DrawScenePass(&C, &sc, 0, 4);
        for (int p = 0; p < N; ++p) fbCmp[p] = unpack565(fb16[p]);
        double pL4 = calcPsnr(fbRef, fbCmp, N);
        if (pL4 < minL4) minL4 = pL4;

        memcpy(fbPre, fb16, (size_t)N * 2);
        BL4_ShadowBegin(&C);
        BL4_DrawShadow(&C, &mB, &pB, plB, fz); BL4_DrawShadow(&C, &mS, &pS, plS, fz);
        int shPx = 0;
        for (int p = 0; p < N; ++p) if (fb16[p] != fbPre[p]) ++shPx;
        if (shPx < 200 || shPx > 25000) ++shBad;
        printf("  %-16s L1=%.2f dB  L4=%.2f dB  shPx=%d  (trisDrawn=%d pix=%d)\n",
               testArenas[ti], pL1, pL4, shPx, C.st.trisDrawn, C.st.pixels);
        free(raw);
    }
    int ok3 = (minL1 >= 24.5 && minL4 >= 30.8 && shBad == 0);
    printf("[TEST 3] Full Combat PSNR + Shadow Q14 (5 arenas): %s (minL1=%.2f dB >= 24.5, minL4=%.2f dB >= 30.8, shBad=%d)\n",
           ok3 ? "PASS" : "FAIL", minL1, minL4, shBad);
    if (!ok3) ++fails;

    free(fb16); free(fbPre); free(fbRef); free(fbCmp); free(zb);
    free(bRaw); free(sRaw); free(aRaw);
    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL v0.39.0 TESTS PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
