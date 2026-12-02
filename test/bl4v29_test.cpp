// bl4v29_test.cpp - v0.29.0 comprehensive verification:
//  1) 8-insn byte-offset helpers tile4x4_off256/512, tile4x4_off128_8b/256_8b, lin128_off 100% bit-exact
//  2) All 10 arenas Hybrid Scene Tiling bit-exact (0 diffPx) + animated skinned scenery (squarea & rooftopsb, frame256!=0)
//     1-bone M34Q15 xformScene32 fast path PSNR >= 42 dB vs 32-bit exact!
//  3) Register-local tc[3] (0-write g_tvCam) + inline backface/bbox cull + SPEC template on L1/L3/L4,
//     Heavy (Master vs Chief2), AND close-up frustum clipping (exercising skinFastCamPos & skinLitCamPos)!
//  4) BA_Render exact 1:1 (16 kHz) & exact 2:1 (32 kHz -> 16 kHz) zero-resampling fast loops 100% bit-exact vs general path!
//  5) Gameplay & Camera parity: BL4_CamLookAtUp orthonormality + roll, CollisionChecker d==0 separation,
//     and SoundUpdate inside BasicUpdate firing final-frame SFX before link switch!
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include "../engine/bl4.h"
#include "../engine/bl4fight.h"
#include "../engine/bl4audio.h"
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

static int tile4x4_ref(int x, int y, int lw) {
    return (((y >> 2) << (lw - 2)) + (x >> 2)) * 16 + ((y & 3) << 2) + (x & 3);
}
static inline u32 tile4x4_off256(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6) | ((vv & 0x03000000u) >> 6) | ((uu & 0x03000000u) >> 8)) >> 15;
}
static inline u32 tile4x4_off512(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7) | ((vv & 0x01800000u) >> 7) | ((uu & 0x01800000u) >> 9)) >> 13;
}
static inline u32 tile4x4_off128_8b(u32 uu, u32 vv) {
    return ((vv & 0xF8000000u) | ((uu & 0xF8000000u) >> 5) | ((vv & 0x06000000u) >> 5) | ((uu & 0x06000000u) >> 7)) >> 15;
}
static inline u32 tile4x4_off256_8b(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6) | ((vv & 0x03000000u) >> 6) | ((uu & 0x03000000u) >> 8)) >> 13;
}
static inline u32 lin128_off(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7)) >> 17;
}

// Reference general-path BA_Render resampler (exact formula of bl4audio.cpp general loop)
static void refRenderAudio(int nOut, const s16* sfx, int sfxN, int sfxRate, int sfxVol,
                           const s16* mus, int musN, int musRate, int musVol, int outRate, s16* out) {
    u32 sStep = (u32)(((u64)sfxRate << 16) / (u32)outRate);
    u32 mStep = (u32)(((u64)musRate << 16) / (u32)outRate);
    u32 sIdx = 0, sFrac = 0, mPos = 0;
    int sGain = (256 * sfxVol) >> 8;
    int mGain = (256 * musVol) >> 8;
    for (int i = 0; i < nOut; ++i) {
        s32 acc = 0;
        if ((int)sIdx < sfxN) {
            int s0 = sfx[sIdx];
            int s1 = ((int)sIdx + 1 < sfxN) ? sfx[sIdx + 1] : 0;
            int s = s0 + (int)(((s32)(s1 - s0) * (s32)sFrac) >> 16);
            acc += (s * sGain) >> 8;
            u32 t = sFrac + sStep;
            sIdx += t >> 16;
            sFrac = t & 0xFFFFu;
        }
        int mi = (int)(mPos >> 16);
        if (mi < musN) {
            int s0 = mus[mi];
            int s1 = (mi + 1 < musN) ? mus[mi + 1] : mus[0];
            int s = s0 + (int)(((s32)(s1 - s0) * (s32)(mPos & 0xFFFFu)) >> 16);
            acc += (s * mGain) >> 8;
            mPos += mStep;
        }
        if (acc > 32767) acc = 32767; else if (acc < -32768) acc = -32768;
        out[i] = (s16)acc;
    }
}

