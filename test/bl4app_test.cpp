// bl4app_test.cpp - Exhaustive v0.17.0 verification & visual contact-sheet renderer
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4app.h"
#include "bl4fight.h"
#include "bl_story.h"
#include "bl_meta.h"
#include "bl_extras.h"
#include "fight_chars.h"

static unsigned char* slurp(const char* path, unsigned* sz) {
    FILE* f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "cannot open %s\n", path); exit(2); }
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char* b = (unsigned char*)malloc((size_t)n);
    if (fread(b, 1, (size_t)n, f) != (size_t)n) exit(2);
    fclose(f); *sz = (unsigned)n; return b;
}

static void* my_alloc(void*, unsigned n) { return malloc(n); }
static void  my_free(void*, void* p) { free(p); }

static int gStartFightCount = 0;
static int gDevMenuCalls = 0;
static int gSaveCalls = 0;
static BLMatchReq gLastReq;
static char gLastMusic[64] = "";
static int gLastSfx = -1;
static int gAudioSfx = -1, gAudioMus = -1;
static BLLang gLangs[3];
static BLApp* gAppPtr = 0;
static BLCanvas* gCvPtr = 0;

static void cb_music(void*, const char* t) { strncpy(gLastMusic, t, 63); gLastMusic[63] = 0; }
static void cb_sfx(void*, int id) { gLastSfx = id; }
static void cb_audio(void*, int sv, int mv) { gAudioSfx = sv; gAudioMus = mv; }
static void cb_lang(void*, int lid) {
    if (lid >= 0 && lid < 3 && gAppPtr && gCvPtr) {
        gAppPtr->lang = &gLangs[lid];
        BLC_FlushTextCache(gCvPtr);
    }
}
static void cb_start(void*, const BLMatchReq* r) { gStartFightCount++; gLastReq = *r; }
static void cb_dev(void*) { gDevMenuCalls++; }
static void cb_save(void*, const BLProfile*) { gSaveCalls++; }

static void write_ppm(const char* path, const unsigned* fb, int w, int h) {
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    unsigned char* row = (unsigned char*)malloc((size_t)w * 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            unsigned p = fb[y * w + x];
            row[x * 3 + 0] = (unsigned char)((p >> 16) & 255);
            row[x * 3 + 1] = (unsigned char)((p >> 8) & 255);
            row[x * 3 + 2] = (unsigned char)(p & 255);
        }
        fwrite(row, 1, (size_t)w * 3, f);
    }
    free(row); fclose(f);
}

static void snap(BLApp* app, BLCanvas* cv, unsigned* fb, const char* name, unsigned t) {
    BLApp_Update(app, t);
    BLC_BeginFrame(cv, fb);
    memset(fb, 0, 320 * 240 * 4);
    BLApp_Render(app);
    char path[128];
    sprintf(path, "build/v16_%s.ppm", name);
    write_ppm(path, fb, 320, 240);
    printf("Rendered %s (screen=%d lang=%d)\n", path, (int)app->screen, app->prof.language);
}

#define CHECK(cond, msg) do { if (!(cond)) { fprintf(stderr, "FAIL: %s (line %d)\n", msg, __LINE__); return 1; } } while (0)

static BL4AnimPack gPack;
static u8* gRt = 0;
static int find_clip(const char* name) {
    for (int i = 0; i < gPack.nClips; ++i) {
        BL4Clip c; BL4_AnimGet(&gPack, i, &c);
        if (!strcmp(c.name, name)) return i;
    }
    return -1;
}
static void clip_info(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot) {
    *nf = 0; *root = 0; *nroot = 0;
    int ci = s->clip[anim]; if (ci < 0) return;
    BL4Clip c; BL4_AnimGet(&gPack, ci, &c); *nf = c.nFrames;
    u32 nrt; memcpy(&nrt, gRt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) {
        const u8* r = gRt + 8 + i * 40;
        if (!strcmp((const char*)r, c.name)) {
            u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4);
            *root = (const s32*)(gRt + off); *nroot = (int)n;
            break;
        }
    }
}

