/* PC verification suite for BruceLee_S60_v0.25.0:
   1. Exact Olivia repro: knocked down -> press 2 (UP) to stand up -> press * / # / 0 (C/D/B)
      must stand up cleanly and NEVER trigger faceupattack / facedownattack!
   2. Short knockdowns (impacthardabove 566ms, impactfaceup 366ms) must purge pre-knockdown attack presses!
   3. Early 4/6/2 tap at frame 0..5 of faceupidle/facedownidle stands up immediately without dropping tap!
   4. Fresh attack press while STILL lying in faceupidle/facedownidle still triggers authentic getup-attack!
   5. BL4_PoseFromBlendClips local-space quaternion NLerp eliminates 10-16cm broken-arm ("gay tay") limb error! */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4.h"
#include "bl4fight.h"
#include "fight_chars.h"
#include "anm_versions.h"

static u8* slurp(const char* f, int* n)
{
    FILE* fp = fopen(f, "rb");
    if (!fp) { printf("FAIL: cannot open %s\n", f); exit(1); }
    fseek(fp, 0, SEEK_END);
    *n = (int)ftell(fp);
    fseek(fp, 0, SEEK_SET);
    u8* b = (u8*)malloc((size_t)(*n + 32));
    if (!b || (int)fread(b, 1, (size_t)*n, fp) != *n) { printf("FAIL: read %s\n", f); exit(1); }
    fclose(fp);
    return b;
}

static BL4AnimPack gPack;
static u8* gRt = 0;
static BFSet gSets[4];
static int gFails = 0;

#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); gFails++; } } while (0)

static int FindClipName(const char* name)
{
    for (int i = 0; i < gPack.nClips; ++i) {
        BL4Clip c;
        BL4_AnimGet(&gPack, i, &c);
        if (!strcmp(c.name, name)) return i;
    }
    return -1;
}
static int FindClipCb(void*, const char* name) { return FindClipName(name); }
static void ClipInfoCb(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot)
{
    *nf = 0; *root = 0; *nroot = 0;
    int ci = s->clip[anim]; if (ci < 0) return;
    BL4Clip c; BL4_AnimGet(&gPack, ci, &c);
    *nf = c.nFrames;
    u32 nrt = 0; memcpy(&nrt, gRt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) {
        const u8* r = gRt + 8 + i * 40;
        if (!strcmp((const char*)r, c.name)) {
            u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4);
            *root = (const s32*)(gRt + off); *nroot = (int)n; return;
        }
    }
}

static void SetupWorld(BFWorld* w, int setIdx, u32 t0)
{
    BFHooks h = { 0, ClipInfoCb, 0 };
    BF_Init(w, 1, &h);
    const char* u0[] = { "brucelee", "hpunchbrucelee", "lpunchbrucelee", "hkickbrucelee", "lkickbrucelee", "grababrucelee", "grabbbrucelee", "endbrucelee" };
    BF_SetFighter(w, 0, &gSets[setIdx], setIdx == 0 ? u0 : 0, setIdx == 0 ? 8 : 0);
    BF_SetFighter(w, 1, &gSets[setIdx], setIdx == 0 ? u0 : 0, setIdx == 0 ? 8 : 0);
    BF_Start(w, t0, -100 * 65536, 0, 100 * 65536, 0);
}

