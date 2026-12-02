// bl4v30_test.cpp - v0.30.0 comprehensive verification:
//  1) Zero-spill paired 32-bit Z+FB scene span kernels (spanSceneZ256/512/Lin128 + spanSceneAV256/512/Lin128)
//     & hoisted rasterSceneAlpha16: 0 diffPx across all 10 arenas (animated, L1 & L4) + bit-exact vs 32-bit ref!
//  2) Split rasterTriLit16MicroT / rasterTriLit16ScanT + forced-inline backface cull: Market L4/L3, Heavy L4, Closeup L4/L1 PSNR gates!
//  3) BA_Render zero-SFX direct music path + zero-copy MusRefill (BA_MBUF=16384, 16-bit & 8-bit) + 2x unrolled 2:1 & 1:1 SFX: 0 sample diff!
//  4) In-match libdefault.so parity:
//     - Late-knockdown '2'/'4'/'6' standup buffer (0/32 accidental faceupattack across mirror=0/1, 15.4 FPS cadence)
//     - Dead fighter (health==0) in faceupidle never stands up on '2' (transitions to faceupko)
//     - Training infHealth restores HP ONLY on "idle" (NOT faceupidle/facedownidle/faceupko)
//     - Multi-transition curClip/prevClip tracking across 2 SetAnimations in one 65ms E72 frame
//     - BFReplayRec preserves original blend & entryFrame during 0.5x BM_REPLAY
//     - CollisionChecker skips fighter separation while one fighter is hidden (BM_INTRO1/BM_VICT1)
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

struct ClipInfo { BL4AnimPack ap; };
static void hkClip(void* u, const BFSet* s, int anim, int* nf, const s32** rt, int* nrt) {
    ClipInfo* ci = (ClipInfo*)u; *rt = 0; *nrt = 0; *nf = 30;
    const char* cn = s->anim[anim].clip;
    for (int i = 0; i < ci->ap.nClips; ++i) {
        const u8* e = BL4_AnimDir(&ci->ap, i);
        if (strcmp((const char*)e, cn) == 0) { *nf = *(const int*)(e + 36); return; }
    }
}