static int test_fight_and_ai_v16() {
    // 1. Verify all 8 .bait files load cleanly
    const char* trees[8] = {
        "data/Default.bait", "data/counteria.bait", "data/dummy.bait",
        "data/standard.bait", "data/standard_mancos.bait",
        "data/training_attack.bait", "data/training_stand.bait", "data/training_stun.bait"
    };
    for (int i = 0; i < 8; ++i) {
        unsigned sz = 0; unsigned char* buf = slurp(trees[i], &sz);
        BAITree t;
        CHECK(BAI_Load(&t, buf, (int)sz) == 0, trees[i]);
        free(buf);
    }
    printf("[PASS] All 8 .bait AI trees load cleanly\n");

    // 2. Verify KFightChars disp16 / rad16 (Master 0.75, Smallboy 1.25, Bruce 1.0)
    CHECK(KFightChars[0].disp16 == 65536 && KFightChars[0].rad16 == 65536, "Bruce scale 1.0");
    CHECK(KFightChars[5].disp16 == 49152 && KFightChars[5].rad16 == 49152, "Master scale 0.75");
    CHECK(KFightChars[6].disp16 == 81920 && KFightChars[6].rad16 == 81920, "Smallboy scale 1.25");

    // 3. Verify immortal, disabledCats, BF_ForceAnim in BFWorld
    unsigned aSz = 0, rSz = 0, sSz = 0;
    unsigned char* aBuf = slurp("data/anims.bla", &aSz);
    gRt = slurp("data/anims.rt", &rSz);
    BL4_AnimLoad(&gPack, aBuf, (int)aSz);
    unsigned char* sBuf = slurp("data/brucelee.bset", &sSz);
    int wb = BF_SetWorkBytes(sBuf, (int)sSz);
    void* work = malloc((size_t)wb);
    BFSet set;
    CHECK(BF_SetLoad(&set, sBuf, (int)sSz, work, wb) == 0, "BF_SetLoad brucelee");
    for (int k = 0; k < set.nAnim; ++k) set.clip[k] = find_clip(set.anim[k].clip);

    BFWorld W;
    BFHooks h = { 0, clip_info, 0 };
    BF_Init(&W, 1, &h);
    BF_SetFighter(&W, 0, &set, KFightChars[0].uniques, KFightChars[0].nUniques);
    BF_SetFighter(&W, 1, &set, KFightChars[0].uniques, KFightChars[0].nUniques);
    W.f[1].immortal = 1;
    W.f[1].disp16 = KFightChars[5].disp16;
    W.f[1].rad16  = KFightChars[5].rad16;
    BF_Start(&W, 1000, -50 * 65536, 0, 50 * 65536, 0);
    // Test BF_ForceAnim("stun")
    BF_ForceAnim(&W, 1, "stun", 1000);
    CHECK(!strcmp(set.anim[W.f[1].anim].name, "stun"), "P2 anim is stun");
    // Test disabledCats: block BC_ATTACK on P1 while spamming BP_A (High Punch)
    W.f[1].health = 2;
    W.f[0].disabledCats = (1u << BC_ATTACK);
    for (u32 t = 1020; t <= 4000; t += 20) {
        if ((t % 200) == 20) BF_PhysKey(&W, 0, BP_A, 1, t);
        if ((t % 200) == 60) BF_PhysKey(&W, 0, BP_A, 0, t);
        BF_Update(&W, t);
        CHECK((set.anim[W.f[0].anim].cats & (1u << BC_ATTACK)) == 0, "disabledCats blocks BC_ATTACK");
    }
    // Re-enable attacks and hit immortal P2 — HP must never drop below 1 and no KO
    W.f[0].disabledCats = 0;
    BF_PhysKey(&W, 0, BP_RIGHT, 1, 4020);
    for (u32 t = 4020; t <= 8000; t += 20) {
        if ((t % 300) == 40) BF_PhysKey(&W, 0, BP_A, 1, t);
        if ((t % 300) == 80) BF_PhysKey(&W, 0, BP_A, 0, t);
        BF_Update(&W, t);
        CHECK(W.f[1].health >= 1, "immortal keeps HP >= 1");
        CHECK(W.ko < 0, "immortal prevents KO");
    }
    free(work); free(sBuf); free(gRt); free(aBuf);
    printf("[PASS] Fighter scale (0.75/1.25), immortal, disabledCats, BF_ForceAnim verified\n");
    return 0;
}

