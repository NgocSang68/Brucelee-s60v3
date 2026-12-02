/* PC verification suite for BruceLee_S60_v0.24.0 gameplay, audio, active-set grab, root-rot, camera, and input fixes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4fight.h"
#include "bl4cam.h"
#include "bl4audio.h"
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
static u8* gCams = 0;
static u8* gCamMap = 0;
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
    int ci = s->clip[anim];
    if (ci < 0) return;
    BL4Clip c;
    BL4_AnimGet(&gPack, ci, &c);
    *nf = c.nFrames;
    u32 nrt = 0;
    memcpy(&nrt, gRt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) {
        const u8* r = gRt + 8 + i * 40;
        if (!strcmp((const char*)r, c.name)) {
            u32 n, off;
            memcpy(&n, r + 32, 4);
            memcpy(&off, r + 36, 4);
            *root = (const s32*)(gRt + off);
            *nroot = (int)n;
            return;
        }
    }
}

static int SetIdxOf(const char* nm)
{
    if (!strcmp(nm, "kungfu")) return 1;
    if (!strcmp(nm, "karate")) return 2;
    if (!strcmp(nm, "thai"))   return 3;
    return 0;
}

static void TestAudioLongVoiceAndPause()
{
    printf("[1] Audio >2.048s overflow + fight SFX pause/stop...\n");
    const int N = 250376; /* 7.82425s @ 32000 Hz (exact length of m01_end_attack_02_bl_slow_scream_b) */
    s16* scream = (s16*)malloc((size_t)N * sizeof(s16));
    s16* click  = (s16*)malloc(4000 * sizeof(s16));
    for (int i = 0; i < N; ++i) scream[i] = (s16)((i & 32) ? 12000 : -12000);
    for (int i = 0; i < 4000; ++i) click[i] = (s16)((i & 16) ? 16000 : -16000);

    BAMixer m;
    BA_Init(&m, 22050, 256, 0);
    BA_PlayEx(&m, scream, N, 32000, 256, 1);

    s16 buf[1024];
    int peakAt2_5s = 0, peakAt7_5s = 0, peakAfter8_0s = 0;
    int totalRendered = 0;
    while (totalRendered < 22050 * 10) {
        BA_Render(&m, buf, 1024);
        int pk = 0;
        for (int i = 0; i < 1024; ++i) { int v = buf[i] < 0 ? -buf[i] : buf[i]; if (v > pk) pk = v; }
        double sec = (double)totalRendered / 22050.0;
        if (sec >= 2.4 && sec <= 2.6 && pk > peakAt2_5s) peakAt2_5s = pk;
        if (sec >= 7.4 && sec <= 7.6 && pk > peakAt7_5s) peakAt7_5s = pk;
        if (sec >= 8.0 && pk > peakAfter8_0s) peakAfter8_0s = pk;
        totalRendered += 1024;
    }
    int activeAfter10s = 0;
    for (int i = 0; i < BA_VOICES; ++i) if (m.v[i].active) activeAfter10s++;
    printf("    peak@2.5s=%d peak@7.5s=%d peak@8..10s=%d activeAfter=%d\n",
           peakAt2_5s, peakAt7_5s, peakAfter8_0s, activeAfter10s);
    CHECK(peakAt2_5s > 5000, "long voice silent at 2.5s");
    CHECK(peakAt7_5s > 5000, "long voice cut off before 7.5s");
    CHECK(peakAfter8_0s == 0, "long voice looped past 7.82s!");
    CHECK(activeAfter10s == 0, "long voice still active after 10s!");

    /* Test BA_SetFightSfxPaused & BA_StopFightSfx */
    BA_Init(&m, 22050, 256, 0);
    BA_PlayEx(&m, scream, N, 32000, 256, 1);
    BA_Render(&m, buf, 512);
    u32 idxBefore = m.v[0].idx;
    CHECK(idxBefore > 500, "fight voice did not advance before pause");
    BA_SetFightSfxPaused(&m, 1);
    BA_PlayEx(&m, click, 4000, 32000, 256, 0); /* menu SFX must still play while fight SFX paused */
    BA_Render(&m, buf, 512);
    int menuPk = 0;
    for (int i = 0; i < 512; ++i) { int v = buf[i] < 0 ? -buf[i] : buf[i]; if (v > menuPk) menuPk = v; }
    CHECK(m.v[0].idx == idxBefore, "fight voice advanced while paused!");
    CHECK(menuPk > 5000, "menu SFX muted while fight SFX paused!");
    BA_StopFightSfx(&m);
    CHECK(m.v[0].active == 0, "BA_StopFightSfx failed to stop fight voice");
    CHECK(m.v[1].active == 1, "BA_StopFightSfx killed menu SFX!");

    free(scream);
    free(click);
}