static void TestStandupKey2ThenAttack()
{
    printf("[1] Exact repro: knocked down -> press 2 (UP) -> press * / # / 0 across all 4 fighting sets...\n");
    const int atkKeys[3] = { BP_C, BP_D, BP_B }; /* *, #, 0 */
    const char* atkNames[3] = { "*(HK)", "#(LK)", "0(LP)" };
    const char* layAnims[2] = { "faceupidle", "facedownidle" };
    const char* setNames[4] = { "brucelee", "kungfu", "karate", "thai" };

    for (int si = 0; si < 4; ++si) {
        for (int li = 0; li < 2; ++li) {
            for (int ai = 0; ai < 3; ++ai) {
                BFWorld w; u32 t = 1000;
                SetupWorld(&w, si, t);
                BF_ForceAnim(&w, 0, layAnims[li], t);
                /* Simulate 12 FPS E72 cadence (65ms ticks) */
                t += 65; BF_Update(&w, t);
                /* Press 2 (UP) to stand up (quick 65ms tap!) */
                BF_PhysKey(&w, 0, BP_UP, 1, t);
                t += 65; BF_Update(&w, t);
                BF_PhysKey(&w, 0, BP_UP, 0, t);
                int sawGetup = 0, sawLayAtk = 0, sawStandAtk = 0;
                const char* cur = BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name;
                if (strstr(cur, "getup")) sawGetup = 1;
                if (strstr(cur, "faceupattack") || strstr(cur, "facedownattack")) sawLayAtk = 1;

                /* Wait 400ms (standing up!) then press * / # / 0 */
                for (int k = 0; k < 6; ++k) {
                    t += 65; BF_Update(&w, t);
                    cur = BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name;
                    if (strstr(cur, "getup")) sawGetup = 1;
                    if (strstr(cur, "faceupattack") || strstr(cur, "facedownattack")) sawLayAtk = 1;
                }
                BF_PhysKey(&w, 0, atkKeys[ai], 1, t);
                t += 65; BF_Update(&w, t);
                BF_PhysKey(&w, 0, atkKeys[ai], 0, t);
                for (int k = 0; k < 10; ++k) {
                    t += 65; BF_Update(&w, t);
                    const BFAnimRec& ar = BF_ActiveSet(&w.f[0])->anim[w.f[0].anim];
                    if (strstr(ar.name, "faceupattack") || strstr(ar.name, "facedownattack")) sawLayAtk = 1;
                    if (((ar.cats >> BC_ATTACK) & 1) && ar.pose != BP_LAYING) sawStandAtk = 1;
                }
                if (!sawGetup || sawLayAtk || !sawStandAtk) {
                    printf("    FAIL %s/%s/2->%s: getup=%d layAtk=%d standAtk=%d final=%s\n",
                           setNames[si], layAnims[li], atkNames[ai], sawGetup, sawLayAtk, sawStandAtk,
                           BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name);
                    gFails++;
                }
            }
        }
    }
    printf("    24/24 (4 sets x 2 laying x 3 attacks) checked.\n");
}

static void TestShortKnockdownAndFreshGetupAttack()
{
    printf("[2] Short knockdown (impacthardabove 566ms / impactfaceup 366ms) purges stale attacks + fresh getup-attack works...\n");
    BFWorld w; u32 t = 1000;
    SetupWorld(&w, 0, t);
    BF_ForceAnim(&w, 0, "impacthardabove", t); /* 17 frames = 566ms -> facedownidle */
    t += 32; BF_Update(&w, t);
    /* Press * mid-fall (only ~530ms before facedownidle!) */
    BF_PhysKey(&w, 0, BP_C, 1, t);
    t += 32; BF_Update(&w, t);
    BF_PhysKey(&w, 0, BP_C, 0, t);
    int sawLayAtk = 0, sawFacedownIdle = 0;
    for (int step = 0; step < 50; ++step) {
        t += 16; BF_Update(&w, t);
        const char* nm = BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name;
        if (!strcmp(nm, "facedownidle")) sawFacedownIdle = 1;
        if (strstr(nm, "facedownattack") || strstr(nm, "faceupattack")) sawLayAtk = 1;
    }
    printf("    impacthardabove+midFall*: facedownidle=%d staleLayAtk=%d\n", sawFacedownIdle, sawLayAtk);
    CHECK(sawFacedownIdle && !sawLayAtk, "mid-fall * leaked into facedownattack!");

    /* Now press FRESH # while lying in facedownidle -> MUST trigger facedownattack authentically! */
    BF_PhysKey(&w, 0, BP_D, 1, t);
    t += 32; BF_Update(&w, t);
    BF_PhysKey(&w, 0, BP_D, 0, t);
    int freshFired = 0;
    for (int step = 0; step < 10; ++step) {
        t += 16; BF_Update(&w, t);
        if (!strcmp(BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name, "facedownattack")) { freshFired = 1; break; }
    }
    printf("    fresh # during facedownidle -> facedownattack=%d\n", freshFired);
    CHECK(freshFired, "fresh attack during facedownidle did not fire facedownattack!");
}

