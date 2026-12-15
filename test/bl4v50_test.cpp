// bl4v50_test.cpp - v0.50.0 verification:
//   1. Authentic libdefault.so (0x17c218) 500 ms idle-only input expiry (no premature 650 ms per-event cap!):
//      - 5+5, 46, 5 (specialpunchhighmiss -> specialpunchhighhit) works smoothly even when buffered across >650 ms total!
//      - 5+5, 86, 5 (specialpunchlowmiss -> specialpunchlowhit) & 2+4, 5 (grab1miss -> grab1) verified!
//      - 500 ms idle timeout still cleanly expires stale events.
//   2. Persistent Dev Menu Intro/Outro ('BLP6' save/load + BLP5->BLP6 migration).
//   3. Dev Menu live preview behind transparent Dev Menu (devPreviewHold=1 holds final frame + camera on P2/P1,
//      canonical start positions saved even from BM_INTRO1 so fighters never stack at (0,0),
//      OK full-screen preview devPreviewHold=0 cleanly exits to BM_FIGHT, BF_EndDevPreview exits cleanly).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../engine/bl4.h"
#include "../engine/bl4fight.h"
#include "../engine/bl4cam.h"
#include "../engine/bl4app.h"
#include "../inc/fight_chars.h"

static int gFails = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("[FAIL] %s (L%d)\n", msg, __LINE__); ++gFails; } } while (0)

static bool load_file(const char* path, std::vector<u8>& out) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    out.resize((size_t)sz);
    bool ok = (fread(out.data(), 1, (size_t)sz, f) == (size_t)sz);
    fclose(f);
    return ok;
}
static void* c_alloc(void*, unsigned n) { return malloc(n); }
static void  c_free(void*, void* p) { free(p); }
static void step_to(BFWorld* w, u32& t, u32 dt) { t += dt; BF_Update(w, t); }
static const char* anim_name(const BFFighter* f) {
    const BFSet* cs = BF_ActiveSet(f);
    return (cs && f->anim >= 0 && f->anim < cs->nAnim) ? cs->anim[f->anim].name : "?";
}

struct RtBank {
    std::vector<u8> rt;
    int n;
};
static void clip_info_real(void* user, const BFSet* set, int anim, int* nf, const s32** root, int* nRoot) {
    *nf = 90; *root = 0; *nRoot = 0;
    const RtBank* rb = (const RtBank*)user;
    if (!rb || rb->rt.size() < 8 || !set || anim < 0 || anim >= set->nAnim) return;
    const char* cl = set->anim[anim].clip;
    for (int i = 0; i < rb->n; ++i) {
        const u8* r = rb->rt.data() + 8 + i * 40;
        if (!strcmp((const char*)r, cl)) {
            u32 cnt = r[32] | (r[33] << 8) | (r[34] << 16) | (r[35] << 24);
            u32 off = r[36] | (r[37] << 8) | (r[38] << 16) | (r[39] << 24);
            *nf = (int)cnt;
            *root = (const s32*)(rb->rt.data() + off);
            *nRoot = (int)cnt;
            return;
        }
    }
}