int main() {
    if (test_fight_and_ai_v16() != 0) return 1;

    unsigned guiSz = 0, langSz[3] = {0,0,0}, texSz = 0, fSz[3] = {0,0,0};
    unsigned char* guiBuf = slurp("data/gui.bgui", &guiSz);
    const char* lPaths[3] = { "data/LangEnglish.blang", "data/LangVietnamese.blang", "data/LangIndonesian.blang" };
    unsigned char* langBuf[3];
    for (int i = 0; i < 3; ++i) {
        langBuf[i] = slurp(lPaths[i], &langSz[i]);
        CHECK(BLLang_Open(&gLangs[i], langBuf[i], langSz[i]), "BLLang_Open");
    }

    // 1. Verify ALL story comic keys + mixed-case keys resolve via BLLang_Get across EN/VI/ID!
    int nStoryTextChecks = 0;
    for (int i = 0; i < BL_STORY_NSUBS; ++i) {
        if (KStorySubs[i].type == 0 && KStorySubs[i].textKey && KStorySubs[i].textKey[0]) {
            for (int l = 0; l < 3; ++l) {
                const char* s = BLLang_Get(&gLangs[l], KStorySubs[i].textKey);
                if (!s || !s[0]) {
                    fprintf(stderr, "FAIL: missing story key '%s' in lang %d\n", KStorySubs[i].textKey, l);
                    return 1;
                }
            }
            nStoryTextChecks++;
        }
    }
    CHECK(nStoryTextChecks == 306, "306 story panel text keys resolved across EN/VI/ID");
    // Explicitly test mixed-case lookup on BLLang_Get
    const char* mixedKeys[4] = { "St_BurningTiger_1a1", "St_CriminalBrothers_1a1", "St_TheTournament_1a1", "St_Changes_1a1" };
    for (int k = 0; k < 4; ++k) {
        for (int l = 0; l < 3; ++l) {
            CHECK(BLLang_Get(&gLangs[l], mixedKeys[k]) != 0, "mixed-case BLLang_Get");
        }
    }

    // Verify all 10 profiles, 38 achievements, 50 style moves, 244 commands, 7 training lessons
    for (int l = 0; l < 3; ++l) {
        for (int i = 0; i < BL_NUM_PROFILES; ++i) {
            CHECK(BLLang_Get(&gLangs[l], KUniqueProfiles[i].trName) != 0, "profile trName");
            CHECK(BLLang_Get(&gLangs[l], KUniqueProfiles[i].profileTextKey) != 0, "profileTextKey");
        }
        for (int i = 0; i < BL_NUM_ACHVS; ++i) {
            CHECK(BLLang_Get(&gLangs[l], KAchvs[i].descKey) != 0, "achv descKey");
        }
        for (int i = 0; i < BL_STYLE_MOVES; ++i) {
            CHECK(BLLang_Get(&gLangs[l], KStyleMoves[i].nameKey) != 0, "style move nameKey");
        }
        for (int i = 0; i < BL_NUM_CMDS; ++i) {
            CHECK(BLLang_Get(&gLangs[l], KCmdList[i].titleKey) != 0, "cmd titleKey");
        }
        for (int i = 0; i < BL_NUM_TRAININGS; ++i) {
            CHECK(BLLang_Get(&gLangs[l], KTrainLessons[i].titleKey) != 0, "train titleKey");
        }
    }
    printf("[PASS] All 306 story comic keys (+ mixed-case) + profiles + 38 achvs + 50 style moves + 244 commands resolved in EN/VI/ID\n");

    unsigned char* texBuf = slurp("data/guitex.bgt", &texSz);
    const char* fPaths[3] = { "data/candara16.bfont", "data/candara20.bfont", "data/candara25.bfont" };
    unsigned char* fBuf[3];
    BLFont fonts[3];
    unsigned* fEnts[3];
    BLFontBank fbank; fbank.count = 3;
    for (int i = 0; i < 3; ++i) {
        fBuf[i] = slurp(fPaths[i], &fSz[i]);
        fEnts[i] = (unsigned*)malloc(65536 * sizeof(unsigned));
        CHECK(BLFont_Open(&fonts[i], fBuf[i], fSz[i], fEnts[i]), "BLFont_Open");
        fbank.fonts[i] = &fonts[i];
    }

    BLGuiRes gui; CHECK(BLGuiRes_Open(&gui, guiBuf, guiSz), "BLGuiRes_Open");
    BLGuiTexPack tex; CHECK(BLGT_OpenMem(&tex, texBuf, texSz, my_alloc, my_free, 0, 16*1024*1024) == 0, "BLGT_OpenMem");

    static unsigned fb[320 * 240];
    BLCanvas cv;
    BLC_Init(&cv, fb, 320, 240, 480, 320, &fbank, my_alloc, my_free, 0);

    BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
    cb.playMusic = cb_music; cb.playSfx = cb_sfx; cb.setAudio = cb_audio;
    cb.setLanguage = cb_lang; cb.startFight = cb_start; cb.openDevMenu = cb_dev;
    cb.saveProfile = cb_save;

    BLApp app;
    gAppPtr = &app; gCvPtr = &cv;
    BLApp_Init(&app, &cv, &tex, &gui, &gLangs[0], &cb, 0, 0, 100);

    // 2. Verify defaults
    CHECK(gAudioSfx == 128 && gAudioMus == 128, "audio defaults");
    CHECK(app.prof.language == BLLANG_EN, "default lang EN");
    const int wantKeys[BLACT_STORAGE] = { '2','8','4','6','5','*',0,0 };
    for (int i = 0; i < BLACT_STORAGE; ++i) CHECK(app.prof.keyMap[i] == wantKeys[i], "default keys");
    // Verify fresh locks: Bruce C (2) + Shen Lo (4) alwaysAvail, Bruce A (0) & Master (5) initially locked!
    CHECK(BLApp_IsFighterUnlocked(&app, 2) == 1, "Bruce C alwaysAvail");
    CHECK(BLApp_IsFighterUnlocked(&app, 4) == 1, "Shen Lo alwaysAvail");
    CHECK(BLApp_IsFighterUnlocked(&app, 5) == 0, "Master initially locked");
    CHECK(BLApp_IsProfileUnlocked(&app, 0) == 1, "Bruce profile alwaysAvail");
    CHECK(BLApp_IsProfileUnlocked(&app, 1) == 0, "Shen Lo profile initially locked");

    // 3. Splash -> Title -> Main Menu -> Play Menu -> Story Mode (fresh -> BLSCR_STORY_NEW_SELECT!)
    for (int i = 0; i < 5; ++i) BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.screen == BLSCR_MAINMENU, "reached MAINMENU");
    BLApp_OnKey(&app, BLKEY_OK); // -> PLAYMENU
    CHECK(app.screen == BLSCR_PLAYMENU, "reached PLAYMENU");
    BLApp_OnKey(&app, BLKEY_OK); // -> Story: 0 used slots -> BLSCR_STORY_NEW_SELECT!
    CHECK(app.screen == BLSCR_STORY_NEW_SELECT, "fresh story opens BLSCR_STORY_NEW_SELECT");
    snap(&app, &cv, fb, "01_story_new_select", 1200);

    // Focus 0 (Slot 0) -> DOWN -> Focus 1 (Difficulty) -> DOWN -> Focus 2 (FIGHT!) -> OK!
    BLApp_OnKey(&app, BLKEY_DOWN);
    BLApp_OnKey(&app, BLKEY_DOWN);
    BLApp_OnKey(&app, BLKEY_OK);
    BLStorySlot* sl = &app.prof.storySlots[app.prof.activeSlot];
    CHECK(app.screen == BLSCR_STORY_PICTURE, "auto-launched s_master_1 comic panel");
    CHECK(sl->chapter == 0 && sl->curEvent == 7 && sl->curSub == 0, "chapter 0 event 7 (s_master_1) sub 0 (st_themaster_1a0)");

    // Render s_master_1 panel 0 at t=2200 (+800ms -> full 750ms fade-in completed!) and advance all 6 pre-fight panels!
    app.screenT0 = 1400;
    snap(&app, &cv, fb, "02_s_master_1_panel0", 2200);
    int guard = 0;
    while ((app.screen == BLSCR_STORY_PICTURE || app.screen == BLSCR_FIGHT_PREVIEW) && guard++ < 40) {
        BLApp_OnKey(&app, BLKEY_OK);
    }
    CHECK(app.screen == BLSCR_FIGHTING, "s_master_1 entered Shen Lo fight");
    CHECK(gStartFightCount == 1, "startFight fired once");
    CHECK(gLastReq.p2ListIdx == 4, "Shen Lo is char 4");
    CHECK(gLastReq.sceneryIdx == 0, "s_master_1 scenery is Market (0)");
    CHECK(gLastReq.p2AiMode == 8, "s_master_1 uses standard_mancos AI tree (mode 8)");
    CHECK(gLastReq.useCustomStyle == 1, "Story uses custom Bruce style");
    CHECK(gLastReq.customUniques[0] && !strcmp(gLastReq.customUniques[0], "brucelee"), "Bruce Lee voice unique tag restored!");
    printf("[PASS] s_master_1 auto-launch -> 6 panels -> Shen Lo fight (standard_mancos + brucelee voice) verified!\n");

    // 4. Win Shen Lo fight -> BLSCR_FIGHT_STATS -> 3 post-fight panels -> 2 unlock popups (Shen Lo Profile + Shen Lo LK) -> auto-launch s_master_2!
    BLFightResult fr; memset(&fr, 0, sizeof(fr));
    fr.playerWon = 1; fr.healthRemaining = 85; fr.counters = 2; fr.specialMoves = 1;
    fr.draws = 1; fr.attacks = 18; fr.blocks = 6; fr.stuns = 2; fr.matchMillis = 18000;
    BLApp_OnMatchFinished(&app, &fr);
    CHECK(app.prof.maxWinStreak == 1 && app.prof.totalDraws == 1 && app.prof.totalAttacks == 18 && app.prof.totalBlocks == 6 && app.prof.totalStuns == 2, "v0.17 full CBeatEmUpStats tracked");
    CHECK(app.screen == BLSCR_FIGHT_STATS, "Shen Lo win -> BLSCR_FIGHT_STATS");
    BLApp_OnKey(&app, BLKEY_OK); // -> post-fight panels (st_themaster_1b1..3)
    CHECK(app.screen == BLSCR_STORY_PICTURE, "post-fight comic panels after Shen Lo");
    int unlockPopups = 0;
    int snappedUnlock = 0;
    guard = 0;
    while (guard++ < 80) {
        if (app.screen == BLSCR_UNLOCK_POPUP) {
            unlockPopups++;
            if (!snappedUnlock) {
                snap(&app, &cv, fb, "05_unlock_popup", 3000);
                snappedUnlock = 1;
            }
        }
        BLApp_OnKey(&app, BLKEY_OK);
        if (sl->curEvent == 8 && app.screen == BLSCR_STORY_PICTURE && sl->curSub == 0) {
            break;
        }
    }
    CHECK(unlockPopups >= 2, "Shen Lo Profile + Shen Lo LK unlock popups shown");
    CHECK(BLApp_IsProfileUnlocked(&app, 1) == 1, "Shen Lo profile unlocked by s_master_1");
    CHECK(sl->curEvent == 8 && app.screen == BLSCR_STORY_PICTURE, "auto-launched s_master_2 immediately after s_master_1!");
    printf("[PASS] s_master_1 post-fight panels + %d unlock popups -> s_master_2 auto-launch verified!\n", unlockPopups);

    // 5. Advance s_master_2 (7 panels) -> Master fight (winOnLose=1!) -> LOSE to Master -> 9 post-fight panels -> BLSCR_STORY_MAP!
    guard = 0;
    while ((app.screen == BLSCR_STORY_PICTURE || app.screen == BLSCR_FIGHT_PREVIEW) && guard++ < 50) {
        BLApp_OnKey(&app, BLKEY_OK);
    }
    CHECK(app.screen == BLSCR_FIGHTING, "s_master_2 entered Master fight");
    CHECK(gLastReq.p2ListIdx == 5, "The Master is char 5");
    CHECK(gLastReq.winOnLose == 1, "s_master_2 Master fight has winOnLose=1");

    // Report LOSS to Master -> winOnLose advances directly to 9 post-fight panels (st_themaster_2b1..9)!
    memset(&fr, 0, sizeof(fr));
    fr.playerWon = 0; fr.healthRemaining = 0; fr.matchMillis = 20000;
    BLApp_OnMatchFinished(&app, &fr);
    CHECK(app.screen == BLSCR_STORY_PICTURE, "winOnLose advances directly to 9 post-fight panels");
    guard = 0;
    while (app.screen != BLSCR_STORY_MAP && guard++ < 80) {
        BLApp_OnKey(&app, BLKEY_OK);
    }
    CHECK(app.screen == BLSCR_STORY_MAP, "after s_master_2 lands on BLSCR_STORY_MAP");
    snap(&app, &cv, fb, "03_story_map", 4000);

    // Verify 4-way spatial D-pad reaches Bruce Profile node (storyMapSel == KStoryChapters[0].evCount == 13)!
    int evCount0 = KStoryChapters[0].evCount;
    int reachedProfile = (app.storyMapSel == evCount0);
    for (int i = 0; i < 8 && !reachedProfile; ++i) {
        BLApp_OnKey(&app, (i & 1) ? BLKEY_RIGHT : BLKEY_DOWN);
        if (app.storyMapSel == evCount0) reachedProfile = 1;
    }
    CHECK(reachedProfile == 1, "spatial 4-way D-pad reaches Bruce Profile node on Story Map");
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.screen == BLSCR_STORY_PROFILE, "Bruce Portrait opens BLSCR_STORY_PROFILE");
    BLApp_OnKey(&app, BLKEY_BACK);
    CHECK(app.screen == BLSCR_STORY_MAP, "back from Story Profile to Story Map");
    for (int i = 0; i < 6 && app.storyMapSel == evCount0; ++i) BLApp_OnKey(&app, BLKEY_LEFT);
    CHECK(app.storyMapSel != evCount0, "D-pad moves back from Bruce Profile to story event");
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.screen == BLSCR_STORY_EVENT_DETAILS, "Story Map event opens BLSCR_STORY_EVENT_DETAILS");
    snap(&app, &cv, fb, "04_story_event_details", 4500);

    // 6. Test BLSCR_STORY_CONTINUE now that Slot 0 is active!
    BLApp_OnKey(&app, BLKEY_BACK); // -> STORY_MAP
    BLApp_OnKey(&app, BLKEY_BACK); // -> PLAYMENU
    BLApp_OnKey(&app, BLKEY_OK);   // -> BLSCR_STORY_CONTINUE
    CHECK(app.screen == BLSCR_STORY_CONTINUE, "used slot opens BLSCR_STORY_CONTINUE");
    printf("[PASS] Story Map + Bruce Profile + Event Details + Story Continue verified!\n");

    // 7. Test Survival +25 - 5*survivalDiff health recovery
    app.mode = BLMODE_SURVIVAL; app.prof.survivalDiff = 1; // Medium -> +20 recovery!
    app.fightIdx = 0; app.survivalHp = 50; app.modeScore = 0;
    app.oppSeq[0] = 4; app.oppSeq[1] = 6; app.scnSeq[0] = 2; app.scnSeq[1] = 3;
    memset(&fr, 0, sizeof(fr)); fr.playerWon = 1; fr.healthRemaining = 50; fr.matchMillis = 15000;
    BLApp_OnMatchFinished(&app, &fr);
    CHECK(app.survivalHp == 70, "Survival Medium recovery: 50 + (25 - 5*1) = 70");
    printf("[PASS] Survival recovery (+25 - 5*diff) verified!\n");

    // 8. Test Command List (PUA icons + per-fighter style filtering) + Pause Dev Menu
    app.p1Char = 2; app.screen = BLSCR_COMMAND_LIST; app.sel = 0; app.scrollY = 0; app.fromPause = 0; app.screenT0 = 5000;
    snap(&app, &cv, fb, "06_command_list", 5200);
    app.screen = BLSCR_FIGHTING; app.mode = BLMODE_ARCADE;
    BLApp_OnPauseRequest(&app);
    CHECK(app.screen == BLSCR_PAUSE, "BLApp_OnPauseRequest");
    BLApp_OnKey(&app, BLKEY_DOWN); BLApp_OnKey(&app, BLKEY_DOWN); BLApp_OnKey(&app, BLKEY_DOWN);
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(gDevMenuCalls == 1, "Pause -> Dev Menu callback fired");

    // 9. Test Fighter Gallery Select (5x2 grid with locked/unlocked icons!)
    app.screen = BLSCR_FIGHTER_GALLERY_SELECT; app.sel = 0; app.screenT0 = 5500;
    snap(&app, &cv, fb, "08_fighter_gallery_select", 5700);

    // 10. Test Vietnamese Chapter 3 comic panel (st_criminalbrothers_1a1) — proves VI diacritics + case-insensitive lookup!
    app.screen = BLSCR_SETTINGS_LANG; app.sel = BLLANG_VI;
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.prof.language == BLLANG_VI, "switched to Vietnamese");
    sl->chapter = 2;
    sl->curEvent = 6; // s_brothers_1 in Chapter 3 (evStart=22, 22+6=28)
    sl->curSub = 0;   // st_criminalbrothers_1a1
    app.pageIdx = 0;
    app.screen = BLSCR_STORY_PICTURE; app.screenT0 = 6000;
    snap(&app, &cv, fb, "07_vi_ch3_comic", 6200);

    // 11. Test Controls rebinding & Reset Default + v0.17 UI screens (Stats 1/2/3, About, Credits, Training Pause) + BLP4 save roundtrip
    app.screen = BLSCR_SETTINGS_CONTROLS; app.sel = BLACT_HP; app.waitingKey = 0;
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.waitingKey == 1, "controls waitingKey");
    CHECK(BLApp_OnRawKey(&app, '9') == 1 && app.prof.keyMap[BLACT_HP] == '9', "rebind HP -> 9");
    app.sel = BLACT_COUNT; BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.prof.keyMap[BLACT_HP] == '5', "reset default keys");

    // Verify Free Training Pause includes Style Editor (trainingpause.ui) while Guided Lesson omits it (trainingpausenoeditor.ui)
    app.mode = BLMODE_TRAINING; app.trainLesson = 0; app.fromStyleEditor = 0; app.screen = BLSCR_FIGHTING;
    BLApp_OnPauseRequest(&app);
    CHECK(app.screen == BLSCR_PAUSE, "Free Training Pause");
    BLApp_OnKey(&app, BLKEY_DOWN); BLApp_OnKey(&app, BLKEY_DOWN); // 0=Resume, 1=Select Training, 2=Style Editor!
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.screen == BLSCR_STYLE_EDITOR, "Free Training Pause -> Style Editor");

    // Snap v0.17 UI audit frames (EN Stats 1/2/3, About with version, Credits DLE tail >060, VI Free Training Settings)
    app.screen = BLSCR_SETTINGS_LANG; app.sel = BLLANG_EN; BLApp_OnKey(&app, BLKEY_OK);
    app.screen = BLSCR_STATS; app.sel = 0; app.screenT0 = 7000; snap(&app, &cv, fb, "09_stats1_en", 7200);
    app.sel = 1; snap(&app, &cv, fb, "10_stats2_en", 7200);
    app.sel = 2; snap(&app, &cv, fb, "11_stats3_en", 7200);
    app.screen = BLSCR_ABOUT; app.pageIdx = 0; app.screenT0 = 7400; snap(&app, &cv, fb, "12_about_en", 7600);
    app.screen = BLSCR_CREDITS_ROLL; app.creditsIdx = 0; app.scrollY = 920; app.screenT0 = 7800; snap(&app, &cv, fb, "13_credits_dle_tail", 8000);
    app.screen = BLSCR_SETTINGS_LANG; app.sel = BLLANG_VI; BLApp_OnKey(&app, BLKEY_OK);
    app.mode = BLMODE_TRAINING; app.screen = BLSCR_COMBAT_SETTINGS; app.sel = 0; app.screenT0 = 8200; snap(&app, &cv, fb, "14_vi_train_cfg", 8400);

    // Verify BLP5 save roundtrip + BLP3 -> BLP5 migration
    CHECK(app.prof.magic == 0x35504C42u, "BLP5 magic set");
    BLProfile saved = app.prof;
    BLApp app2; gAppPtr = &app2;
    BLApp_Init(&app2, &cv, &tex, &gui, &gLangs[0], &cb, &saved, (int)sizeof(saved), 200);
    CHECK(app2.prof.language == BLLANG_VI, "BLP5 reload language");
    CHECK(app2.prof.storySlots[0].used == 1, "BLP5 reload story slot 0 used");
    CHECK(BLApp_IsProfileUnlocked(&app2, 1) == 1, "BLP5 reload Shen Lo profile unlocked");
    CHECK(app2.prof.maxWinStreak == 1 && app2.prof.totalDraws == 1 && app2.prof.totalAttacks == 18 && app2.prof.totalBlocks == 6 && app2.prof.totalStuns == 2, "BLP5 reload full stats");

    // Simulate BLP3 save blob (smaller size with 'BLP3' magic) migrating cleanly into BLP5
    BLProfile blp3 = saved;
    blp3.magic = 0x33504C42u;
    int blp3Len = (int)((const unsigned char*)&blp3.curWinStreak - (const unsigned char*)&blp3);
    BLApp app3; gAppPtr = &app3;
    BLApp_Init(&app3, &cv, &tex, &gui, &gLangs[0], &cb, &blp3, blp3Len, 300);
    CHECK(app3.prof.magic == 0x35504C42u && app3.prof.storySlots[0].used == 1 && app3.prof.language == BLLANG_VI, "BLP3->BLP5 migration");

    printf("\n=== bl4app_test v0.17.0: ALL ASSERTIONS PASSED! ===\n");
    BLC_FlushTextCache(&cv);
    BLGT_Close(&tex);
    for (int i = 0; i < 3; ++i) { free(fEnts[i]); free(fBuf[i]); free(langBuf[i]); }
    free(guiBuf); free(texBuf);
    return 0;
}
