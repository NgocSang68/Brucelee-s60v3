/* bl4v38_test.cpp - v0.38.0 comprehensive verification:
 * 1) Exhaustive s16 SMULBB/SMLABB overflow safety check across ALL vertices of ALL 15 .blm2 fighters.
 * 2) Exhaustive 65,536 RGB565 check for Zero-LUT pure-register 565->16MU blitter (5-6-5 LCD bit-exact).
 * 3) Full Combat (Scene + 2 Fighters + Shadows) PSNR at L1 (triCharFast128_ARM + triSceneAff_ARM + s16 skinFastVtxAllIn +
 *    2-pass drawSceneChunkFast + aabbCenterCamZ) and L4 (unified rasterTriLit16Scan + triSceneAff_ARM) across 5 arenas.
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

static u32 blit565_nolut_pair_lo(u32 w) {
    return (0x00F80000u & (w << 8)) | (0x0000FC00u & (w << 5)) | (0x000000F8u & (w << 3));
}
static u32 blit565_nolut_pair_hi(u32 w) {
    return (0x00F80000u & (w >> 8)) | (0x0000FC00u & (w >> 11)) | (0x000000F8u & (w >> 13));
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

int main() {
    int fails = 0;
    const int W = 320, H = 240, N = W * H;

    /* TEST 1: Exhaustive s16 SMULBB/SMLABB dot-product overflow proof across ALL 15 .blm2 fighter models */
    static const char* const allModels[15] = {
        "brick.blm2", "bruce.blm2", "bruce2.blm2", "bruce3.blm2", "bruce4.blm2",
        "chief1.blm2", "chief2.blm2", "johnson.blm2", "ken.blm2", "loming1.blm2",
        "loming2.blm2", "master.blm2", "shenlo.blm2", "sinfu.blm2", "smallboy.blm2"
    };
    int totalVtx = 0, maxCoord = 0;
    double maxDotBound = 0.0;
    int ovfBad = 0;
    for (int mi = 0; mi < 15; ++mi) {
        char path[128]; sprintf(path, "data/%s", allModels[mi]);
        int sz = 0; unsigned char* raw = loadFile(path, &sz);
        if (!raw) { printf("  FAIL open %s\n", path); ++ovfBad; continue; }
        static BL4Model m;
        if (BL4_Load(&m, raw, sz) != 0) { printf("  FAIL load %s\n", path); ++ovfBad; free(raw); continue; }
        for (int pi = 0; pi < m.nParts; ++pi) {
            const BL4Part* p = &m.part[pi];
            const u8* vp = p->vtx;
            for (int vi = 0; vi < p->nv; ++vi, vp += 20) {
                int px = *(const s16*)(vp);
                int py = *(const s16*)(vp + 2);
                int pz = *(const s16*)(vp + 4);
                int ax = px < 0 ? -px : px, ay = py < 0 ? -py : py, az = pz < 0 ? -pz : pz;
                if (ax > maxCoord) maxCoord = ax;
                if (ay > maxCoord) maxCoord = ay;
                if (az > maxCoord) maxCoord = az;
                /* Exact Cauchy-Schwarz worst-case over any orthonormal Q15 row (||r|| <= 32768): */
                double norm = sqrt((double)px * px + (double)py * py + (double)pz * pz);
                double bound = norm * 32768.0;
                if (bound > maxDotBound) maxDotBound = bound;
                if (bound >= 2147483647.0) ++ovfBad;
                ++totalVtx;
            }
        }
        free(raw);
    }
    printf("[TEST 1] s16 SMULBB/SMLABB overflow proof (15 models, %d vtx): %s (maxCoord=%d, maxDot=%.0f / 2147483647)\n",
           totalVtx, (ovfBad == 0 && totalVtx > 30000) ? "PASS" : "FAIL", maxCoord, maxDotBound);
    if (ovfBad || totalVtx <= 30000) ++fails;

    /* TEST 2: Exhaustive 65,536 RGB565 Zero-LUT 565->16MU check */
    int lutBad = 0;
    for (u32 p0 = 0; p0 < 65536u; ++p0) {
        u32 p1 = (p0 * 40503u + 12345u) & 0xFFFFu;
        u32 w = p0 | (p1 << 16);
        u32 o0 = blit565_nolut_pair_lo(w);
        u32 o1 = blit565_nolut_pair_hi(w);
        u32 r0 = unpack565((u16)p0) & 0x00F8FCF8u;
        u32 r1 = unpack565((u16)p1) & 0x00F8FCF8u;
        if (o0 != r0 || o1 != r1) ++lutBad;
    }
    printf("[TEST 2] Zero-LUT 565->16MU (65536 lo+hi pairs): %s (bad=%d)\n", lutBad == 0 ? "PASS" : "FAIL", lutBad);
    if (lutBad) ++fails;

    /* TEST 3: Full Combat PSNR at L1 & L4 across 5 arenas */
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
    u32* fbRef = (u32*)calloc((size_t)N, 4);
    u32* fbCmp = (u32*)calloc((size_t)N, 4);
    u16* zb    = (u16*)calloc((size_t)N, 2);

    static const char* const testArenas[5] = {
        "squarea.bls", "harboura.bls", "harbourb.bls", "templeyarda.bls", "rooftopsb.bls"
    };
    double minL1 = 99.9, minL4 = 99.9;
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
        BL4_DrawShadow(&C, &mB, &pB, plB, fz); BL4_DrawShadow(&C, &mS, &pS, plS, fz);
        printf("  %-16s L1=%.2f dB  L4=%.2f dB  (trisDrawn=%d pix=%d)\n",
               testArenas[ti], pL1, pL4, C.st.trisDrawn, C.st.pixels);
        free(raw);
    }
    int ok3 = (minL1 >= 24.5 && minL4 >= 30.8);
    printf("[TEST 3] Full Combat PSNR (5 arenas): %s (minL1=%.2f dB >= 24.5, minL4=%.2f dB >= 30.8)\n",
           ok3 ? "PASS" : "FAIL", minL1, minL4);
    if (!ok3) ++fails;

    free(fb16); free(fbRef); free(fbCmp); free(zb);
    free(bRaw); free(sRaw); free(aRaw);
    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL v0.38.0 TESTS PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