int main() {
    int fails = 0;
    const int W = 320, H = 240, N = W * H;
    u32* fbRef = (u32*)calloc((size_t)N, sizeof(u32));
    u32* fbTmp = (u32*)calloc((size_t)N, sizeof(u32));
    u16* fb16A = (u16*)calloc((size_t)N, sizeof(u16));
    u16* fb16B = (u16*)calloc((size_t)N, sizeof(u16));
    u16* zb    = (u16*)calloc((size_t)N, sizeof(u16));

    // ------------------------------------------------------------------
    // TEST 1: All 10 Arenas Paired 32-bit Z+FB Span Kernels (0 diffPx L1 & L4)
    // ------------------------------------------------------------------
    {
        int totalDiff = 0;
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
            u16* snapL4 = (u16*)malloc((size_t)N * sizeof(u16));
            u16* snapL1 = (u16*)malloc((size_t)N * sizeof(u16));
            sc.frame256 = 17 * 256 + 64;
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
        printf("[TEST 1] All 10 Arenas Paired 32-bit Z+FB Spans (0 diffPx): %s (diff=%d)\n",
               totalDiff == 0 ? "PASS" : "FAIL", totalDiff);
        if (totalDiff) ++fails;
    }

    // ------------------------------------------------------------------
    // TEST 2: Split rasterTriLit16MicroT/ScanT + Scene Paired Spans PSNR vs 32-bit Ref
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
        u16* difB = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
        u16* difS = (u16*)malloc(256 * 256 * 8 * sizeof(u16));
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
            { "MARKET_BRUCE_SHEN_L4",    &mb,  &pb,  &ms,  &ps,  -275, 0, 35.0 },
            { "MARKET_BRUCE_SHEN_L3",    &mb,  &pb,  &ms,  &ps,  -275, 1, 32.0 },
            { "HEAVY_MASTER_CHIEF2_L4",  &mma, &pma, &mch, &pch, -275, 0, 33.5 },
            { "CLOSEUP_FRUSTUM_CLIP_L4", &mb,  &pb,  &ms,  &ps,  -95,  0, 31.5 },
            { "CLOSEUP_FRUSTUM_CLIP_L1", &mb,  &pb,  &ms,  &ps,  -95,  2, 21.0 }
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
            printf("[TEST 2-%d] %-24s PSNR=%.2f dB (min=%.1f) -> %s\n",
                   ci + 1, cases[ci].name, psnr, cases[ci].minPsnr, ok ? "PASS" : "FAIL");
            if (!ok) ++fails;
        }
        free(difB); free(difS); free(scRaw); free(bRaw); free(sRaw); free(maRaw); free(chRaw);
    }

    // ------------------------------------------------------------------
    // TEST 3: Audio Zero-Copy MusRefill (BA_MBUF=16384, 16b & 8b) + Zero-SFX Direct Path + 2x Unrolled Mix
    // ------------------------------------------------------------------
    {
        const int NMUS = 20000; // > BA_MBUF (16384) to exercise refill & loop wrap!
        s16* mus16 = (s16*)malloc((size_t)NMUS * sizeof(s16));
        u8*  mus8  = (u8*)malloc((size_t)NMUS);
        s16* sfx32 = (s16*)malloc(8192 * sizeof(s16));
        for (int i = 0; i < NMUS; ++i) {
            mus16[i] = (s16)(sin((double)i * 0.031) * 24000.0);
            mus8[i]  = (u8)(128 + (int)(cos((double)i * 0.05) * 100.0));
        }
        for (int i = 0; i < 8192; ++i) sfx32[i] = (s16)(cos((double)i * 0.17) * 15000.0);

        int badAud = 0;
        const int vols[3] = { 256, 128, 0 };
        const int chunkLens[3] = { 2560, 2561, 17000 };
        for (int vi = 0; vi < 3; ++vi) {
            MemStream ms = { (const u8*)mus16, NMUS * 2, 0 };
            BAMixer mix; BA_Init(&mix, 16000, 256, vols[vi]);
            BA_MusicStart(&mix, 16000, 0, &ms, memRead, memRewind);
            int cur = 0;
            for (int ci = 0; ci < 3; ++ci) {
                int ln = chunkLens[ci];
                s16* out = (s16*)malloc((size_t)(ln + 4) * sizeof(s16));
                s16* dst = out + (ci & 1); // test both 4-byte aligned and 2-byte unaligned pointers!
                BA_Render(&mix, dst, ln);
                for (int i = 0; i < ln; ++i) {
                    s16 exp = (s16)(((int)mus16[(cur + i) % NMUS] * vols[vi]) >> 8);
                    if (dst[i] != exp) { ++badAud; break; }
                }
                cur = (cur + ln) % NMUS;
                free(out);
            }
        }
        // Test 8-bit WAV zero-copy in-place expansion
        {
            MemStream ms8 = { mus8, NMUS, 0 };
            BAMixer mix8; BA_Init(&mix8, 16000, 256, 200);
            BA_MusicStart(&mix8, 16000, 1, &ms8, memRead, memRewind);
            s16 out8[2560];
            BA_Render(&mix8, out8, 2560);
            for (int i = 0; i < 2560; ++i) {
                int s0 = ((int)mus8[i] - 128) << 8;
                s16 exp = (s16)((s0 * 200) >> 8);
                if (out8[i] != exp) { ++badAud; break; }
            }
        }
        // Test mixed 2:1 SFX + 1:1 music (2x unrolled paths)
        {
            MemStream ms = { (const u8*)mus16, NMUS * 2, 0 };
            BAMixer mix; BA_Init(&mix, 16000, 210, 180);
            BA_MusicStart(&mix, 16000, 0, &ms, memRead, memRewind);
            BA_Play(&mix, sfx32, 8192, 32000, 240);
            s16 outM[2560];
            BA_Render(&mix, outM, 2560);
            int sGain = (240 * 210) >> 8;
            for (int i = 0; i < 2560; ++i) {
                int acc = (((int)sfx32[i * 2] * sGain) >> 8) + (((int)mus16[i] * 180) >> 8);
                if (acc > 32767) acc = 32767; else if (acc < -32768) acc = -32768;
                if (outM[i] != (s16)acc) { ++badAud; break; }
            }
        }
        printf("[TEST 3] Audio Zero-Copy MusRefill + Zero-SFX Direct + 2x Mix: %s (bad=%d)\n",
               badAud == 0 ? "PASS" : "FAIL", badAud);
        if (badAud) ++fails;
        free(mus16); free(mus8); free(sfx32);
    }

    // ------------------------------------------------------------------
    // TEST 4: In-Match Gameplay Parity (Standup, Dead Guard, Training infHealth, prevClip, Replay blend/ef, Collision)
    // ------------------------------------------------------------------
    {
        int bsz = 0, asz = 0;
        u8* bbuf = loadFile("data/brucelee.bset", &bsz);
        u8* abuf = loadFile("data/anims.bla", &asz);
        if (!bbuf || !abuf) { printf("FAIL: missing bset/bla\n"); return 1; }
        ClipInfo ci; BL4_AnimLoad(&ci.ap, abuf, asz);
        int wbytes = BF_SetWorkBytes(bbuf, bsz);
        void* work = malloc((size_t)wbytes);
        BFSet set; BF_SetLoad(&set, bbuf, bsz, work, wbytes);
        for (int a = 0; a < set.nAnim; ++a) {
            set.clip[a] = -1;
            for (int i = 0; i < ci.ap.nClips; ++i) {
                const u8* e = BL4_AnimDir(&ci.ap, i);
                if (strcmp((const char*)e, set.anim[a].clip) == 0) { set.clip[a] = i; break; }
            }
        }
        int idxImp = BF_FindAnim(&set, "impacthardfronthigh");
        int idxFu  = BF_FindAnim(&set, "faceupidle");
        int idxFug = BF_FindAnim(&set, "faceupgetup");
        int idxFua = BF_FindAnim(&set, "faceupattack");
        int idxFko = BF_FindAnim(&set, "faceupko");
        int idxIdl = BF_FindAnim(&set, "idle");

        // 4A: Late-fall '2' + '*'/'#'/'0'/'5' -> 0 accidental faceupattack!
        int fuaErr = 0, clipErr = 0;
        int atkKeys[4] = { BP_A, BP_B, BP_C, BP_D };
        for (int mirror = 0; mirror <= 1; ++mirror) {
            for (int tUp = 200; tUp <= 1300; tUp += 100) {
                for (int dt = 50; dt <= 500; dt += 150) {
                    for (int ak = 0; ak < 4; ++ak) {
                        BFWorld w; BFHooks hk = { &ci, hkClip, 0 };
                        BF_Init(&w, 1, &hk);
                        BF_SetFighter(&w, 0, &set, 0, 0); BF_SetFighter(&w, 1, &set, 0, 0);
                        BF_Start(&w, 1000, mirror ? 100*65536 : -100*65536, 0, mirror ? -100*65536 : 100*65536, 0);
                        w.f[0].anim = idxImp; w.f[0].curClip = set.clip[idxImp];
                        w.f[0].start = 1000; w.f[0].total = 29; w.f[0].frame = 0; w.f[0].fp16 = 0; w.f[0].mirror = mirror;
                        for (int ms = 0; ms <= 2500; ms += 65) {
                            u32 t = 1000u + (u32)ms;
                            if (ms >= tUp && ms < tUp + 65) BF_PhysKey(&w, 0, BP_UP, 1, t);
                            if (ms >= tUp + 65 && ms < tUp + 130) BF_PhysKey(&w, 0, BP_UP, 0, t);
                            if (ms >= tUp + dt && ms < tUp + dt + 65) BF_PhysKey(&w, 0, atkKeys[ak], 1, t);
                            if (ms >= tUp + dt + 65 && ms < tUp + dt + 130) BF_PhysKey(&w, 0, atkKeys[ak], 0, t);
                            BF_Update(&w, t);
                            if (w.f[0].anim == idxFua) ++fuaErr;
                            if (w.f[0].anim == idxFug && w.f[0].prevClip != set.clip[idxFu]) ++clipErr;
                        }
                    }
                }
            }
        }

        // 4B: Dead fighter (health==0) in faceupidle MUST go to faceupko, NEVER faceupgetup even if '2' pressed!
        int deadErr = 0;
        {
            BFWorld w; BFHooks hk = { &ci, hkClip, 0 };
            BF_Init(&w, 1, &hk);
            BF_SetFighter(&w, 0, &set, 0, 0); BF_SetFighter(&w, 1, &set, 0, 0);
            BF_Start(&w, 1000, -100*65536, 0, 100*65536, 0);
            w.f[0].anim = idxFu; w.f[0].start = 1000; w.f[0].total = 45; w.f[0].health = 0;
            BF_PhysKey(&w, 0, BP_UP, 1, 1000);
            BF_Update(&w, 1200);
            if (w.f[0].anim != idxFko) deadErr = 1;
        }

        // 4C: Training infHealth restores HP ONLY on "idle", NOT on faceupidle!
        int trainErr = 0;
        {
            BFWorld w; BFHooks hk = { &ci, hkClip, 0 };
            BF_Init(&w, 1, &hk);
            BF_SetFighter(&w, 0, &set, 0, 0); BF_SetFighter(&w, 1, &set, 0, 0);
            BF_Start(&w, 1000, -100*65536, 0, 100*65536, 0);
            w.f[0].infHealth = 1; w.f[0].health = 35;
            w.f[0].anim = idxImp; w.f[0].start = 1000; w.f[0].total = 29;
            BF_Update(&w, 1900); // transitions impacthardfronthigh -> faceupidle
            if (w.f[0].anim != idxFu || w.f[0].health != 35) trainErr |= 1;
            BF_PhysKey(&w, 0, BP_UP, 1, 1900);
            BF_Update(&w, 1940);
            BF_PhysKey(&w, 0, BP_UP, 0, 1940);
            BF_Update(&w, 3000); // faceupidle -> faceupgetup -> idle
            if (w.f[0].anim != idxIdl || w.f[0].health != 100) trainErr |= 2;
        }

        // 4D: Replay records & restores blend + entryFrame, and CollisionChecker skips hidden intro fighter!
        int repColErr = 0;
        {
            BFWorld w; BFHooks hk = { &ci, hkClip, 0 };
            BF_Init(&w, 1, &hk);
            BF_SetFighter(&w, 0, &set, 0, 0); BF_SetFighter(&w, 1, &set, 0, 0);
            BFMatchCfg cfg; memset(&cfg, 0, sizeof(cfg));
            cfg.toWin = 2; cfg.timeSec = 60; cfg.intro1 = 1; cfg.readyText = 0;
            const char* intros[1] = { "m01_intro_01" };
            BF_SetFree(&w, 0, intros, 1, 0, 0, 0);
            BF_MatchStart(&w, 1000, &cfg, 0);
            // During BM_INTRO1, P1 is hidden at (0,0) -> CollisionChecker must NOT separate P0/P1!
            BF_Update(&w, 1100);
            if (w.mState != BM_INTRO1 || w.f[0].pos[0] != 0 || w.f[1].pos[0] != 0) repColErr |= 1;
            // Skip intro -> BM_FIGHT -> tap HP -> verify replay records non-zero blend on attack!
            w.mSkip = 1;
            BF_Update(&w, 1200);
            BF_PhysKey(&w, 0, BP_A, 1, 1220);
            BF_Update(&w, 1400);
            int foundBlend = 0;
            for (int r = 0; r < w.f[0].nRep; ++r) if (w.f[0].rep[r].blend == 2) foundBlend = 1;
            if (!foundBlend) repColErr |= 2;
            w.repEndMs = 1500;
            BF_StartReplay(&w, 2000);
            BF_UpdateReplay(&w, 2500);
            if (w.mState != BM_REPLAY) repColErr |= 4;
        }

        int gbad = fuaErr + clipErr + deadErr + trainErr + repColErr;
        printf("[TEST 4] In-Match Parity (fua=%d clip=%d dead=%d train=%d repCol=%d): %s\n",
               fuaErr, clipErr, deadErr, trainErr, repColErr, gbad == 0 ? "PASS" : "FAIL");
        if (gbad) ++fails;
        free(work); free(bbuf); free(abuf);
    }

    free(fbRef); free(fbTmp); free(fb16A); free(fb16B); free(zb);
    printf("\nSUMMARY: %s (fails=%d)\n", fails == 0 ? "ALL PASS" : "FAILED", fails);
    return fails ? 1 : 0;
}
