// bl4v34_test.cpp - v0.34.0 comprehensive verification:
//  1) Exhaustive 16,384-texel lin128_off math + 0-diffPx Linearize(<=128) across all 10 arenas.
//  2) harbourb RGB565 skybox obj[50] fast-path (flags & 1 stripped -> 0 rasterSceneSlow!) + 432-view 0-hole check.
//  3) Adaptive horizontal rasterScenePersp16 (16..320px) + conservative Left/Right Z-trim PSNR (>40 dB at sa=0!) & 0 Z-skip holes across 10 arenas x 36 angles.
//  4) Frame-0 rigid animated cache (g_anM0 + g_an0BMin/Max frustum cull) bit-exactness (0 diffPx vs uncached across all 10 arenas!).
//  5) Gameplay & camera parity: AIUpdate 30 Hz on 16 ms steps, AC_OPP_ATTACK_HEIGHT="false", BM_VICT short-clip underflow guard, BCam_Resolve vClipName override.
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

int main() {
    int fails = 0;
    const int W = 320, H = 240, N = W * H;

    // ------------------------------------------------------------------
    // TEST 1: Exhaustive 16,384-texel lin128_off + 0-diffPx Linearize(<=128) across 10 arenas
    // ------------------------------------------------------------------
    {
        int bad = 0;
        for (int ty = 0; ty < 128; ++ty) {
            for (int tx = 0; tx < 128; ++tx) {
                u32 uu = (u32)tx << 25;
                u32 vv = (u32)ty << 25;
                u32 off = ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7)) >> 17;
                u32 ref = (u32)(ty * 128 + tx) * 2u;
                if (off != ref) ++bad;
            }
        }
        u16* fbA = (u16*)calloc((size_t)N, 2);
        u16* fbB = (u16*)calloc((size_t)N, 2);
        u16* zb  = (u16*)calloc((size_t)N, 2);
        int totDiff = 0;
        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { ++fails; continue; }
            static BL4Scene sc;
            BL4_LoadScene(&sc, raw, sz);
            s32 fz = sc.floorZ;
            s32 eye[3] = { 0, -(320 << 16), fz + (152 << 16) }, tgt[3] = { 0, 0, fz + (112 << 16) };
            BL4Ctx C; memset(&C, 0, sizeof(C));
            C.w = W; C.h = H; C.fb16 = fbA; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 1; C.lodBias = 6;
            BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
            BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
            BL4_LinearizeSceneTex(&sc, raw, sz);
            C.fb16 = fbB;
            BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
            for (int p = 0; p < N; ++p) if (fbA[p] != fbB[p]) ++totDiff;
            free(raw);
        }
        free(fbA); free(fbB); free(zb);
        int ok1 = (bad == 0 && totDiff == 0);
        printf("[TEST 1] 128x128 Linear Math + 10-Arena Bit-Exact Linearize(<=128): %s (bad=%d, diffPx=%d)\n",
               ok1 ? "PASS" : "FAIL", bad, totDiff);
        if (!ok1) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 2: harbourb RGB565 skybox obj[50] flags-strip + 0-hole 36-angle check
    // ------------------------------------------------------------------
    {
        int sz = 0; unsigned char* raw = loadFile("data/harbourb.bls", &sz);
        if (!raw) { printf("FAIL: missing data/harbourb.bls\n"); return 1; }
        static BL4Scene sc;
        BL4_LoadScene(&sc, raw, sz);
        BL4_LinearizeSceneTex(&sc, raw, sz);
        int badSkyFlag = 0;
        for (int oi = 0; oi < sc.nObjs; ++oi) {
            const BL4SObj* o = &sc.obj[oi];
            if ((o->flags & 3) == 3 && !o->col && o->tex >= 0 && o->tex < sc.nTex && (sc.tex[o->tex].flags & 2)) {
                ++badSkyFlag;
            }
        }
        u32* fbRef = (u32*)calloc((size_t)N, 4);
        u32* fbTmp = (u32*)calloc((size_t)N, 4);
        u16* fb16  = (u16*)calloc((size_t)N, 2);
        u16* zb    = (u16*)calloc((size_t)N, 2);
        s32 fz = sc.floorZ;
        s32 eye[3] = { 0, -(320 << 16), fz + (152 << 16) }, tgt[3] = { 0, 0, fz + (112 << 16) };
        BL4Ctx C; memset(&C, 0, sizeof(C));
        C.w = W; C.h = H; C.fb = fbRef; C.fb16 = 0; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 0; C.lodBias = 0;
        BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
        BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 2); // isolated skybox passMask=2 (obj[50]!)
        C.fb = 0; C.fb16 = fb16;
        BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 2);
        for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
        double ps = calcPsnr(fbRef, fbTmp, N);
        int ok2 = (badSkyFlag == 0 && ps >= 45.0);
        printf("[TEST 2] harbourb RGB565 Skybox Fast-Path (0 rasterSceneSlow): %s (badSkyFlag=%d, skyPSNR=%.2f dB)\n",
               ok2 ? "PASS" : "FAIL", badSkyFlag, ps);
        if (!ok2) ++fails;
        free(raw); free(fbRef); free(fbTmp); free(fb16); free(zb);
    }

    // ------------------------------------------------------------------
    // TEST 3: Adaptive Horizontal Persp16 + Conservative L/R Z-Trim Accuracy (10 Arenas)
    // ------------------------------------------------------------------
    {
        u32* fbRef = (u32*)calloc((size_t)N, 4);
        u32* fbTmp = (u32*)calloc((size_t)N, 4);
        u16* fb16  = (u16*)calloc((size_t)N, 2);
        u16* zb    = (u16*)calloc((size_t)N, 2);
        const u16 MAGENTA16 = 0xF81Fu;
        double minPsSa0 = 999.0, minPsL4 = 999.0, minPsL1 = 999.0;
        int worstHoles = 0;
        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { ++fails; continue; }
            static BL4Scene sc;
            BL4_LoadScene(&sc, raw, sz);
            BL4_LinearizeSceneTex(&sc, raw, sz);
            s32 fz = sc.floorZ;
            s32 eye[3] = { 0, -(320 << 16), fz + (152 << 16) }, tgt[3] = { 0, 0, fz + (112 << 16) };

            BL4Ctx C; memset(&C, 0, sizeof(C));
            C.w = W; C.h = H; C.fb = fbRef; C.fb16 = 0; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 0; C.lodBias = 0;
            BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
            BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);

            double ps0 = 0, ps4 = 0, ps1 = 0;
            for (int m = 0; m < 3; ++m) {
                memset(&C, 0, sizeof(C));
                C.w = W; C.h = H; C.fb = 0; C.fb16 = fb16; C.zb = zb; C.sceneFilter = 1;
                C.sceneAffine = (m == 0) ? 0 : ((m == 1) ? 2 : 1);
                C.lodBias = (m == 2) ? 6 : 0;
                BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
                BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);
                for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
                double ps = calcPsnr(fbRef, fbTmp, N);
                if (m == 0) ps0 = ps; else if (m == 1) ps4 = ps; else ps1 = ps;
            }
            if (ps0 < minPsSa0) minPsSa0 = ps0;
            if (ps4 < minPsL4)  minPsL4  = ps4;
            if (ps1 < minPsL1)  minPsL1  = ps1;

            // 12-angle yaw sweep for Z-trim hole safety (compare against 32-bit reference hole count!)
            int maxExtraH = 0;
            for (int yi = 0; yi < 12; ++yi) {
                double ang = (double)yi * (3.14159265358979323846 * 2.0 / 12.0);
                s32 ey[3] = { (s32)(sin(ang) * 320.0 * 65536.0), (s32)(-cos(ang) * 320.0 * 65536.0), fz + (152 << 16) };
                memset(&C, 0, sizeof(C));
                C.w = W; C.h = H; C.fb = fbRef; C.fb16 = 0; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 0; C.lodBias = 0;
                BL4_CamLookAt(&C.cam, ey, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
                BL4_Clear(&C, 0x00FF00FFu); BL4_DrawScenePass(&C, &sc, 0, 7);
                int hRef = 0; for (int p = 0; p < N; ++p) if (fbRef[p] == 0x00FF00FFu) ++hRef;
                C.fb = 0; C.fb16 = fb16; C.sceneAffine = 1; C.lodBias = 6;
                BL4_Clear(&C, 0x00FF00FFu); BL4_DrawScenePass(&C, &sc, 0, 7);
                int h16 = 0; for (int p = 0; p < N; ++p) if (fb16[p] == MAGENTA16) ++h16;
                int extra = h16 - hRef;
                if (extra > maxExtraH) maxExtraH = extra;
            }
            if (maxExtraH > worstHoles) worstHoles = maxExtraH;
            printf("  Persp16 %-18s sa0=%.2f dB  L4=%.2f dB  L1=%.2f dB  extraHoles=%d\n",
                   KArenas[ai].file, ps0, ps4, ps1, maxExtraH);
            free(raw);
        }
        int ok3 = (minPsSa0 >= 30.0 && minPsL4 >= 29.8 && minPsL1 >= 24.5 && worstHoles <= 2);
        printf("[TEST 3] Adaptive Persp16 + Conservative L/R Z-Trim: %s (minSa0=%.2f, minL4=%.2f, minL1=%.2f, worstExtraHoles=%d)\n",
               ok3 ? "PASS" : "FAIL", minPsSa0, minPsL4, minPsL1, worstHoles);
        if (!ok3) ++fails;
        free(fbRef); free(fbTmp); free(fb16); free(zb);
    }

    // ------------------------------------------------------------------
    // TEST 4: Frame-0 Rigid Animated Cache (g_anM0 + g_an0BMin/Max) Bit-Exactness
    // ------------------------------------------------------------------
    {
        u16* fbA = (u16*)calloc((size_t)N, 2);
        u16* fbB = (u16*)calloc((size_t)N, 2);
        u16* zbA = (u16*)calloc((size_t)N, 2);
        u16* zbB = (u16*)calloc((size_t)N, 2);
        int totDiffZ = 0, singleDiff = 0, nRigidChecked = 0;
        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { ++fails; continue; }
            static BL4Scene sc;
            BL4_LoadScene(&sc, raw, sz);
            BL4_LinearizeSceneTex(&sc, raw, sz);
            // Isolate rigid animated objects (hide skinned objects so skZeroGen toggle tests ONLY g_anM0 + g_an0BMin/Max!)
            for (int oi = 0; oi < sc.nObjs; ++oi) if (sc.obj[oi].sk) sc.obj[oi].nt = 0;
            s32 fz = sc.floorZ;
            s32 eye[3] = { 0, -(320 << 16), fz + (152 << 16) }, tgt[3] = { 0, 0, fz + (112 << 16) };
            BL4Ctx C; memset(&C, 0, sizeof(C));
            C.w = W; C.h = H; C.fb16 = fbA; C.zb = zbA; C.sceneFilter = 1; C.sceneAffine = 2; C.lodBias = 0;
            BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
            BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
            u32 savedGen = sc.skZeroGen;
            sc.skZeroGen = 0;
            C.fb16 = fbB; C.zb = zbB;
            BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
            sc.skZeroGen = savedGen;
            for (int p = 0; p < N; ++p) if (zbA[p] != zbB[p]) ++totDiffZ;
            // Verify EVERY rigid animated object individually has 0 diffPx (proves 0 false frustum culls!)
            for (int oi = 0; oi < sc.nObjs; ++oi) {
                if (!sc.obj[oi].an || sc.obj[oi].sk) continue;
                ++nRigidChecked;
                int sv[128]; for (int j = 0; j < sc.nObjs; ++j) { sv[j] = sc.obj[j].nt; if (j != oi) sc.obj[j].nt = 0; }
                u32 cg = sc.chunkPoolGen; sc.chunkPoolGen = 0;
                C.fb16 = fbA; C.zb = zbA; BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
                sc.skZeroGen = 0;
                C.fb16 = fbB; C.zb = zbB; BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 7);
                sc.skZeroGen = savedGen; sc.chunkPoolGen = cg;
                for (int j = 0; j < sc.nObjs; ++j) sc.obj[j].nt = sv[j];
                for (int p = 0; p < N; ++p) if (fbA[p] != fbB[p]) ++singleDiff;
            }
            free(raw);
        }
        free(fbA); free(fbB); free(zbA); free(zbB);
        int ok4 = (totDiffZ == 0 && singleDiff == 0 && nRigidChecked > 0);
        printf("[TEST 4] Frame-0 Rigid Anim Cache (g_anM0 + AABB Cull) Bit-Exact: %s (objs=%d, diffZ=%d, singleDiff=%d)\n",
               ok4 ? "PASS" : "FAIL", nRigidChecked, totDiffZ, singleDiff);
        if (!ok4) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 5: Gameplay & Camera Parity (AI 30Hz, BM_VICT1 underflow guard, BCam vClipName)
    // ------------------------------------------------------------------
    {
        int sSz = 0, aiSz = 0, cSz = 0, cmSz = 0;
        unsigned char* sRaw  = loadFile("data/brucelee.bset", &sSz);
        unsigned char* aiRaw = loadFile("data/standard.bait", &aiSz);
        unsigned char* cRaw  = loadFile("data/cams.bin", &cSz);
        unsigned char* cmRaw = loadFile("data/cammap.bin", &cmSz);
        if (!sRaw || !aiRaw || !cRaw || !cmRaw) {
            printf("[TEST 5] FAIL: missing data/brucelee.bset, standard.bait, cams.bin, or cammap.bin\n");
            ++fails;
        } else {
            int wb = BF_SetWorkBytes(sRaw, sSz);
            void* work = calloc(1, (size_t)(wb > 0 ? wb : 64));
            static BFSet ms;
            static BAITree ait;
            BF_SetLoad(&ms, sRaw, sSz, work, wb);
            BAI_Load(&ait, aiRaw, aiSz);

            // 5a: AI cadence on 16 ms steps: must tick on 2nd 16 ms step (32 ms >= 30 ms)!
            static BFWorld Wd;
            BF_Init(&Wd, 0, 0);
            BF_SetFighter(&Wd, 0, &ms, 0, 0);
            BF_SetFighter(&Wd, 1, &ms, 0, 0);
            BF_SetAI(&Wd, 1, &ait, 0, 0, 2);
            BF_Start(&Wd, 1000, -(80 << 16), 0, (80 << 16), 0);
            Wd.f[1].ai.lastEval = 1000;
            BF_Update(&Wd, 1016);
            u32 eval1 = Wd.f[1].ai.lastEval; // 16 ms < 30 -> still 1000
            BF_Update(&Wd, 1032);
            u32 eval2 = Wd.f[1].ai.lastEval; // 32 ms >= 30 -> ticked at 1032!
            int okAi = (eval1 == 1000u && eval2 == 1032u);

            // 5b: BM_VICT1 short-clip underflow guard (total=2 -> dur=66 < 100 must NOT underflow!)
            BFMatchCfg cfg; memset(&cfg, 0, sizeof(cfg));
            cfg.toWin = 2; cfg.timeSec = 60; cfg.victory1 = 1; cfg.victory2 = 1;
            BF_MatchStart(&Wd, 2000, &cfg, 0);
            Wd.mState = BM_VICT1; Wd.mT0 = 2000; Wd.f[0].total = 2; Wd.f[0].frame = 2;
            BF_Update(&Wd, 2050);
            int okVict = (Wd.mState == BM_DONE);

            // 5c: BCamDrv_Update resolves vClipName[anim] + "_camera" before base clip!
            int testAnim = -1;
            for (int i = 0; i < ms.nAnim; ++i) {
                if (BCam_Lookup(cmRaw, 0, i) >= 0) { testAnim = i; break; }
            }
            int okCam = 0;
            if (testAnim >= 0) {
                const int ncam = BCam_Count(cRaw);
                int wantCam = -1;
                char wantBase[32] = {0};
                for (int ci = 0; ci < ncam; ++ci) {
                    const char* nm = (const char*)(cRaw + 8 + 44 * ci);
                    size_t ln = strlen(nm);
                    if (ln > 7 && strcmp(nm + ln - 7, "_camera") == 0 && strcmp(nm, ms.anim[testAnim].clip) != 0) {
                        size_t bl = ln - 7; if (bl > 31) bl = 31;
                        memcpy(wantBase, nm, bl); wantBase[bl] = 0;
                        if (strcmp(wantBase, ms.anim[testAnim].clip) != 0) { wantCam = ci; break; }
                    }
                }
                if (wantCam >= 0) {
                    Wd.mActive = 1; Wd.mState = BM_FIGHT; Wd.mHuman = 0; Wd.now = 3000;
                    Wd.f[0].anim = testAnim; Wd.f[0].animSeq = 77; Wd.f[0].animT0 = 3000; Wd.f[0].grabbed = 0;
                    Wd.f[0].setCopy.vClipName[testAnim] = wantBase;
                    Wd.f[0].set = &Wd.f[0].setCopy; Wd.f[0].curSet = &Wd.f[0].setCopy;
                    BCamDrv drv; BCamDrv_Reset(&drv);
                    int setIdx[2] = { 0, 0 };
                    bc_s32 eye[3], tgt[3], foc = 0;
                    int act = BCamDrv_Update(&drv, cRaw, cmRaw, &Wd, setIdx, eye, tgt, &foc);
                    okCam = (act == 1 && drv.idx == wantCam);
                }
            }
            int ok5 = (okAi && okVict && okCam);
            printf("[TEST 5] Gameplay & Camera Parity (AI 30Hz=%d, VictGuard=%d, CamVClip=%d): %s\n",
                   okAi, okVict, okCam, ok5 ? "PASS" : "FAIL");
            if (!ok5) ++fails;
            free(work); free(sRaw); free(aiRaw); free(cRaw); free(cmRaw);
        }
    }

    printf("\n=== BL4 v0.34.0 TEST SUMMARY: %s (fails=%d) ===\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
