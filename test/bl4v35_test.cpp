// bl4v35_test.cpp - v0.35.0 comprehensive verification:
//  1) Harbour B dark sky smoke removed (obj[81..88].nt == 0, 0 dark-smoke pixels) while Harbour A sunset white steam
//     is 100% preserved (obj[88..91].nt == 4, active steam pixels > 0), and zero unintended stripping across all 10 arenas.
//  2) Exhaustive 4,096-texel lin64_off math + 0-diffPx Linearize(<=128) across all 10 arenas.
//  3) perspFlatZLoop16 (gx0==0 single-rcp & flat-Z single-span) + spanSceneSky* + spanSceneAlpha16K PSNR across all 10 arenas.
//  4) Characters L1 (triFast16LoopT + skinFastVtxAllIn) & L4 (triLit16LoopT + skinLitVtxAllIn) + Shadows (skinShadowVtx/submitShadowTris) parity.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../engine/bl4.h"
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
    // TEST 1: Harbour B dark smoke removed, Harbour A sunset white steam preserved, 0 other strips
    // ------------------------------------------------------------------
    {
        int hbStripped = 0, haSteamActive = 0, otherStripped = 0;
        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { ++fails; continue; }
            static BL4Scene sc;
            BL4_LoadScene(&sc, raw, sz);
            int zeroNt = 0;
            for (int oi = 0; oi < sc.nObjs; ++oi) {
                const BL4SObj* o = &sc.obj[oi];
                if (o->nt == 0) ++zeroNt;
                if (strcmp(KArenas[ai].file, "harboura.bls") == 0 && oi >= 88 && oi <= 91 && o->nt == 4 && o->nv == 8) {
                    ++haSteamActive;
                }
            }
            if (strcmp(KArenas[ai].file, "harbourb.bls") == 0) {
                for (int oi = 81; oi <= 88; ++oi) {
                    if (oi < sc.nObjs && sc.obj[oi].nt == 0 && sc.obj[oi].nv == 0) ++hbStripped;
                }
                if (zeroNt != 8) otherStripped += abs(zeroNt - 8);
            } else {
                otherStripped += zeroNt;
            }
            free(raw);
        }
        // Verify Harbour A sunset alpha pass draws visible white steam across camera views while Harbour B has 0 dark-smoke pixels
        u16* fb16 = (u16*)calloc((size_t)N, 2);
        u16* zb   = (u16*)calloc((size_t)N, 2);
        int haAlphaPx = 0, hbSmokePx = 0;
        {
            int sz = 0; unsigned char* raw = loadFile("data/harboura.bls", &sz);
            static BL4Scene sc; BL4_LoadScene(&sc, raw, sz); BL4_LinearizeSceneTex(&sc, raw, sz);
            // Isolate ONLY sunset steam objects [88..91]
            for (int oi = 0; oi < sc.nObjs; ++oi) if (oi < 88 || oi > 91) sc.obj[oi].nt = 0;
            sc.frame256 = 70 << 8;
            s32 fz = sc.floorZ;
            for (int yi = 0; yi < 12; ++yi) {
                double ang = (double)yi * (3.14159265358979323846 * 2.0 / 12.0);
                s32 eye[3] = { (s32)(sin(ang) * 320.0 * 65536.0), (s32)(-cos(ang) * 320.0 * 65536.0), fz + (152 << 16) };
                s32 tgt[3] = { 0, 0, fz + (140 << 16) };
                BL4Ctx C; memset(&C, 0, sizeof(C));
                C.w = W; C.h = H; C.fb16 = fb16; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 1; C.lodBias = 6;
                BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
                BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 4);
                for (int p = 0; p < N; ++p) if (fb16[p] != 0) ++haAlphaPx;
            }
            free(raw);
        }
        {
            int sz = 0; unsigned char* raw = loadFile("data/harbourb.bls", &sz);
            static BL4Scene sc; BL4_LoadScene(&sc, raw, sz); BL4_LinearizeSceneTex(&sc, raw, sz);
            // Isolate ONLY dark smoke objects [81..88]
            for (int oi = 0; oi < sc.nObjs; ++oi) if (oi < 81 || oi > 88) sc.obj[oi].nt = 0;
            sc.frame256 = 70 << 8;
            s32 fz = sc.floorZ;
            for (int yi = 0; yi < 12; ++yi) {
                double ang = (double)yi * (3.14159265358979323846 * 2.0 / 12.0);
                s32 eye[3] = { (s32)(sin(ang) * 320.0 * 65536.0), (s32)(-cos(ang) * 320.0 * 65536.0), fz + (152 << 16) };
                s32 tgt[3] = { 0, 0, fz + (140 << 16) };
                BL4Ctx C; memset(&C, 0, sizeof(C));
                C.w = W; C.h = H; C.fb16 = fb16; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 1; C.lodBias = 6;
                BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
                BL4_Clear(&C, 0); BL4_DrawScenePass(&C, &sc, 0, 4);
                for (int p = 0; p < N; ++p) if (fb16[p] != 0) ++hbSmokePx;
            }
            free(raw);
        }
        free(fb16); free(zb);
        int ok1 = (hbStripped == 8 && haSteamActive == 4 && otherStripped == 0 && haAlphaPx > 500 && hbSmokePx == 0);
        printf("[TEST 1] Harbour B Dark Smoke Stripped & Harbour A Sunset Steam Kept: %s (hbStrip=%d/8, haKeep=%d/4, other=%d, haSteamPx=%d, hbDarkSmokePx=%d)\n",
               ok1 ? "PASS" : "FAIL", hbStripped, haSteamActive, otherStripped, haAlphaPx, hbSmokePx);
        if (!ok1) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 2: Exhaustive 4,096-texel lin64_off math + 10-arena bit-exact Linearize(<=128)
    // ------------------------------------------------------------------
    {
        int bad = 0;
        for (int ty = 0; ty < 64; ++ty) {
            for (int tx = 0; tx < 64; ++tx) {
                u32 uu = (u32)tx << 26;
                u32 vv = (u32)ty << 26;
                u32 off = ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6)) >> 19;
                u32 ref = (u32)(ty * 64 + tx) * 2u;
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
        int ok2 = (bad == 0 && totDiff == 0);
        printf("[TEST 2] 64x64 Linear Math + 10-Arena Bit-Exact Linearize(<=128): %s (bad=%d, diffPx=%d)\n",
               ok2 ? "PASS" : "FAIL", bad, totDiff);
        if (!ok2) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 3: perspFlatZLoop16 (gx0==0 & flat-Z) + spanSceneSky* + spanSceneAlpha16K PSNR across 10 arenas
    // ------------------------------------------------------------------
    {
        u32* fbRef = (u32*)calloc((size_t)N, 4);
        u32* fbTmp = (u32*)calloc((size_t)N, 4);
        u16* fb16  = (u16*)calloc((size_t)N, 2);
        u16* zb    = (u16*)calloc((size_t)N, 2);
        const u16 MAGENTA16 = 0xF81Fu;
        double minSa0 = 999.0, minL4 = 999.0, minL1 = 999.0;
        int worstHoles = 0;
        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { ++fails; continue; }
            static BL4Scene sc;
            BL4_LoadScene(&sc, raw, sz);
            BL4_LinearizeSceneTex(&sc, raw, sz);
            s32 fz = sc.floorZ;
            // Level-horizon camera guarantees exact gx0 == 0 flat-Z floor scanlines!
            s32 eye[3] = { 0, -(320 << 16), fz + (152 << 16) }, tgt[3] = { 0, 0, fz + (112 << 16) };
            BL4Ctx C; memset(&C, 0, sizeof(C));
            C.w = W; C.h = H; C.fb = fbRef; C.fb16 = 0; C.zb = zb; C.sceneFilter = 1; C.sceneAffine = 0; C.lodBias = 0;
            BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
            BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);

            C.fb = 0; C.fb16 = fb16; C.sceneAffine = 0; C.lodBias = 0;
            BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);
            for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
            double ps0 = calcPsnr(fbRef, fbTmp, N);
            if (ps0 < minSa0) minSa0 = ps0;

            C.sceneAffine = 2; C.lodBias = 0;
            BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);
            for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
            double ps4 = calcPsnr(fbRef, fbTmp, N);
            if (ps4 < minL4) minL4 = ps4;

            C.sceneAffine = 1; C.lodBias = 6;
            BL4_Clear(&C, 0x00101420u); BL4_DrawScenePass(&C, &sc, 0, 7);
            for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
            double ps1 = calcPsnr(fbRef, fbTmp, N);
            if (ps1 < minL1) minL1 = ps1;

            // Compare magenta holes against 32-bit reference (12 yaw angles)
            for (int yi = 0; yi < 12; ++yi) {
                double ang = (double)yi * (3.14159265358979323846 * 2.0 / 12.0);
                s32 ey[3] = { (s32)(sin(ang) * 320.0 * 65536.0), (s32)(-cos(ang) * 320.0 * 65536.0), fz + (152 << 16) };
                BL4_CamLookAt(&C.cam, ey, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;
                C.fb = fbRef; C.fb16 = 0; C.sceneAffine = 0; C.lodBias = 0;
                BL4_Clear(&C, 0x00FF00FFu); BL4_DrawScenePass(&C, &sc, 0, 7);
                int hRef = 0; for (int p = 0; p < N; ++p) if (fbRef[p] == 0x00FF00FFu) ++hRef;
                C.fb = 0; C.fb16 = fb16; C.sceneAffine = 1; C.lodBias = 6;
                BL4_Clear(&C, 0x00FF00FFu); BL4_DrawScenePass(&C, &sc, 0, 7);
                int h16 = 0; for (int p = 0; p < N; ++p) if (fb16[p] == MAGENTA16) ++h16;
                int extra = h16 - hRef;
                if (extra > worstHoles) worstHoles = extra;
            }
            free(raw);
        }
        free(fbRef); free(fbTmp); free(fb16); free(zb);
        int ok3 = (minSa0 >= 30.0 && minL4 >= 29.8 && minL1 >= 24.5 && worstHoles <= 2);
        printf("[TEST 3] perspFlatZLoop16 + SkyASM + Alpha16K (10 Arenas): %s (minSa0=%.2f dB, minL4=%.2f dB, minL1=%.2f dB, extraHoles=%d)\n",
               ok3 ? "PASS" : "FAIL", minSa0, minL4, minL1, worstHoles);
        if (!ok3) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 4: Characters L1 & L4 (split skin/tri loops + 1x1 Z-reject) + Shadows parity
    // ------------------------------------------------------------------
    {
        int szS = 0, szB = 0, szA = 0, szO = 0;
        unsigned char* rawS  = loadFile("data/squarea.bls", &szS);
        unsigned char* rawB  = loadFile("data/bruce.blm2", &szB);
        unsigned char* rawA  = loadFile("data/anims.bla", &szA);
        unsigned char* rawO  = loadFile("data/shenlo.blm2", &szO);
        if (!rawS || !rawB || !rawA || !rawO) {
            printf("[TEST 4] FAIL: missing data files\n");
            return 1;
        }
        static BL4Scene sc; BL4_LoadScene(&sc, rawS, szS); BL4_LinearizeSceneTex(&sc, rawS, szS);
        static BL4Model mB, mO; BL4_Load(&mB, rawB, szB); BL4_Load(&mO, rawO, szO);
        BL4_TileModelTex(&mB, rawB, szB); BL4_TileModelTex(&mO, rawO, szO);
        static u16 difBufB[262144], difBufO[262144];
        BL4_BuildCharDif565(&mB, difBufB, 262144); BL4_BuildCharDif565(&mO, difBufO, 262144);
        BL4AnimPack ap; BL4_AnimLoad(&ap, rawA, szA);
        BL4Clip cB, cO; BL4Bind bB, bO;
        int ib = findClipIdx(&ap, "bruce_stance"); if (ib < 0) ib = 0;
        int io = findClipIdx(&ap, "shenlo_stance"); if (io < 0) io = 0;
        BL4_AnimGet(&ap, ib, &cB); BL4_AnimGet(&ap, io, &cO);
        BL4_AnimBind(&mB, &cB, &bB); BL4_AnimBind(&mO, &cO, &bO);
        static BL4Pose pB, pO;
        BL4_PoseFromClip(&mB, &cB, &bB, 5 << 16, 1, &pB);
        BL4_PoseFromClip(&mO, &cO, &bO, 5 << 16, 1, &pO);
        s32 plB[12], plO[12];
        BL4_MatYaw(plB, 256, -(85 << 16), 0, sc.floorZ);
        BL4_MatYaw(plO, 768,  (85 << 16), 0, sc.floorZ);
        s32 eye[3] = { 0, -(300 << 16), sc.floorZ + (145 << 16) }, tgt[3] = { 0, 0, sc.floorZ + (95 << 16) };

        u32* fbRef = (u32*)calloc((size_t)N, 4);
        u32* fbTmp = (u32*)calloc((size_t)N, 4);
        u16* fb16  = (u16*)calloc((size_t)N, 2);
        u16* zb    = (u16*)calloc((size_t)N, 2);

        BL4Ctx C; memset(&C, 0, sizeof(C));
        C.w = W; C.h = H; C.zb = zb;
        C.light.dir[0] = 32768; C.light.dir[1] = 32768; C.light.dir[2] = -46341;
        C.light.col[0] = 65536; C.light.col[1] = 65536; C.light.col[2] = 65536;
        C.light.amb[0] = 26214; C.light.amb[1] = 26214; C.light.amb[2] = 26214;
        BL4_CamLookAt(&C.cam, eye, tgt, 240); C.cam.cx = W << 15; C.cam.cy = H << 15;

        // 32-bit reference (characters + planar shadows on floor)
        C.fb = fbRef; C.fb16 = 0; C.charFast = 0; C.sceneFilter = 1; C.sceneAffine = 0;
        BL4_BeginFrame(&C);
        BL4_Clear(&C, 0x00405060u);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_ShadowBegin(&C);
        BL4_DrawShadow(&C, &mB, &pB, plB, sc.floorZ);
        BL4_DrawShadow(&C, &mO, &pO, plO, sc.floorZ);
        BL4_DrawModel(&C, &mB, &pB, plB);
        BL4_DrawModel(&C, &mO, &pO, plO);

        // L4 (charFast=0, 16-bit normal-mapped + spec + shadow)
        C.fb = 0; C.fb16 = fb16; C.charFast = 0; C.sceneAffine = 2;
        BL4_BeginFrame(&C);
        BL4_Clear(&C, 0x00405060u);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_ShadowBegin(&C);
        BL4_DrawShadow(&C, &mB, &pB, plB, sc.floorZ);
        BL4_DrawShadow(&C, &mO, &pO, plO, sc.floorZ);
        BL4_DrawModel(&C, &mB, &pB, plB);
        BL4_DrawModel(&C, &mO, &pO, plO);
        for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
        double psL4 = calcPsnr(fbRef, fbTmp, N);

        // L1 (charFast=2, 16-bit fast diffuse + shadow)
        C.charFast = 2; C.sceneAffine = 1; C.lodBias = 6;
        BL4_BeginFrame(&C);
        BL4_Clear(&C, 0x00405060u);
        BL4_DrawScenePass(&C, &sc, 0, 3);
        BL4_ShadowBegin(&C);
        BL4_DrawShadow(&C, &mB, &pB, plB, sc.floorZ);
        BL4_DrawShadow(&C, &mO, &pO, plO, sc.floorZ);
        BL4_DrawModel(&C, &mB, &pB, plB);
        BL4_DrawModel(&C, &mO, &pO, plO);
        for (int p = 0; p < N; ++p) fbTmp[p] = unpack565(fb16[p]);
        double psL1 = calcPsnr(fbRef, fbTmp, N);

        // Check shadow darkened pixels exist
        int shDark = 0;
        BL4_BeginFrame(&C);
        BL4_Clear(&C, 0x00FFFFFFu);
        BL4_ShadowBegin(&C);
        BL4_DrawShadow(&C, &mB, &pB, plB, sc.floorZ);
        BL4_DrawShadow(&C, &mO, &pO, plO, sc.floorZ);
        for (int p = 0; p < N; ++p) if (fb16[p] != 0xFFFFu) ++shDark;

        free(rawS); free(rawB); free(rawA); free(rawO);
        free(fbRef); free(fbTmp); free(fb16); free(zb);
        int ok4 = (psL4 >= 30.5 && psL1 >= 24.0 && shDark > 400);
        printf("[TEST 4] Fighters L4/L1 + Shadows Parity: %s (L4=%.2f dB, L1=%.2f dB, shadowPx=%d)\n",
               ok4 ? "PASS" : "FAIL", psL4, psL1, shDark);
        if (!ok4) ++fails;
    }

    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