static void SetupMatch(BFWorld* w, int char0, int char1, u32 t0)
{
    BFHooks h = { 0, ClipInfoCb, 0 };
    BF_Init(w, 1, &h);
    const FightCharDef* c[2] = { &KFightChars[char0], &KFightChars[char1] };
    for (int s = 0; s < 2; ++s) {
        int si = SetIdxOf(c[s]->set);
        BF_SetFighter(w, s, &gSets[si], c[s]->uniques, c[s]->nUniques);
        BF_SetFree(w, s, c[s]->intro, c[s]->nIntro, c[s]->victory, c[s]->nVictory, c[s]->defeat);
        w->f[s].disp16 = c[s]->disp16;
        w->f[s].rad16  = c[s]->rad16;
    }
    BF_ApplyVersions(w, KAnmVersions, KNumAnmVersions, c[0]->skel, c[1]->skel, FindClipCb, 0);
    BFMatchCfg cfg = { 2, 60, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    BF_MatchStart(w, t0, &cfg, 0);
    /* Advance out of BM_READY if needed into BM_FIGHT */
    u32 t = t0;
    for (int i = 0; i < 10 && w->mState != BM_FIGHT; ++i) { t += 20; BF_Update(w, t); }
}

static void TestCrossSetGrabsAndRootRot()
{
    printf("[2] Cross-set grabs (Bruce vs Shen Lo, Shen Lo vs Bruce, Bruce vs Brick bigguy cam)...\n");
    BFWorld w;
    u32 t = 1000;
    /* Find Bruce Lee A (0), Shen Lo, Brick */
    int idxBruce = 0, idxShenLo = -1, idxBrick = -1;
    for (int i = 0; i < 15; ++i) {
        if (strstr(KFightChars[i].name, "shen lo")) idxShenLo = i;
        if (strstr(KFightChars[i].name, "brick"))   idxBrick  = i;
    }
    CHECK(idxShenLo >= 0 && idxBrick >= 0, "failed to locate Shen Lo / Brick in KFightChars");

    /* 2a. Bruce Lee (brucelee.bset) grabs Shen Lo (kungfu.bset) via real stepright(UP)+A input with rage>=66 */
    SetupMatch(&w, idxBruce, idxShenLo, t);
    t = w.now;
    w.f[0].pos[0] = -40 * 65536; w.f[0].pos[1] = 0;
    w.f[1].pos[0] =  40 * 65536; w.f[1].pos[1] = 0;
    w.f[0].rage = 100;
    BF_Update(&w, t += 16);
    int yawBefore = w.f[0].yaw;
    int hpBefore  = w.f[1].health;
    BF_PhysKey(&w, 0, BP_UP, 1, t);
    for (int k = 0; k < 4; ++k) BF_Update(&w, t += 16);
    BF_PhysKey(&w, 0, BP_A, 1, t);
    BF_Update(&w, t += 16);
    BF_PhysKey(&w, 0, BP_A, 0, t);
    BF_PhysKey(&w, 0, BP_UP, 0, t);

    int sawGrabbed = 0, sawCurSetBruce = 0, maxYawDelta = 0, exitedCleanly = 0;
    int sawGrabCam = 0;
    BCamDrv cam; BCamDrv_Reset(&cam);
    int setIdx[2] = { SetIdxOf(KFightChars[idxBruce].set), SetIdxOf(KFightChars[idxShenLo].set) };
    const char* complName = "";
    for (int step = 0; step < 400; ++step) {
        t += 16;
        BF_Update(&w, t);
        s32 eye[3], tgt[3], foc;
        if (BCamDrv_Update(&cam, gCams, gCamMap, &w, setIdx, eye, tgt, &foc)) sawGrabCam = 1;
        if (w.f[1].grabbed) {
            sawGrabbed = 1;
            if (BF_ActiveSet(&w.f[1]) == w.f[0].set) {
                sawCurSetBruce = 1;
                complName = w.f[1].curSet->anim[w.f[1].anim].name;
            }
        } else if (sawGrabbed) {
            if (BF_ActiveSet(&w.f[1]) == w.f[1].set) exitedCleanly = 1;
        }
        int yd = w.f[0].yaw - yawBefore;
        if (yd > 512) yd -= 1024;
        if (yd < -512) yd += 1024;
        if (yd < 0) yd = -yd;
        if (yd > maxYawDelta) maxYawDelta = yd;
    }
    printf("    Bruce->ShenLo grab1: grabbed=%d activeSetBruce=%d compl='%s' hp=%d->%d maxYawDelta=%d cam=%d exitedClean=%d\n",
           sawGrabbed, sawCurSetBruce, complName, hpBefore, w.f[1].health, maxYawDelta, sawGrabCam, exitedCleanly);
    CHECK(sawGrabbed, "Bruce grab1 did not grab Shen Lo!");
    CHECK(sawCurSetBruce, "Shen Lo did not switch curSet to Bruce's set during grab1!");
    CHECK(w.f[1].health < hpBefore, "Bruce grab1 dealt 0 damage to Shen Lo!");
    CHECK(maxYawDelta >= 300, "Bruce grab1 root Z-rotation did not rotate fighter!");
    CHECK(sawGrabCam, "Bruce grab1 animated camera did not trigger!");
    CHECK(exitedCleanly, "Shen Lo failed to exit grabbed state cleanly back to kungfu.bset!");

    /* 2b. Reverse: Shen Lo (kungfu.bset, P2) grabs Bruce Lee (brucelee.bset, P1) via real A input with rage>=66 -> P1 camera must trigger! */
    t = 1000;
    SetupMatch(&w, idxBruce, idxShenLo, t);
    t = w.now;
    w.f[0].pos[0] = -40 * 65536; w.f[0].pos[1] = 0;
    w.f[1].pos[0] =  40 * 65536; w.f[1].pos[1] = 0;
    w.f[1].rage = 100;
    BF_Update(&w, t += 16);
    int hpP1Before = w.f[0].health;
    BF_PhysKey(&w, 1, BP_A, 1, t);
    BF_Update(&w, t += 16);
    BF_PhysKey(&w, 1, BP_A, 0, t);
    BCamDrv_Reset(&cam);
    int p1Grabbed = 0, p1CamIdx = -1, p1Exited = 0;
    for (int step = 0; step < 300; ++step) {
        t += 16;
        BF_Update(&w, t);
        s32 eye[3], tgt[3], foc;
        if (BCamDrv_Update(&cam, gCams, gCamMap, &w, setIdx, eye, tgt, &foc) && w.f[0].grabbed)
            p1CamIdx = cam.idx;
        if (w.f[0].grabbed && BF_ActiveSet(&w.f[0]) == w.f[1].set) p1Grabbed = 1;
        else if (p1Grabbed && !w.f[0].grabbed && BF_ActiveSet(&w.f[0]) == w.f[0].set) p1Exited = 1;
    }
    const char* p1CamName = (p1CamIdx >= 0) ? (const char*)(gCams + 8 + 44 * p1CamIdx) : "NONE";
    printf("    ShenLo->Bruce grab1: p1Grabbed=%d hp=%d->%d cam=%d('%s') exitedClean=%d\n",
           p1Grabbed, hpP1Before, w.f[0].health, p1CamIdx, p1CamName, p1Exited);
    CHECK(p1Grabbed, "Shen Lo grab1 did not grab Bruce!");
    CHECK(w.f[0].health < hpP1Before, "Shen Lo grab1 dealt 0 damage to Bruce!");
    CHECK(p1Exited, "Bruce failed to exit Shen Lo grab cleanly!");

    /* 2c. Bruce Lee vs Brick Davis (large skeleton) -> endattack1 resolves m01_end_attack_01_forbigguy_cam (idx 17) */
    t = 1000;
    SetupMatch(&w, idxBruce, idxBrick, t);
    t = w.now;
    CHECK(w.f[0].oppSkelLarge == 1, "Bruce vs Brick did not set oppSkelLarge=1!");
    w.f[0].pos[0] = -40 * 65536; w.f[0].pos[1] = 0;
    w.f[1].pos[0] =  40 * 65536; w.f[1].pos[1] = 0;
    w.f[0].rage = 100;
    BF_ForceAnim(&w, 0, "endattack1", t);
    BCamDrv_Reset(&cam);
    int setIdxBrick[2] = { SetIdxOf(KFightChars[idxBruce].set), SetIdxOf(KFightChars[idxBrick].set) };
    s32 eye[3], tgt[3], foc;
    int okCam = BCamDrv_Update(&cam, gCams, gCamMap, &w, setIdxBrick, eye, tgt, &foc);
    const char* bigCamName = (okCam && cam.idx >= 0) ? (const char*)(gCams + 8 + 44 * cam.idx) : "NONE";
    printf("    Bruce vs Brick endattack1 cam: ok=%d idx=%d name='%s'\n", okCam, cam.idx, bigCamName);
    CHECK(okCam && strstr(bigCamName, "forbigguy") != 0, "Bruce vs Brick endattack1 did not use forbigguy camera!");
}

static void TestStaleKnockdownInput()
{
    printf("[3] Stale pre-knockdown attack key must NOT fire lay-down kick on getup...\n");
    BFWorld w;
    u32 t = 1000;
    SetupMatch(&w, 0, 0, t);
    t = w.now;
    /* Knock P1 down with impacthardfronthigh (~967 ms -> faceupidle) */
    BF_ForceAnim(&w, 0, "impacthardfronthigh", t);
    BF_Update(&w, t += 16);
    /* Press A (attack) right at the start of the knockdown */
    BF_PhysKey(&w, 0, BP_A, 1, t);
    BF_Update(&w, t += 32);
    BF_PhysKey(&w, 0, BP_A, 0, t);

    /* Keep tapping RIGHT every 200ms during knockdown (old bug kept stale A alive because ev[nEv-1].t kept resetting!) */
    int sawFaceupAttack = 0, sawGetup = 0, sawIdleAfter = 0;
    for (int step = 0; step < 260; ++step) {
        t += 16;
        if (!sawGetup) {
            if (step % 12 == 0) BF_PhysKey(&w, 0, BP_RIGHT, 1, t);
            if (step % 12 == 4) BF_PhysKey(&w, 0, BP_RIGHT, 0, t);
        }
        BF_Update(&w, t);
        const char* nm = BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name;
        if (!strcmp(nm, "faceupattack") || !strcmp(nm, "facedownattack")) sawFaceupAttack = 1;
        if (!strcmp(nm, "faceupgetup")) { sawGetup = 1; BF_PhysKey(&w, 0, BP_RIGHT, 0, t); }
        if (sawGetup && (!strcmp(nm, "idle") || !strcmp(nm, "walkforward") || !strcmp(nm, "walkfront"))) { sawIdleAfter = 1; break; }
    }
    printf("    staleA->faceupattack=%d getup=%d idleAfter=%d\n", sawFaceupAttack, sawGetup, sawIdleAfter);
    CHECK(!sawFaceupAttack, "stale pre-knockdown attack key leaked into faceupattack!");
    CHECK(sawGetup && sawIdleAfter, "fighter did not stand up cleanly via faceupgetup -> idle!");

    /* Verify a FRESH A press during faceupidle DOES still fire faceupattack */
    BF_ForceAnim(&w, 0, "faceupidle", t);
    BF_Update(&w, t += 16);
    BF_PhysKey(&w, 0, BP_A, 1, t);
    BF_Update(&w, t += 16);
    BF_PhysKey(&w, 0, BP_A, 0, t);
    int freshFired = 0;
    for (int step = 0; step < 20; ++step) {
        t += 16; BF_Update(&w, t);
        if (!strcmp(BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name, "faceupattack")) { freshFired = 1; break; }
    }
    printf("    freshA->faceupattack=%d\n", freshFired);
    CHECK(freshFired, "fresh attack key during faceupidle failed to trigger faceupattack!");
}

static void TestDummyUpdateOnRoundEnd()
{
    printf("[4] DummyUpdate in BM_P1WIN returns mid-attack fighter cleanly to idle...\n");
    BFWorld w;
    u32 t = 1000;
    SetupMatch(&w, 0, 0, t);
    t = w.now;
    BF_ForceAnim(&w, 0, "highpunch1", t);
    w.mState = BM_P1WIN;
    w.mT0 = t;
    int returnedIdle = 0;
    for (int step = 0; step < 220; ++step) {
        t += 16;
        BF_Update(&w, t);
        if (!strcmp(BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name, "idle")) { returnedIdle = 1; break; }
    }
    printf("    BM_P1WIN mid-attack -> idle: %d (final='%s')\n", returnedIdle, BF_ActiveSet(&w.f[0])->anim[w.f[0].anim].name);
    CHECK(returnedIdle, "DummyUpdate did not return attacker to idle during BM_P1WIN!");
}

int main()
{
    int n = 0;
    u8* a = slurp("data/anims.bla", &n);
    CHECK(BL4_AnimLoad(&gPack, a, n) == 0, "BL4_AnimLoad failed");
    gRt = slurp("data/anims.rt", &n);
    gCams = slurp("data/cams.bin", &n);
    gCamMap = slurp("data/cammap.bin", &n);
    const char* sNames[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) {
        char path[64];
        sprintf(path, "data/%s.bset", sNames[i]);
        u8* d = slurp(path, &n);
        int wb = BF_SetWorkBytes(d, n);
        CHECK(BF_SetLoad(&gSets[i], d, n, malloc((size_t)wb), wb) == 0, "BF_SetLoad failed");
        for (int k = 0; k < gSets[i].nAnim; ++k) gSets[i].clip[k] = FindClipName(gSets[i].anim[k].clip);
    }

    TestAudioLongVoiceAndPause();
    TestCrossSetGrabsAndRootRot();
    TestStaleKnockdownInput();
    TestDummyUpdateOnRoundEnd();

    if (gFails == 0) {
        printf("\nALL v0.24.0 VERIFICATION CHECKS PASSED!\n");
        return 0;
    }
    printf("\nFAILED: %d check(s) failed!\n", gFails);
    return 1;
}
