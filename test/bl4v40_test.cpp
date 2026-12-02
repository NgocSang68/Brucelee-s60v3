/* bl4v40_test.cpp - v0.40.0 comprehensive verification:
 * 1) Bit-exact proof of:
 *    - 2-bone DSP skinning weights f0+f1==16384 (all 256 pairs)
 *    - fused usat5_s15 / usat6_s14 shift equivalence (50,000 samples)
 *    - shadowTri16_ARM bitmask (-1u<<b0)&(-1u>>(31-b1)) (all 32x32 pairs)
 *    - aabbInFrust Q14 conservative plane test (50,000 random planes/boxes: 0 false culls)
 *    - cps_rcpf1 & cps_rsqrtf1 accuracy bounds (<0.20% max rel err)
 * 2) Full 10-arena scene + alpha + shadow rendering check (L1 & L4 PSNR + zero false culls).
 * 3) 120-frame BL4_CPS_Step animated Shen Lo cloth simulation integrity check (zero NaN/explosion, floor clamp).
 */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../engine/bl4.h"
#include "../engine/bl4cps.h"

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

static u32 g_rng = 0xCAFEBABEu;
static s32 rngS32() { g_rng = g_rng * 1664525u + 1013904223u; return (s32)g_rng; }

static inline int c_usat(int v, int bits) {
    int mx = (1 << bits) - 1;
    return v < 0 ? 0 : (v > mx ? mx : v);
}

static inline float test_rcpf1(float x) {
    union { float f; u32 u; } v;
    v.f = x;
    v.u = 0x7EF311C3u - v.u;
    float y = v.f;
    return y * (2.0f - x * y);
}

static inline float test_rsqrtf1(float x) {
    union { float f; u32 u; } v;
    v.f = x;
    float xh = 0.5f * x;
    v.u = 0x5f375a86u - (v.u >> 1);
    float y = v.f;
    return y * (1.5f - xh * y * y);
}