int main() {
    printf("=== bl4v50_test: 5+5,46,5 Combo Expiry + BLP6 Intro/Outro Persistence + P2 Dev Live Preview ===\n");

    std::vector<u8> bsetBuf[2], rtBuf, camsBuf, camMapBuf;
    CHECK(load_file("data/brucelee.bset", bsetBuf[0]), "brucelee.bset");
    CHECK(load_file("data/kungfu.bset", bsetBuf[1]), "kungfu.bset");
    CHECK(load_file("data/anims.rt", rtBuf), "anims.rt");
    CHECK(load_file("data/cams.bin", camsBuf), "cams.bin");
    CHECK(load_file("data/cammap.bin", camMapBuf), "cammap.bin");

    RtBank rtb;
    rtb.rt = rtBuf;
    rtb.n = (int)(rtBuf[4] | (rtBuf[5] << 8) | (rtBuf[6] << 16) | (rtBuf[7] << 24));

    BFSet sets[2];
    std::vector<u8> wk[2];
    for (int i = 0; i < 2; ++i) {
        int wb = BF_SetWorkBytes(bsetBuf[i].data(), (int)bsetBuf[i].size());
        wk[i].resize((size_t)wb);
        CHECK(BF_SetLoad(&sets[i], bsetBuf[i].data(), (int)bsetBuf[i].size(), wk[i].data(), wb) == 0, "BF_SetLoad");
    }

    // ------------------------------------------------------------------
    // 1. Authentic 500ms-idle-only input queue: 5+5, 46, 5 & 5+5, 86, 5 & 2+4, 5
    // ------------------------------------------------------------------
    {
        BFWorld W; BFHooks hk = { &rtb, clip_info_real, 0 };
        BF_Init(&W, 0, &hk);
        BF_SetFighter(&W, 0, &sets[0], KFightChars[2].uniques, KFightChars[2].nUniques);
        BF_SetFighter(&W, 1, &sets[1], KFightChars[4].uniques, KFightChars[4].nUniques);
        u32 t = 1000;

        // 1a. 5+5, 46, 5 (specialphbruce) with realistic keypad cadence where '4' is buffered early (>650ms old by trigger!)
        //     Every inter-key gap is <= 320ms (< 500ms original idle expiry), so ALL 3 keys MUST remain alive!
        BF_Start(&W, t, -55 * 65536, 0, 55 * 65536, 0);
        W.f[0].rage = 100;
        BF_PhysKey(&W, 0, BP_A, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        step_to(&W, t, 288); // frame ~9 in highpunch1 (@CMB1 [8..16])
        BF_PhysKey(&W, 0, BP_A, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "highpunch2"), "5+5 enters highpunch2");

        // Press LEFT (4) early at +100ms, RIGHT (6) at +380ms, PUNCH (5) at +700ms (LEFT is 600ms old, then wait 80ms -> 680ms old!)
        // Wait: press LEFT right at frame 1 (+32ms), RIGHT at +352ms, PUNCH at +672ms (so LEFT is 640..700ms old when checked!)
        step_to(&W, t, 32);
        BF_PhysKey(&W, 0, BP_LEFT, 1, t);  step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_LEFT, 0, t);
        step_to(&W, t, 320); // gap 320ms (<500ms)
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_RIGHT, 0, t);
        step_to(&W, t, 320); // gap 320ms (<500ms); LEFT is now 672ms old (> old 650ms cap!)
        BF_PhysKey(&W, 0, BP_A, 1, t);     step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "specialpunchhighmiss"),
              "5+5, 46, 5 triggers specialpunchhighmiss even when 4->6->5 spans >650ms (matches libdefault.so 0x17c218!)");
        bool sawPhHit = false;
        for (int k = 0; k < 20; ++k) {
            step_to(&W, t, 32);
            if (!strcmp(anim_name(&W.f[0]), "specialpunchhighhit")) { sawPhHit = true; break; }
        }
        CHECK(sawPhHit, "5+5, 46, 5 connects specialpunchhighhit at close range");

        // 1b. 5+5, 86, 5 (specialplbruce) works identically
        BF_Start(&W, t, -65 * 65536, 0, 65 * 65536, 0);
        W.f[0].rage = 100;
        BF_PhysKey(&W, 0, BP_A, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        step_to(&W, t, 288);
        BF_PhysKey(&W, 0, BP_A, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "highpunch2"), "5+5 enters highpunch2 for 86,5");
        step_to(&W, t, 480); // inside @CMB3 [14..31]
        BF_PhysKey(&W, 0, BP_DOWN, 1, t);  step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_DOWN, 0, t);
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_RIGHT, 0, t);
        BF_PhysKey(&W, 0, BP_A, 1, t);     step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "specialpunchlowmiss"), "5+5, 86, 5 triggers specialpunchlowmiss");
        bool sawPlHit = false;
        for (int k = 0; k < 20; ++k) {
            step_to(&W, t, 32);
            if (!strcmp(anim_name(&W.f[0]), "specialpunchlowhit")) { sawPlHit = true; break; }
        }
        CHECK(sawPlHit, "5+5, 86, 5 connects specialpunchlowhit");

        // 1c. 2+4, 5 (grab1bruce) triggers cleanly
        BF_Start(&W, t, -45 * 65536, 0, 45 * 65536, 0);
        W.f[0].rage = 100;
        BF_PhysKey(&W, 0, BP_UP, 1, t);   step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_UP, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "stepright"), "2 triggers stepright");
        BF_PhysKey(&W, 0, BP_LEFT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_LEFT, 0, t);
        BF_PhysKey(&W, 0, BP_A, 1, t);    step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "grab1miss"), "2+4, 5 triggers grab1miss");
        bool sawGrab = false;
        for (int k = 0; k < 20; ++k) {
            step_to(&W, t, 32);
            if (!strcmp(anim_name(&W.f[0]), "grab1")) { sawGrab = true; break; }
        }
        CHECK(sawGrab, "2+4, 5 connects grab1 at close range against standing non-blocking opponent");

        // 1d. 500ms idle expiry still clears old unconsumed keys
        BF_Start(&W, t, -55 * 65536, 0, 55 * 65536, 0);
        W.f[0].rage = 100;
        BF_PhysKey(&W, 0, BP_LEFT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_LEFT, 0, t);
        step_to(&W, t, 550); // > 500ms idle
        bool anyUnconsumed = false;
        for (int e = 0; e < W.in[0].nEv; ++e) if (!W.in[0].ev[e].consumed) anyUnconsumed = true;
        CHECK(!anyUnconsumed, "500ms idle cleanly expires stale keys");
        printf("[PASS] 1. Authentic 500ms-idle input queue verified (5+5,46,5 & 5+5,86,5 & 2+4,5)\n");
    }

    // ------------------------------------------------------------------
    // 2. Dev Menu Live Preview (P2 focus + Hold behind Dev Menu + OK full-screen + non-stacking exit)
    // ------------------------------------------------------------------
    {
        BFWorld W; BFHooks hk = { &rtb, clip_info_real, 0 };
        BF_Init(&W, 0, &hk);
        BF_SetFighter(&W, 0, &sets[0], KFightChars[2].uniques, KFightChars[2].nUniques);
        BF_SetFighter(&W, 1, &sets[1], KFightChars[4].uniques, KFightChars[4].nUniques);
        BF_SetFree(&W, 0, KFightChars[2].intro, KFightChars[2].nIntro, KFightChars[2].victory, KFightChars[2].nVictory, KFightChars[2].defeat);
        BF_SetFree(&W, 1, KFightChars[4].intro, KFightChars[4].nIntro, KFightChars[4].victory, KFightChars[4].nVictory, KFightChars[4].defeat);

        BFMatchCfg mc; memset(&mc, 0, sizeof(mc));
        mc.toWin = 2; mc.timeSec = 60; mc.intro1 = 1; mc.intro2 = 1; mc.victory1 = 1; mc.victory2 = 1; mc.readyText = 1; mc.resultText = 1;
        u32 t = 1000;
        BF_MatchStart(&W, t, &mc, 0);
        CHECK(W.mState == BM_INTRO1 && W.mVisible[0] == 1 && W.mVisible[1] == 0, "match starts in BM_INTRO1");

        // User swaps P2 CHAR while Dev Menu is open (during BM_INTRO1!) -> P2 live preview with Hold!
        BF_PlayIntroNow(&W, 1, -1, t);
        BF_SetDevPreviewHold(&W, 1);
        CHECK(W.devPreview == 1 && W.devPreviewHold == 1, "devPreviewHold active");
        CHECK(W.mState == BM_INTRO2 && W.mVisible[1] == 1 && W.mVisible[0] == 0, "P2 swap focuses P2 (BM_INTRO2, P2 visible, P1 hidden)");

        // Camera driver focuses P2 and holds final frame cleanly even after 6 seconds!
        BCamDrv drv; BCamDrv_Reset(&drv);
        int setIdx[2] = { 0, 1 };
        bc_s32 eye[3], tgt[3], foc = 0;
        int cam0 = BCamDrv_Update(&drv, camsBuf.data(), camMapBuf.data(), &W, setIdx, eye, tgt, &foc);
        CHECK(cam0 == 1, "P2 intro animated camera active at frame 0");
        step_to(&W, t, 6000); // way past intro duration
        CHECK(W.mState == BM_INTRO2 && W.devPreview == 1 && W.mVisible[1] == 1,
              "devPreviewHold keeps P2 framed after intro finishes while Dev Menu stays open");
        int camEnd = BCamDrv_Update(&drv, camsBuf.data(), camMapBuf.data(), &W, setIdx, eye, tgt, &foc);
        CHECK(camEnd == 1, "P2 animated camera stays clamped on final frame while Dev Menu stays open");

        // Closing Dev Menu (BF_EndDevPreview) MUST place fighters at canonical (-100,+100), NOT stacked at (0,0)!
        BF_EndDevPreview(&W, t);
        CHECK(W.devPreview == 0 && W.mState == BM_FIGHT && W.mVisible[0] == 1 && W.mVisible[1] == 1,
              "BF_EndDevPreview returns cleanly to BM_FIGHT with both fighters visible");
        CHECK(W.f[0].pos[0] == -100 * 65536 && W.f[1].pos[0] == 100 * 65536,
              "Exiting preview started during BM_INTRO1 restores canonical -100/+100 cm positions (zero stacking!)");

        // Pressing OK on P1 OUTRO (devPreviewHold=0) plays full-screen and auto-returns to BM_FIGHT!
        int vic2 = BF_FindAnim(W.f[0].set, "m01_victory_02");
        CHECK(vic2 >= 0, "found m01_victory_02");
        BF_PlayOutroNow(&W, 0, vic2, t);
        CHECK(W.devPreview == 1 && W.devPreviewHold == 0 && W.mState == BM_VICT1 && W.f[0].anim == vic2,
              "OK Outro preview starts chosen outro with devPreviewHold=0");
        step_to(&W, t, 6000);
        CHECK(W.devPreview == 0 && W.mState == BM_FIGHT && W.mVisible[0] == 1 && W.mVisible[1] == 1,
              "OK Outro preview auto-returns cleanly to BM_FIGHT when finished");
        printf("[PASS] 2. Dev Menu P2 camera focus + live hold + OK full-screen preview verified\n");
    }

    // ------------------------------------------------------------------
    // 3. BLP6 persistent Dev Intro/Outro save/load & BLP5 -> BLP6 migration
    // ------------------------------------------------------------------
    {
        std::vector<u8> guiBuf, langBuf, texBuf, fBuf[3];
        CHECK(load_file("data/gui.bgui", guiBuf), "gui.bgui");
        CHECK(load_file("data/LangEnglish.blang", langBuf), "LangEnglish.blang");
        CHECK(load_file("data/guitex.bgt", texBuf), "guitex.bgt");
        const char* fPaths[3] = { "data/candara16.bfont", "data/candara20.bfont", "data/candara25.bfont" };
        BLFont fonts[3]; BLFontBank fbank; fbank.count = 3;
        std::vector<unsigned> fEnt[3];
        for (int i = 0; i < 3; ++i) {
            CHECK(load_file(fPaths[i], fBuf[i]), fPaths[i]);
            fEnt[i].resize(65536);
            CHECK(BLFont_Open(&fonts[i], fBuf[i].data(), (unsigned)fBuf[i].size(), fEnt[i].data()), "BLFont_Open");
            fbank.fonts[i] = &fonts[i];
        }
        BLGuiRes gui; CHECK(BLGuiRes_Open(&gui, guiBuf.data(), (unsigned)guiBuf.size()), "BLGuiRes_Open");
        BLLang lang;  CHECK(BLLang_Open(&lang, langBuf.data(), (unsigned)langBuf.size()), "BLLang_Open");
        BLGuiTexPack tex; CHECK(BLGT_OpenMem(&tex, texBuf.data(), (unsigned)texBuf.size(), c_alloc, c_free, 0, 8u * 1024u * 1024u) == 0, "BLGT_OpenMem");
        std::vector<u32> fb(320 * 240, 0);
        BLCanvas cv; BLC_Init(&cv, fb.data(), 320, 240, 480, 320, &fbank, c_alloc, c_free, 0);

        // 3a. BLP5 -> BLP6 migration preserves cpsOpt/sceneAnimOpt/custom Kick='0' and defaults devIntro/devOutro=0
        BLProfile blp5;
        BLApp_DefaultProfile(&blp5);
        blp5.magic = 0x35504C42u;
        blp5.cpsOpt = 2;
        blp5.sceneAnimOpt = 2;
        blp5.keyMap[BLACT_KICK] = '0'; // custom kick in BLP5 MUST NOT be overwritten!
        int blp5Len = (int)sizeof(BLProfile) - 60;
        BLApp appMig;
        BLApp_Init(&appMig, &cv, &tex, &gui, &lang, 0, &blp5, blp5Len, 100);
        CHECK(appMig.prof.magic == 0x36504C42u, "BLP5 migrates cleanly to BLP6");
        CHECK(appMig.prof.cpsOpt == 2 && appMig.prof.sceneAnimOpt == 2, "BLP5->BLP6 preserves cpsOpt & sceneAnimOpt");
        CHECK(appMig.prof.keyMap[BLACT_KICK] == '0', "BLP5->BLP6 preserves custom Kick key");
        CHECK(appMig.prof.devIntro[0][2] == 0 && appMig.prof.devOutro[1][10] == 0, "BLP5->BLP6 defaults Dev Intro/Outro to AUTO(0)");

        // 3b. BLP6 round-trip preserves devIntro & devOutro selections across restart
        appMig.prof.devIntro[0][2] = 3;   // Bruce 3 P1 Intro #3
        appMig.prof.devOutro[0][2] = 2;   // Bruce 3 P1 Outro #2
        appMig.prof.devIntro[1][4] = 2;   // Master P2 Intro #2
        appMig.prof.devOutro[1][4] = 5;   // Master P2 Outro #5
        BLProfile saved = appMig.prof;
        BLApp appReload;
        BLApp_Init(&appReload, &cv, &tex, &gui, &lang, 0, &saved, (int)sizeof(BLProfile), 200);
        CHECK(appReload.prof.magic == 0x36504C42u, "BLP6 reload magic OK");
        CHECK(appReload.prof.devIntro[0][2] == 3 && appReload.prof.devOutro[0][2] == 2, "BLP6 preserves P1 intro/outro");
        CHECK(appReload.prof.devIntro[1][4] == 2 && appReload.prof.devOutro[1][4] == 5, "BLP6 preserves P2 intro/outro");
        printf("[PASS] 3. BLP6 Dev Intro/Outro persistence & BLP5->BLP6 migration verified\n");
    }

    if (gFails) {
        printf("\nFAILED: %d check(s)\n", gFails);
        return 1;
    }
    printf("\nALL bl4v50_test CHECKS PASSED (0 failures)!\n");
    return 0;
}