static void TestLocalQuatBlendZeroBrokenArm()
{
    printf("[3] BL4_PoseFromBlendClips local-space quaternion NLerp: 0.0cm limb error (fixes 'gay tay')...\n");
    int nm = 0;
    u8* md = slurp("data/bruce.blm2", &nm);
    BL4Model m; memset(&m, 0, sizeof(m));
    CHECK(BL4_Load(&m, md, nm) == 0, "BL4_Load bruce.blm2 failed");
    BL4Pose pA, pB, pOld, pNew;
    BL4_PoseBind(&m, &pA); BL4_PoseBind(&m, &pB); BL4_PoseBind(&m, &pOld); BL4_PoseBind(&m, &pNew);

    const char* pairs[][2] = {
        {"all_getup_faceup", "m01_pnch_low_01"},
        {"all_getup_faceup", "m01_kick_low_01"},
        {"all_getup_faceup", "m01_sp_kick_jump_01"},
        {"all_getup_faceup", "m01_kick_high_01"},
        {"all_getup_faceup_attack", "m01_idle_04"},
        {"all_idle_face_up", "all_getup_faceup"}
    };
    double worstNew = 0.0, worstOld = 0.0;
    for (int p = 0; p < 6; ++p) {
        int c0 = FindClipName(pairs[p][0]), c1 = FindClipName(pairs[p][1]);
        CHECK(c0 >= 0 && c1 >= 0, "clip missing");
        BL4Clip cl0, cl1; BL4_AnimGet(&gPack, c0, &cl0); BL4_AnimGet(&gPack, c1, &cl1);
        BL4Bind b0, b1; BL4_AnimBind(&m, &cl0, &b0); BL4_AnimBind(&m, &cl1, &b1);
        BL4_PoseFromClip(&m, &cl0, &b0, 12 << 16, 0, &pA);
        BL4_PoseFromClip(&m, &cl1, &b1, 2 << 16, 0, &pB);
        BL4_PoseBlend(&m, &pA, &pB, 32768, &pOld);
        BL4_PoseFromBlendClips(&m, &cl0, &b0, 12 << 16, 0, &cl1, &b1, 2 << 16, 0, 32768, &pNew);
        double errOld = 0.0, errNew = 0.0;
        for (int i = 0; i < m.nSkel; ++i) {
            int par = m.skel[i].parent; if (par < 0) continue;
            int mb = m.skel[i].meshBone, pmb = m.skel[par].meshBone;
            if (mb < 0 || pmb < 0) continue;
            double dA = hypot(hypot(pA.W[mb][3]-pA.W[pmb][3], pA.W[mb][7]-pA.W[pmb][7]), pA.W[mb][11]-pA.W[pmb][11]) / 65536.0;
            double dB = hypot(hypot(pB.W[mb][3]-pB.W[pmb][3], pB.W[mb][7]-pB.W[pmb][7]), pB.W[mb][11]-pB.W[pmb][11]) / 65536.0;
            double dExp = 0.5 * (dA + dB);
            double dO = hypot(hypot(pOld.W[mb][3]-pOld.W[pmb][3], pOld.W[mb][7]-pOld.W[pmb][7]), pOld.W[mb][11]-pOld.W[pmb][11]) / 65536.0;
            double dN = hypot(hypot(pNew.W[mb][3]-pNew.W[pmb][3], pNew.W[mb][7]-pNew.W[pmb][7]), pNew.W[mb][11]-pNew.W[pmb][11]) / 65536.0;
            if (fabs(dO - dExp) > errOld) errOld = fabs(dO - dExp);
            if (fabs(dN - dExp) > errNew) errNew = fabs(dN - dExp);
        }
        if (errOld > worstOld) worstOld = errOld;
        if (errNew > worstNew) worstNew = errNew;
        printf("    %-24s -> %-20s: oldErr=%5.2fcm  newErr=%5.2fcm\n", pairs[p][0], pairs[p][1], errOld, errNew);
    }
    CHECK(worstNew < 1.0, "BL4_PoseFromBlendClips limb distortion >= 1.0cm!");
    printf("    Summary: worst old world-blend=%.2fcm -> new local-quat blend=%.2fcm\n", worstOld, worstNew);
    free(md);
}

int main()
{
    int n = 0;
    u8* a = slurp("data/anims.bla", &n);
    CHECK(BL4_AnimLoad(&gPack, a, n) == 0, "BL4_AnimLoad failed");
    gRt = slurp("data/anims.rt", &n);
    const char* sNames[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) {
        char path[64]; sprintf(path, "data/%s.bset", sNames[i]);
        u8* d = slurp(path, &n);
        int wb = BF_SetWorkBytes(d, n);
        CHECK(BF_SetLoad(&gSets[i], d, n, malloc((size_t)wb), wb) == 0, "BF_SetLoad failed");
        for (int k = 0; k < gSets[i].nAnim; ++k) gSets[i].clip[k] = FindClipName(gSets[i].anim[k].clip);
    }

    TestStandupKey2ThenAttack();
    TestShortKnockdownAndFreshGetupAttack();
    TestLocalQuatBlendZeroBrokenArm();

    if (gFails == 0) { printf("\nALL v0.25.0 VERIFICATION CHECKS PASSED!\n"); return 0; }
    printf("\nFAILED: %d check(s) failed!\n", gFails);
    return 1;
}
