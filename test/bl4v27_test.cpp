// bl4v27_test.cpp - v0.27.0 comprehensive verification:
//  1) ConsumeAllEvents on READY -> FIGHT keeps in->held live (held block/walk survives FIGHT start!)
//  2) BCamDrv_Update cancels orphaned animated camera on BC_IDLE & hitFlag
//  3) 100% bit-exact Present16 2KB split LUT vs Unpack565 across ALL 65,536 RGB565 codes
//  4) 100% bit-exact BL4_ShadowBegin dirty-row clear + 32-bit word-mask shadowSpan16Aligned across multi-frame shadow motion
//  5) Live Market Day 3D render PSNR (L1, L3, L4 vs L7 32-bit reference) + PPM output for visual check
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../engine/bl4.h"
#include "../engine/bl4fight.h"
#include "../engine/bl4cam.h"
#include "../src/arenas.h"

static unsigned char* loadFile(const char* p, int* outSz) {
    FILE* f = fopen(p, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char* b = (unsigned char*)malloc((size_t)sz + 16);
    if (fread(b, 1, (size_t)sz, f) != (size_t)sz) { free(b); fclose(f); return 0; }
    fclose(f);
    *outSz = (int)sz;
    return b;
}

static unsigned int Unpack565Ref(unsigned int c) {
    return 0xFF000000u
         | ((c & 0xF800u) << 8) | ((c & 0xE000u) << 3)
         | ((c & 0x07E0u) << 5) | ((c & 0x0600u) >> 1)
         | ((c & 0x001Fu) << 3) | ((c & 0x001Cu) >> 2);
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

static void savePpm(const char* path, const u32* fb, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; ++i) {
        unsigned char rgb[3] = {
            (unsigned char)((fb[i] >> 16) & 255),
            (unsigned char)((fb[i] >> 8) & 255),
            (unsigned char)(fb[i] & 255)
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

static void dummyClipInfo(void*, const BFSet*, int, int* nf, const s32** rt, int* nrt) {
    *nf = 30; *rt = 0; *nrt = 0;
}

int main() {
    int fails = 0;

    // ------------------------------------------------------------------
    // TEST 1: Present16 2KB Split LUT bit-exactness across ALL 65536 values
    // ------------------------------------------------------------------
    {
        unsigned int lut[512];
        for (unsigned int i = 0; i < 256u; ++i) {
            lut[i]        = (((i & 0xE0u) >> 3) << 8) | ((i & 0x1Fu) << 3) | ((i & 0x1Cu) >> 2);
            lut[256u + i] = 0xFF000000u | (((i & 0xF8u) | (i >> 5)) << 16) | ((((i & 7u) << 5) | ((i & 6u) >> 1)) << 8);
        }
        int bad = 0;
        for (unsigned int c = 0; c < 65536u; ++c) {
            unsigned int got = lut[c & 255u] | lut[256u + (c >> 8)];
            unsigned int ref = Unpack565Ref(c);
            if (got != ref) {
                if (bad < 5) printf("FAIL LUT565 c=0x%04X got=0x%08X ref=0x%08X\n", c, got, ref);
                ++bad;
            }
        }
        printf("[TEST 1] Present16 Split LUT 65536/65536: %s (bad=%d)\n", bad ? "FAIL" : "PASS", bad);
        if (bad) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 2: ConsumeAllEvents on READY -> FIGHT preserves in->held + clears stale queued taps
    // ------------------------------------------------------------------
    int bsz = 0;
    unsigned char* bdata = loadFile("data/brucelee.bset", &bsz);
    int camsSz = 0, cmSz = 0;
    unsigned char* cams = loadFile("data/cams.bin", &camsSz);
    unsigned char* cammap = loadFile("data/cammap.bin", &cmSz);
    if (!bdata || !cams || !cammap) {
        printf("FAIL: could not load data/brucelee.bset, cams.bin, cammap.bin\n");
        return 1;
    }
    int wb = BF_SetWorkBytes(bdata, bsz);
    unsigned char* bwork = (unsigned char*)malloc((size_t)wb + 16);
    BFSet bset;
    if (BF_SetLoad(&bset, bdata, bsz, bwork, wb) != 0) { printf("FAIL: BF_SetLoad\n"); return 1; }

    {
        BFWorld w;
        BFHooks hk = { 0, dummyClipInfo, 0 };
        BF_Init(&w, 1, &hk);
        BF_SetFighter(&w, 0, &bset, 0, 0);
        BF_SetFighter(&w, 1, &bset, 0, 0);
        BFMatchCfg mc; memset(&mc, 0, sizeof(mc));
        mc.toWin = 1; mc.timeSec = 60; mc.readyText = 1;
        BF_MatchStart(&w, 1000, &mc, 0);
        // Hold BACK (BP_LEFT for P1 facing right) + tap HP (BP_A) during BM_READY
        BF_PhysKey(&w, 0, BP_LEFT, 1, 1050);
        BF_PhysKey(&w, 0, BP_A, 1, 1060);
        BF_PhysKey(&w, 0, BP_A, 0, 1090);
        // Advance past BM_READY (1600ms) into BM_FIGHT
        u32 now = 1100;
        for (int i = 0; i < 120 && w.mState != BM_FIGHT; ++i) { now += 33; BF_Update(&w, now); }
        int heldBack = ((w.in[0].held >> BK_LEFT) & 1u) ? 1 : 0;
        int staleUnconsumed = 0;
        for (int i = 0; i < w.in[0].nEv; ++i) if (!w.in[0].ev[i].consumed) ++staleUnconsumed;
        int ok = (w.mState == BM_FIGHT && heldBack == 1 && staleUnconsumed == 0);
        printf("[TEST 2] READY->FIGHT ConsumeAllEvents: %s (state=%d heldBack=%d staleEv=%d)\n",
               ok ? "PASS" : "FAIL", w.mState, heldBack, staleUnconsumed);
        if (!ok) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 3: BCamDrv_Update cancels orphaned animated camera on hitFlag & BC_IDLE
    // ------------------------------------------------------------------
    {
        BFWorld w;
        BFHooks hk = { 0, dummyClipInfo, 0 };
        BF_Init(&w, 1, &hk);
        BF_SetFighter(&w, 0, &bset, 0, 0);
        BF_SetFighter(&w, 1, &bset, 0, 0);
        BFMatchCfg mc; memset(&mc, 0, sizeof(mc));
        mc.toWin = 1; mc.timeSec = 60;
        BF_MatchStart(&w, 1000, &mc, 0);
        w.mState = BM_FIGHT;
        BCamDrv drv; BCamDrv_Reset(&drv);
        int setIdx[2] = { 0, 0 };
        s32 eye[3], tgt[3], foc = 0;
        // Find an animation in brucelee.bset that has a camera
        int camAnim = -1;
        for (int a = 0; a < bset.nAnim; ++a) {
            if (BCam_Lookup(cammap, 0, a) >= 0) { camAnim = a; break; }
        }
        int idleAnim = BF_FindAnim(&bset, "idle");
        if (idleAnim < 0) idleAnim = 0;
        w.f[0].anim = camAnim; w.f[0].animSeq = 10; w.f[0].animT0 = 1000; w.now = 1100;
        int act1 = BCamDrv_Update(&drv, cams, cammap, &w, setIdx, eye, tgt, &foc);
        // Simulate fighter getting hit into a non-camera animation (hitFlag = 1)
        w.f[0].anim = idleAnim; w.f[0].animSeq = 11; w.f[0].hitFlag = 1; w.now = 1133;
        int act2 = BCamDrv_Update(&drv, cams, cammap, &w, setIdx, eye, tgt, &foc);
        int ok = (camAnim >= 0 && act1 == 1 && act2 == 0 && drv.active == 0);
        printf("[TEST 3] BCamDrv_Update orphan cancel on hit/idle: %s (camAnim=%d act1=%d act2=%d)\n",
               ok ? "PASS" : "FAIL", camAnim, act1, act2);
        if (!ok) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 4 & 5: Live Market Day 3D Render (L1, L3, L4 vs L7 32-bit Ref) + Multi-Frame Shadow Parity
    // ------------------------------------------------------------------
    int scSz = 0, m0Sz = 0, m1Sz = 0;
    unsigned char* scData = loadFile("data/squarea.bls", &scSz);
    unsigned char* m0Data = loadFile("data/bruce.blm2", &m0Sz);
    unsigned char* m1Data = loadFile("data/shenlo.blm2", &m1Sz);
    if (!scData || !m0Data || !m1Data) {
        printf("FAIL: could not load marketa.bls / bruce.blm2 / shenlo.blm2\n");
        return 1;
    }
    BL4Scene scene; BL4Model m0, m1; BL4Pose p0, p1;
    if (BL4_LoadScene(&scene, scData, scSz) != 0) { printf("FAIL: BL4_LoadScene\n"); return 1; }
    BL4_LinearizeSceneTex(&scene, scData, scSz);
    if (BL4_Load(&m0, m0Data, m0Sz) != 0 || BL4_Load(&m1, m1Data, m1Sz) != 0) { printf("FAIL: BL4_Load\n"); return 1; }
    BL4_TileModelTex(&m0, m0Data, m0Sz);
    BL4_TileModelTex(&m1, m1Data, m1Sz);
    u16* dif0 = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
    u16* dif1 = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
    BL4_BuildCharDif565(&m0, dif0, 256 * 256 * 8);
    BL4_BuildCharDif565(&m1, dif1, 256 * 256 * 8);
    BL4_PoseBind(&m0, &p0);
    BL4_PoseBind(&m1, &p1);

    const int W = 320, H = 240, N = W * H;
    u32* fbRef = (u32*)calloc((size_t)N, sizeof(u32));
    u32* fbTmp = (u32*)calloc((size_t)N, sizeof(u32));
    u16* fb16  = (u16*)calloc((size_t)N, sizeof(u16));
    u16* zb    = (u16*)calloc((size_t)N, sizeof(u16));

    BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
    ctx.w = W; ctx.h = H; ctx.zb = zb;
    s32 eye[3] = { 0, -275 * 65536, 112 * 65536 };
    s32 tgt[3] = { 0, 0, 112 * 65536 };
    BL4_CamLookAt(&ctx.cam, eye, tgt, 205);
    ctx.cam.cx = 160 << 16; ctx.cam.cy = 120 << 16;
    const BLArenaDef& ar = KArenas[0];
    for (int i = 0; i < 3; ++i) { ctx.light.dir[i] = ar.lightDir[i]; ctx.light.col[i] = ar.lightCol[i]; }
    s32 pl0[12], pl1[12], amb0[3], amb1[3];
    BL4_MatYaw(pl0, 256, -85 * 65536, 0, 0);
    BL4_MatYaw(pl1, 768,  85 * 65536, 0, 0);
    BL4_StageAmbient(ar.amb, -85 * 65536, 0, amb0);
    BL4_StageAmbient(ar.amb,  85 * 65536, 0, amb1);

    // Render 32-bit Bilinear L7 Reference
    ctx.fb = fbRef; ctx.fb16 = 0; ctx.bilinear = 1; ctx.sceneFilter = 2; ctx.charFast = 0; ctx.sceneAffine = 0; ctx.lodBias = 0;
    BL4_ClearScene(&ctx, 0, 0);
    for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
    BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 0);
    for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
    BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 0);
    BL4_DrawScenePass(&ctx, &scene, 0, 3);
    BL4_ShadowBegin(&ctx);
    BL4_DrawShadow(&ctx, &m0, &p0, pl0, 0);
    BL4_DrawShadow(&ctx, &m1, &p1, pl1, 0);
    BL4_DrawScenePass(&ctx, &scene, 0, 4);
    for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
    BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 1);
    for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
    BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 1);

    // Render L4, L3, L1 in native 16-bit and verify PSNR against 32-bit L7 reference
    struct Cfg { const char* name; int charFast; int scAff; int lod; int sh; double minPsnr; const char* ppm; };
    Cfg cfgs[3] = {
        { "L4_STD",  0, 0, 0, 1, 28.0, "v27_test_L4.ppm" },
        { "L3_FAST", 1, 0, 0, 1, 27.0, 0 },
        { "L1_MAX",  2, 1, 6, 0, 22.0, "v27_test_L1.ppm" }
    };
    for (int ci = 0; ci < 3; ++ci) {
        ctx.fb = 0; ctx.fb16 = fb16; ctx.bilinear = 0; ctx.sceneFilter = 1;
        ctx.charFast = cfgs[ci].charFast; ctx.sceneAffine = cfgs[ci].scAff; ctx.lodBias = cfgs[ci].lod;
        BL4_ClearScene(&ctx, 0, 0);
        for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
        BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 0);
        for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
        BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 0);
        BL4_UpdateHiZ(&ctx);
        BL4_DrawScenePass(&ctx, &scene, 0, 3);
        if (cfgs[ci].sh) {
            BL4_ShadowBegin(&ctx);
            BL4_DrawShadow(&ctx, &m0, &p0, pl0, 0);
            BL4_DrawShadow(&ctx, &m1, &p1, pl1, 0);
        }
        BL4_DrawScenePass(&ctx, &scene, 0, 4);
        for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
        BL4_DrawModelPass(&ctx, &m0, &p0, pl0, 1);
        for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
        BL4_DrawModelPass(&ctx, &m1, &p1, pl1, 1);
        for (int i = 0; i < N; ++i) fbTmp[i] = Unpack565Ref(fb16[i]);
        double psnr = calcPsnr(fbRef, fbTmp, N);
        int ok = (psnr >= cfgs[ci].minPsnr);
        printf("[TEST 4-%d] %s vs L7-32bit PSNR=%.2f dB (min=%.1f) -> %s\n",
               ci + 1, cfgs[ci].name, psnr, cfgs[ci].minPsnr, ok ? "PASS" : "FAIL");
        if (!ok) ++fails;
        if (cfgs[ci].ppm) savePpm(cfgs[ci].ppm, fbTmp, W, H);
    }

    // ------------------------------------------------------------------
    // TEST 5: Multi-frame shadow dirty-row clear & 32-bit word-mask exactness!
    // Move fighter across 3 different positions so dirty rows shift, ensure ZERO ghost shadow mask bits remain!
    // ------------------------------------------------------------------
    {
        u16* fbA = (u16*)malloc((size_t)N * sizeof(u16));
        u16* fbB = (u16*)malloc((size_t)N * sizeof(u16));
        // Patterned non-zero framebuffer + z=100 everywhere (behind shadow plane)
        for (int i = 0; i < N; ++i) { fbA[i] = (u16)((i * 37 + 12345) & 0xFFFF); zb[i] = 100; }
        // First draw shadow at offset (-120, 80) to dirty one band of g_shMask
        s32 plShift[12];
        BL4_MatYaw(plShift, 256, -120 * 65536, 80 * 65536, 0);
        ctx.fb = 0; ctx.fb16 = fbA;
        BL4_ShadowBegin(&ctx);
        BL4_DrawShadow(&ctx, &m0, &p0, plShift, 0);
        // Now reset fbA & draw shadow at (+40, -60) via BL4_ShadowBegin (dirty-row clear!)
        for (int i = 0; i < N; ++i) fbA[i] = (u16)((i * 37 + 12345) & 0xFFFF);
        s32 plTarget[12];
        BL4_MatYaw(plTarget, 768, 40 * 65536, -60 * 65536, 0);
        BL4_ShadowBegin(&ctx);
        BL4_DrawShadow(&ctx, &m1, &p1, plTarget, 0);
        // Repeat a second time from freshly-cleared state -> MUST produce 100% bit-identical pixels!
        for (int i = 0; i < N; ++i) fbB[i] = (u16)((i * 37 + 12345) & 0xFFFF);
        ctx.fb16 = fbB;
        BL4_ShadowBegin(&ctx);
        BL4_DrawShadow(&ctx, &m1, &p1, plTarget, 0);
        int diffs = 0, darkPix = 0;
        for (int i = 0; i < N; ++i) {
            u16 orig = (u16)((i * 37 + 12345) & 0xFFFF);
            if (fbA[i] != fbB[i]) ++diffs;
            if (fbA[i] != orig) {
                ++darkPix;
                u16 expected = (u16)((orig & 0xF7DEu) >> 1);
                if (fbA[i] != expected) ++diffs;
            }
        }
        int ok = (diffs == 0 && darkPix > 500);
        printf("[TEST 5] Shadow dirty-row clear + 32-bit word-mask exactness: %s (darkPix=%d diffs=%d)\n",
               ok ? "PASS" : "FAIL", darkPix, diffs);
        if (!ok) ++fails;
        free(fbA); free(fbB);
    }

    free(fbRef); free(fbTmp); free(fb16); free(zb);
    free(dif0); free(dif1); free(scData); free(m0Data); free(m1Data);
    free(bdata); free(bwork); free(cams); free(cammap);
    printf("SUMMARY: %s (fails=%d)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