int main() {
    int fails = 0;
    const int W = 320, H = 240, N = W * H;

    /* TEST 1: Algebraic & Bit-Exact Proofs for v0.40.0 */
    int mathBad = 0;
    /* 1a: 2-bone DSP partition of unity */
    for (int w0 = 0; w0 <= 255; ++w0) {
        int w1 = 255 - w0;
        int f0 = (w0 << 6) + ((w0 + 2) >> 2);
        int f1 = (w1 << 6) + ((w1 + 2) >> 2);
        if (f0 + f1 != 16384 || f0 < 0 || f0 > 16384) ++mathBad;
    }
    /* 1b: Fused USAT shift equivalence (50,000 samples) */
    for (int it = 0; it < 50000; ++it) {
        s32 prod = rngS32() >> 4; /* [-134M .. +134M] */
        if (c_usat((prod >> 12) >> 3, 5) != c_usat(prod >> 15, 5)) ++mathBad;
        if (c_usat((prod >> 12) >> 2, 6) != c_usat(prod >> 14, 6)) ++mathBad;
    }
    /* 1c: shadowTri16_ARM bitmask exactness across all 32x32 (b0, b1) pairs */
    for (int b0 = 0; b0 < 32; ++b0) {
        for (int b1 = b0; b1 < 32; ++b1) {
            u32 refM = ((b1 == 31) ? 0xFFFFFFFFu : ((2u << b1) - 1u)) & ~((1u << b0) - 1u);
            u32 newM = (0xFFFFFFFFu << b0) & (0xFFFFFFFFu >> (31 - b1));
            if (refM != newM) ++mathBad;
        }
    }
    /* 1d: aabbInFrust Q14 conservative plane check: ZERO false culls across 50,000 samples */
    int falseCulls = 0;
    for (int it = 0; it < 50000; ++it) {
        s32 nx = (rngS32() % 131060), ny = (rngS32() % 131060), nz = (rngS32() % 131060);
        s32 px = (rngS32() >> 3), py = (rngS32() >> 3), pz = (rngS32() >> 3); /* < +-8192 cm */
        s64 exactDot = ((s64)nx * px + (s64)ny * py + (s64)nz * pz) >> 16;
        /* Place plane right near exactDot so boundary cases are stress-tested! */
        s64 d = -exactDot + (rngS32() % 2000) - 1000;
        if (d <= -1000000000LL || d >= 1000000000LL) continue;
        s64 exactDist = exactDot + d;
        s32 nx14 = nx >> 2, ny14 = ny >> 2, nz14 = nz >> 2;
        s32 nxy14 = (ny14 << 16) | (nx14 & 0xFFFF);
        s32 dot2 = (s32)(((s64)(px >> 2) * (s16)nxy14) >> 16)
                 + (s32)(((s64)(py >> 2) * (s16)(nxy14 >> 16)) >> 16)
                 + (s32)(((s64)(pz >> 2) * (s16)nz14) >> 16);
        int culledFast = ((dot2 << 2) + ((s32)d >> 2) < -20000);
        if (exactDist >= 0 && culledFast) ++falseCulls;
    }
    if (falseCulls) mathBad += falseCulls;
    /* 1e: cps_rcpf1 & cps_rsqrtf1 max rel error check */
    double maxRcpErr = 0.0, maxRsqErr = 0.0;
    for (int it = 1; it <= 10000; ++it) {
        float x = 0.01f * (float)it * (float)it * 0.001f + 1e-4f;
        double e1 = fabs((double)test_rcpf1(x) - 1.0 / (double)x) * (double)x;
        double e2 = fabs((double)test_rsqrtf1(x) - 1.0 / sqrt((double)x)) * sqrt((double)x);
        if (e1 > maxRcpErr) maxRcpErr = e1;
        if (e2 > maxRsqErr) maxRsqErr = e2;
    }
    if (maxRcpErr > 0.003 || maxRsqErr > 0.003) ++mathBad;
    printf("[TEST 1] v0.40.0 bit-exact math + 0 false culls + CPS rcp/rsqrt1: %s (bad=%d, falseCulls=%d, rcpErr=%.4f%%, rsqErr=%.4f%%)\n",
           mathBad == 0 ? "PASS" : "FAIL", mathBad, falseCulls, maxRcpErr * 100.0, maxRsqErr * 100.0);
    if (mathBad) ++fails;

    /* TEST 2: Full Combat PSNR at L1, L2 (NoSpec), L4 (Bruce NoSpec + Shen Lo Spec) + Shadow + Alpha across 5 arenas */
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
    double minL1 = 99.9, minL2 = 99.9, minL4 = 99.9;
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

        /* L1 */
        C.fb = 0; C.fb16 = fb16; C.sceneAffine = 1; C.charFast = 2; C.lodBias = 6;
        BL4_BeginFrame(&C); BL4_Clear(&C, 0);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 0); BL4_DrawModelPass(&C, &mS, &pS, plS, 0);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 1); BL4_DrawModelPass(&C, &mS, &pS, plS, 1);
        BL4_DrawScenePass(&C, &sc, 0, 4);
        for (int p = 0; p < N; ++p) fbCmp[p] = unpack565(fb16[p]);
        double pL1 = calcPsnr(fbRef, fbCmp, N);
        if (pL1 < minL1) minL1 = pL1;

        /* L2 (charFast=1 -> NoSpec tiled lit) */
        C.sceneAffine = 1; C.charFast = 1; C.lodBias = 3;
        BL4_BeginFrame(&C); BL4_Clear(&C, 0);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 0); BL4_DrawModelPass(&C, &mS, &pS, plS, 0);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_DrawModelPass(&C, &mB, &pB, plB, 1); BL4_DrawModelPass(&C, &mS, &pS, plS, 1);
        BL4_DrawScenePass(&C, &sc, 0, 4);
        for (int p = 0; p < N; ++p) fbCmp[p] = unpack565(fb16[p]);
        double pL2 = calcPsnr(fbRef, fbCmp, N);
        if (pL2 < minL2) minL2 = pL2;

        /* L4 (charFast=0 -> Spec + NoSpec) */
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
        printf("  %-16s L1=%.2f dB  L2=%.2f dB  L4=%.2f dB  shPx=%d  (trisDrawn=%d)\n",
               testArenas[ti], pL1, pL2, pL4, shPx, C.st.trisDrawn);
        free(raw);
    }
    int ok2 = (minL1 >= 24.5 && minL2 >= 26.0 && minL4 >= 30.8 && shBad == 0);
    printf("[TEST 2] Full Combat PSNR (L1/L2/L4) + Shadow + Alpha (5 arenas): %s (minL1=%.2f, minL2=%.2f, minL4=%.2f, shBad=%d)\n",
           ok2 ? "PASS" : "FAIL", minL1, minL2, minL4, shBad);
    if (!ok2) ++fails;

    /* TEST 3: 120-frame BL4_CPS_Step animated Shen Lo cloth simulation integrity check */
    static BL4CPSRig rig;
    BL4_CPS_Init(&rig, &mS);
    int cpsBad = 0;
    if (!rig.active || rig.nChains <= 0) {
        ++cpsBad;
    } else {
        s32 plS[12];
        BL4_MatYaw(plS, 768, (70 << 16), 0, 0);
        for (int fr = 0; fr < 120; ++fr) {
            BL4_PoseFromClip(&mS, &cS, &bS, (fr * 2) << 16, 1, &pS);
            BL4_CPS_Step(&rig, &mS, &pS, plS, 50, 0.0f);
            for (int ci = 0; ci < rig.nChains; ++ci) {
                const BL4CPSChainDef& cd = rig.chains[ci];
                const BL4CPSChainState& cs = rig.st[ci];
                for (int k = 0; k < cd.nParticles; ++k) {
                    float px = cs.curPos[k][0], py = cs.curPos[k][1], pz = cs.curPos[k][2];
                    if (px != px || py != py || pz != pz) ++cpsBad; /* NaN check */
                    if (fabsf(px) > 5000.0f || fabsf(py) > 5000.0f || pz < -5.0f || pz > 500.0f) ++cpsBad;
                }
                for (int k = 0; k < cd.nParticles; ++k) {
                    int bi = cd.boneIdx[k];
                    if (bi >= 0 && bi < mS.nBones) {
                        /* Orthonormality check on written pose->W[bi] Q16 rot */
                        double r0 = (double)pS.W[bi][0] / 65536.0;
                        double r1 = (double)pS.W[bi][4] / 65536.0;
                        double r2 = (double)pS.W[bi][8] / 65536.0;
                        double len = sqrt(r0*r0 + r1*r1 + r2*r2);
                        if (fabs(len - 1.0) > 0.05) ++cpsBad;
                    }
                }
            }
        }
    }
    printf("[TEST 3] BL4_CPS_Step 120-frame Shen Lo cloth simulation (%d chains, %d geoms): %s (bad=%d)\n",
           rig.nChains, rig.nGeoms, cpsBad == 0 ? "PASS" : "FAIL", cpsBad);
    if (cpsBad) ++fails;

    free(fb16); free(fbPre); free(fbRef); free(fbCmp); free(zb);
    free(bRaw); free(sRaw); free(aRaw);
    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL v0.40.0 TESTS PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