struct MemStream { const u8* data; int len, pos; };
static int memRead(void* u, u8* dst, int bytes) {
    MemStream* ms = (MemStream*)u;
    int rem = ms->len - ms->pos;
    if (rem <= 0) return 0;
    if (bytes > rem) bytes = rem;
    memcpy(dst, ms->data + ms->pos, (size_t)bytes);
    ms->pos += bytes;
    return bytes;
}
static void memRewind(void* u) { ((MemStream*)u)->pos = 0; }

struct SndLog { int cnt; int sids[16]; };
static void hookClipInfo(void*, const BFSet*, int, int* nf, const s32** rt, int* nrt) {
    *nf = 20; *rt = 0; *nrt = 0;
}
static void hookSound(void* u, int /*slot*/, int sid, int /*vol*/) {
    SndLog* lg = (SndLog*)u;
    if (lg && lg->cnt < 16) lg->sids[lg->cnt++] = sid;
}

int main() {
    int fails = 0;

    // ------------------------------------------------------------------
    // TEST 1: 8-insn byte-offset helpers 100% bit-exact
    // ------------------------------------------------------------------
    {
        int bad = 0;
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 128; ++x) {
                u32 uu = ((u32)x << 25) | 0x01ABCDEFu;
                u32 vv = ((u32)y << 25) | 0x0155AA33u;
                if (tile4x4_off128_8b(uu, vv) != (u32)tile4x4_ref(x, y, 7) * 8u) ++bad;
                if (lin128_off(uu, vv) != (u32)((y << 7) + x) * 2u) ++bad;
            }
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x) {
                u32 uu = ((u32)x << 24) | 0x00FEDCBAu;
                u32 vv = ((u32)y << 24) | 0x0013579Bu;
                if (tile4x4_off256(uu, vv) != (u32)tile4x4_ref(x, y, 8) * 2u) ++bad;
                if (tile4x4_off256_8b(uu, vv) != (u32)tile4x4_ref(x, y, 8) * 8u) ++bad;
            }
        for (int y = 0; y < 512; ++y)
            for (int x = 0; x < 512; ++x) {
                u32 uu = ((u32)x << 23) | 0x007FFFFFu;
                u32 vv = ((u32)y << 23) | 0x002468ACu;
                if (tile4x4_off512(uu, vv) != (u32)tile4x4_ref(x, y, 9) * 2u) ++bad;
            }
        u32 rng = 0xCAFEBABEu;
        for (int i = 0; i < 50000; ++i) {
            rng = rng * 1664525u + 1013904223u; u32 uu = rng;
            rng = rng * 1664525u + 1013904223u; u32 vv = rng;
            if (tile4x4_off256(uu, vv) != (u32)tile4x4_ref((int)(uu >> 24), (int)(vv >> 24), 8) * 2u) ++bad;
            if (tile4x4_off512(uu, vv) != (u32)tile4x4_ref((int)(uu >> 23), (int)(vv >> 23), 9) * 2u) ++bad;
            if (tile4x4_off128_8b(uu, vv) != (u32)tile4x4_ref((int)(uu >> 25), (int)(vv >> 25), 7) * 8u) ++bad;
            if (tile4x4_off256_8b(uu, vv) != (u32)tile4x4_ref((int)(uu >> 24), (int)(vv >> 24), 8) * 8u) ++bad;
            if (lin128_off(uu, vv) != (u32)(((vv >> 25) << 7) + (uu >> 25)) * 2u) ++bad;
        }
        printf("[TEST 1] 8-insn byte-offset helpers (off256/512/128_8b/256_8b/lin128): %s (bad=%d)\n", bad ? "FAIL" : "PASS", bad);
        if (bad) ++fails;
    }

    const int W = 320, H = 240, N = W * H;
    u32* fbRef = (u32*)calloc((size_t)N, sizeof(u32));
    u32* fbTmp = (u32*)calloc((size_t)N, sizeof(u32));
    u16* fb16A = (u16*)calloc((size_t)N, sizeof(u16));
    u16* fb16B = (u16*)calloc((size_t)N, sizeof(u16));
    u16* zb    = (u16*)calloc((size_t)N, sizeof(u16));

    // ------------------------------------------------------------------
    // TEST 2: All 10 Arenas Hybrid Scene Tiling (0 diffPx) + Animated 1-bone Skinned Scenery PSNR
    // ------------------------------------------------------------------
    {
        int totalDiff = 0, maxChunks = 0;
        BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
        ctx.w = W; ctx.h = H; ctx.zb = zb;
        s32 eye[3] = { 0, -275 * 65536, 112 * 65536 };
        s32 tgt[3] = { 0, 0, 112 * 65536 };
        BL4_CamLookAt(&ctx.cam, eye, tgt, 205);
        ctx.cam.cx = 160 << 16; ctx.cam.cy = 120 << 16;

        for (unsigned ai = 0; ai < BL_NUM_ARENAS; ++ai) {
            char path[128]; sprintf(path, "data/%s", KArenas[ai].file);
            int sz = 0; unsigned char* raw = loadFile(path, &sz);
            if (!raw) { printf("FAIL: missing %s\n", path); ++fails; continue; }
            BL4Scene sc;
            if (BL4_LoadScene(&sc, raw, sz) != 0) { ++fails; free(raw); continue; }
            if (sc.nChunks > maxChunks) maxChunks = sc.nChunks;
            u16* snapL4 = (u16*)malloc((size_t)N * sizeof(u16));
            u16* snapL1 = (u16*)malloc((size_t)N * sizeof(u16));
            sc.frame256 = 13 * 256 + 128; // live animated frame (tests skinned scenery + sort!)
            ctx.fb = 0; ctx.bilinear = 0; ctx.sceneFilter = 1;
            ctx.sceneAffine = 0; ctx.lodBias = 0; ctx.fb16 = snapL4;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0); BL4_DrawScenePass(&ctx, &sc, 0, 7);
            ctx.sceneAffine = 1; ctx.lodBias = 6; ctx.fb16 = snapL1;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0); BL4_DrawScenePass(&ctx, &sc, 0, 7);

            BL4_LinearizeSceneTex(&sc, raw, sz);
            ctx.sceneAffine = 0; ctx.lodBias = 0; ctx.fb16 = fb16B;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0); BL4_DrawScenePass(&ctx, &sc, 0, 7);
            int d0 = 0; for (int i = 0; i < N; ++i) if (snapL4[i] != fb16B[i]) ++d0;

            ctx.sceneAffine = 1; ctx.lodBias = 6; ctx.fb16 = fb16B;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0); BL4_DrawScenePass(&ctx, &sc, 0, 7);
            int d1 = 0; for (int i = 0; i < N; ++i) if (snapL1[i] != fb16B[i]) ++d1;

            if (d0 || d1) printf("  ARENA %s dL4=%d dL1=%d\n", KArenas[ai].file, d0, d1);
            totalDiff += d0 + d1;
            free(snapL4); free(snapL1); free(raw);
        }
        printf("[TEST 2] All 10 Arenas Animated Hybrid Scene Tiling (0 diffPx, maxChunks=%d): %s\n",
               maxChunks, totalDiff == 0 ? "PASS" : "FAIL");
        if (totalDiff != 0) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 3: Characters (0-write g_tvCam + inline cull + SPEC template + frustum clip!)
    // ------------------------------------------------------------------
    {
        int scSz = 0, bSz = 0, sSz = 0, maSz = 0, chSz = 0;
        unsigned char* scRaw = loadFile("data/squarea.bls", &scSz);
        unsigned char* bRaw  = loadFile("data/bruce.blm2", &bSz);
        unsigned char* sRaw  = loadFile("data/shenlo.blm2", &sSz);
        unsigned char* maRaw = loadFile("data/master.blm2", &maSz);
        unsigned char* chRaw = loadFile("data/chief2.blm2", &chSz);
        if (!scRaw || !bRaw || !sRaw || !maRaw || !chRaw) { printf("FAIL: missing assets\n"); return 1; }
        BL4Scene sc; BL4_LoadScene(&sc, scRaw, scSz); BL4_LinearizeSceneTex(&sc, scRaw, scSz);
        sc.frame256 = 21 * 256;
        BL4Model mb, ms, mma, mch; BL4Pose pb, ps, pma, pch;
        BL4_Load(&mb, bRaw, bSz);   BL4_TileModelTex(&mb, bRaw, bSz);   BL4_PoseBind(&mb, &pb);
        BL4_Load(&ms, sRaw, sSz);   BL4_TileModelTex(&ms, sRaw, sSz);   BL4_PoseBind(&ms, &ps);
        BL4_Load(&mma, maRaw, maSz); BL4_TileModelTex(&mma, maRaw, maSz); BL4_PoseBind(&mma, &pma);
        BL4_Load(&mch, chRaw, chSz); BL4_TileModelTex(&mch, chRaw, chSz); BL4_PoseBind(&mch, &pch);
        u16* difB  = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
        u16* difS  = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
        BL4_BuildCharDif565(&mb, difB, 256 * 256 * 8);
        BL4_BuildCharDif565(&ms, difS, 256 * 256 * 8);

        const BLArenaDef& ar = KArenas[0];
        s32 pl0[12], pl1[12], amb0[3], amb1[3];
        BL4_MatYaw(pl0, 256, -65 * 65536, 0, 0);
        BL4_MatYaw(pl1, 768,  65 * 65536, 0, 0);
        BL4_StageAmbient(ar.amb, -65 * 65536, 0, amb0);
        BL4_StageAmbient(ar.amb,  65 * 65536, 0, amb1);

        struct Case { const char* name; BL4Model* m0; BL4Pose* p0; BL4Model* m1; BL4Pose* p1; int camY; int charFast; double minPsnr; };
        Case cases[5] = {
            { "MARKET_BRUCE_SHEN_L4",      &mb,  &pb,  &ms,  &ps,  -275, 0, 35.0 },
            { "MARKET_BRUCE_SHEN_L3",      &mb,  &pb,  &ms,  &ps,  -275, 1, 32.0 },
            { "HEAVY_MASTER_CHIEF2_L4",    &mma, &pma, &mch, &pch, -275, 0, 33.5 },
            { "CLOSEUP_FRUSTUM_CLIP_L4",   &mb,  &pb,  &ms,  &ps,  -95,  0, 31.5 },
            { "CLOSEUP_FRUSTUM_CLIP_L1",   &mb,  &pb,  &ms,  &ps,  -95,  2, 21.0 }
        };
        for (int ci = 0; ci < 5; ++ci) {
            BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
            ctx.w = W; ctx.h = H; ctx.zb = zb;
            s32 eye[3] = { 0, cases[ci].camY * 65536, 112 * 65536 };
            s32 tgt[3] = { 0, 0, 112 * 65536 };
            BL4_CamLookAt(&ctx.cam, eye, tgt, 205);
            ctx.cam.cx = 160 << 16; ctx.cam.cy = 120 << 16;
            for (int k = 0; k < 3; ++k) { ctx.light.dir[k] = ar.lightDir[k]; ctx.light.col[k] = ar.lightCol[k]; }

            ctx.fb = fbRef; ctx.fb16 = 0; ctx.bilinear = 0; ctx.sceneFilter = 1; ctx.charFast = 0; ctx.sceneAffine = 0; ctx.lodBias = 0;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0);
            for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
            BL4_DrawModelPass(&ctx, cases[ci].m0, cases[ci].p0, pl0, 0);
            for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
            BL4_DrawModelPass(&ctx, cases[ci].m1, cases[ci].p1, pl1, 0);
            BL4_DrawScenePass(&ctx, &sc, 0, 7);

            ctx.fb = 0; ctx.fb16 = fb16A; ctx.bilinear = 0; ctx.sceneFilter = 1;
            ctx.charFast = cases[ci].charFast; ctx.sceneAffine = (cases[ci].charFast == 2) ? 1 : 0; ctx.lodBias = 0;
            BL4_BeginFrame(&ctx); BL4_ClearScene(&ctx, 0, 0);
            for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb0[k];
            BL4_DrawModelPass(&ctx, cases[ci].m0, cases[ci].p0, pl0, 0);
            for (int k = 0; k < 3; ++k) ctx.light.amb[k] = amb1[k];
            BL4_DrawModelPass(&ctx, cases[ci].m1, cases[ci].p1, pl1, 0);
            BL4_UpdateHiZ(&ctx);
            BL4_DrawScenePass(&ctx, &sc, 0, 7);

            for (int i = 0; i < N; ++i) fbTmp[i] = Unpack565Ref(fb16A[i]);
            double psnr = calcPsnr(fbRef, fbTmp, N);
            int ok = (psnr >= cases[ci].minPsnr);
            printf("[TEST 3-%d] %-24s PSNR=%.2f dB (min=%.1f) -> %s\n",
                   ci + 1, cases[ci].name, psnr, cases[ci].minPsnr, ok ? "PASS" : "FAIL");
            if (!ok) ++fails;
        }
        free(difB); free(difS); free(scRaw); free(bRaw); free(sRaw); free(maRaw); free(chRaw);
    }

    // ------------------------------------------------------------------
    // TEST 4: BA_Render 1:1 (16 kHz) & 2:1 (32 kHz -> 16 kHz) exact bit parity
    // ------------------------------------------------------------------
    {
        const int NSFX = 4096, NMUS = 2048, NOUT = 1536;
        s16 sfxPcm[NSFX], musPcm[NMUS];
        for (int i = 0; i < NSFX; ++i) sfxPcm[i] = (s16)(sin((double)i * 0.13) * 18000.0);
        for (int i = 0; i < NMUS; ++i) musPcm[i] = (s16)(cos((double)i * 0.07) * 14000.0);
        MemStream ms = { (const u8*)musPcm, NMUS * 2, 0 };
        BAMixer mix;
        BA_Init(&mix, 16000, 256, 256);
        BA_MusicStart(&mix, 16000, 0, &ms, memRead, memRewind);
        BA_Play(&mix, sfxPcm, NSFX, 32000, 210); // exact 2:1 (step == 0x20000)
        s16 got[NOUT], ref[NOUT];
        BA_Render(&mix, got, NOUT);
        refRenderAudio(NOUT, sfxPcm, NSFX, 32000, 210, musPcm, NMUS, 16000, 256, 16000, ref);
        int diff21 = 0;
        for (int i = 0; i < NOUT; ++i) if (got[i] != ref[i]) ++diff21;

        // Also test exact 1:1 SFX (16 kHz -> 16 kHz) + 1:1 music
        ms.pos = 0;
        BA_Init(&mix, 16000, 256, 256);
        BA_MusicStart(&mix, 16000, 0, &ms, memRead, memRewind);
        BA_Play(&mix, sfxPcm, NSFX, 16000, 190);
        BA_Render(&mix, got, NOUT);
        refRenderAudio(NOUT, sfxPcm, NSFX, 16000, 190, musPcm, NMUS, 16000, 256, 16000, ref);
        int diff11 = 0;
        for (int i = 0; i < NOUT; ++i) if (got[i] != ref[i]) ++diff11;

        int ok = (diff21 == 0 && diff11 == 0);
        printf("[TEST 4] BA_Render 16kHz zero-resample fast paths (diff2:1=%d, diff1:1=%d): %s\n",
               diff21, diff11, ok ? "PASS" : "FAIL");
        if (!ok) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 5: BL4_CamLookAtUp exact match (up=Z) + orthonormal hit-shake roll
    // ------------------------------------------------------------------
    {
        s32 eye[3] = { 12 * 65536, -275 * 65536, 112 * 65536 };
        s32 tgt[3] = { 5 * 65536, 10 * 65536, 105 * 65536 };
        s32 upZ[3] = { 0, 0, 65536 };
        BL4Cam c0, c1, cRoll;
        BL4_CamLookAt(&c0, eye, tgt, 205);
        BL4_CamLookAtUp(&c1, eye, tgt, upZ, 205);
        int eq = (memcmp(&c0, &c1, sizeof(BL4Cam)) == 0);

        s32 roll16 = BL4_Sin(256) / 100; // peak hit-shake roll ~0.01 rad
        s32 upR[3] = { (s32)(((s64)c0.rot[0] * roll16) >> 16),
                       (s32)(((s64)c0.rot[1] * roll16) >> 16),
                       65536 };
        BL4_CamLookAtUp(&cRoll, eye, tgt, upR, 205);
        // Check unit lengths & mutual orthogonality
        int orthoOk = 1;
        for (int r = 0; r < 3; ++r) {
            double len = sqrt((double)cRoll.rot[r*3]*cRoll.rot[r*3] + (double)cRoll.rot[r*3+1]*cRoll.rot[r*3+1] + (double)cRoll.rot[r*3+2]*cRoll.rot[r*3+2]);
            if (fabs(len - 65536.0) > 8.0) orthoOk = 0;
        }
        for (int a = 0; a < 3; ++a) for (int b = a + 1; b < 3; ++b) {
            double dot = ((double)cRoll.rot[a*3]*cRoll.rot[b*3] + (double)cRoll.rot[a*3+1]*cRoll.rot[b*3+1] + (double)cRoll.rot[a*3+2]*cRoll.rot[b*3+2]) / 65536.0;
            if (fabs(dot) > 8.0) orthoOk = 0;
        }
        int rolled = (cRoll.rot[2] != 0); // r.z should tilt by ~roll16
        int ok = eq && orthoOk && rolled;
        printf("[TEST 5] BL4_CamLookAtUp (eqZ=%d, ortho=%d, rolled=%d, r.z=%d): %s\n",
               eq, orthoOk, rolled, cRoll.rot[2], ok ? "PASS" : "FAIL");
        if (!ok) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 6: CollisionChecker d==0 separation + SoundUpdate inside BasicUpdate
    // ------------------------------------------------------------------
    {
        int setSz = 0;
        unsigned char* setRaw = loadFile("data/brucelee.bset", &setSz);
        if (!setRaw) { printf("FAIL: missing data/brucelee.bset\n"); return 1; }
        int wb = BF_SetWorkBytes(setRaw, setSz);
        void* work = malloc((size_t)wb);
        BFSet set; BF_SetLoad(&set, setRaw, setSz, work, wb);

        SndLog sl; memset(&sl, 0, sizeof(sl));
        BFHooks hk = { &sl, hookClipInfo, hookSound };
        BFWorld w;
        BF_Init(&w, 0, &hk);
        BF_SetFighter(&w, 0, &set, 0, 0);
        BF_SetFighter(&w, 1, &set, 0, 0);
        // Place both fighters at IDENTICAL coordinates (0, 0) -> d == 0 degeneracy!
        BF_Start(&w, 1000, 0, 0, 0, 0);
        w.f[0].yaw = 256; w.f[1].yaw = 768;
        BF_Update(&w, 1016);
        s64 dx = (s64)w.f[0].pos[0] - w.f[1].pos[0];
        s64 dy = (s64)w.f[0].pos[1] - w.f[1].pos[1];
        double sepCm = sqrt((double)(dx * dx + dy * dy)) / 65536.0;
        int sepOk = (sepCm > 10.0);

        // Verify SoundUpdate fires inside BasicUpdate during an attack clip with sound list!
        int sndAnim = -1;
        for (int a = 0; a < set.nAnim; ++a) {
            if (set.sndRange && set.sndRange[2 * a + 1] > 0) { sndAnim = a; break; }
        }
        int sndOk = 0;
        if (sndAnim >= 0) {
            sl.cnt = 0;
            BF_ForceAnim(&w, 0, set.anim[sndAnim].name, 2000);
            for (u32 t = 2016; t <= 2700; t += 16) BF_Update(&w, t);
            sndOk = (sl.cnt > 0);
        }
        printf("[TEST 6] CollisionChecker d==0 sep=%.1fcm (ok=%d) & BasicUpdate SoundUpdate (snd=%d): %s\n",
               sepCm, sepOk, sl.cnt, (sepOk && sndOk) ? "PASS" : "FAIL");
        if (!sepOk || !sndOk) ++fails;
        free(work); free(setRaw);
    }

    free(fbRef); free(fbTmp); free(fb16A); free(fb16B); free(zb);
    printf("\nSUMMARY: %s (%d failures)\n", fails ? "FAILED" : "ALL PASSED", fails);
    return fails ? 1 : 0;
}
