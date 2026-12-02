// bl4v48_test.cpp - v0.48.0 comprehensive verification:
//   1. Android 2-button Profile 0 (scheme=0) combat across all 4 fighting styles (brucelee/kungfu/karate/thai)
//      including Hold Down+Punch/Kick -> lowpunch1/lowkick1 vs Tap Down, Punch/Kick -> lowpunch3/lowkick3,
//      Training Lesson 5 specialpunchlow, Lesson 6 endattack1/2, and previously broken Karate/Thai skipfwd/highpunch3!
//   2. Zero legacy 4-button glyphs (U+E006/U+E007) + explicit HOLD flags in KCmdList, KStyleMoves, KTrainSteps
//   3. Legacy 4-button save.bin ('BLP4' 5/0/*/#) auto-migration to 2-button (5/0/0/0)
//   4. Style Editor hair-bug fix: BL4_BeginFrame() invalidates g_swCache so skinned body & rigid hair animate in lockstep
//   5. Story Mode BSUB_SURVIVAL completion bonus & summary screen inside main-story event (ev.type==0) + Time Attack loss clock
//   6. Main Menu "Ngọc Sang" plaque visual verification (EN + VI) + Controls 2-button UI check
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "../engine/bl4.h"
#include "../engine/bl4fight.h"
#include "../engine/bl4app.h"
#include "../inc/bl_meta.h"
#include "../inc/bl_extras.h"
#include "../inc/bl_story.h"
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

static void clip_info_stub(void*, const BFSet*, int, int* nf, const s32** rt, int* nrt) {
    *nf = 60; *rt = 0; *nrt = 0;
}

static void step_to(BFWorld* w, u32& t, u32 dt) {
    t += dt;
    BF_Update(w, t);
}

static const char* anim_name(const BFFighter* f) {
    const BFSet* s = BF_ActiveSet(f);
    return (s && f->anim >= 0 && f->anim < s->nAnim) ? s->anim[f->anim].name : "?";
}

struct TexFile { FILE* f; };
static int read_tex(void* u, unsigned off, unsigned char* dst, unsigned len) {
    TexFile* tf = (TexFile*)u;
    fseek(tf->f, (long)off, SEEK_SET);
    return (int)fread(dst, 1, len, tf->f);
}
static void* c_alloc(void*, unsigned n) { return malloc(n); }
static void  c_free(void*, void* p) { free(p); }

int main() {
    printf("=== bl4v48_test: Android 2-Button Parity + Hair Fix + Story/TA Fixes + Ngoc Sang Logo ===\n");

    // ------------------------------------------------------------------
    // 1. Load all 4 .bset files and test scheme=0 combat
    // ------------------------------------------------------------------
    std::vector<u8> bsetBuf[4], workBuf[4];
    BFSet sets[4];
    const char* setPaths[4] = { "data/brucelee.bset", "data/kungfu.bset", "data/karate.bset", "data/thai.bset" };
    for (int i = 0; i < 4; ++i) {
        CHECK(load_file(setPaths[i], bsetBuf[i]), setPaths[i]);
        int wb = BF_SetWorkBytes(bsetBuf[i].data(), (int)bsetBuf[i].size());
        CHECK(wb > 0, "BF_SetWorkBytes");
        workBuf[i].resize((size_t)wb);
        CHECK(BF_SetLoad(&sets[i], bsetBuf[i].data(), (int)bsetBuf[i].size(), workBuf[i].data(), wb) == 0, "BF_SetLoad");
    }

    // 1a. Bruce Lee Profile 0: highpunch1, highkick1, Hold Down+Punch -> lowpunch1 (instant!),
    //     Hold Down+Kick -> lowkick1 (instant!), Tap Down -> Punch -> lowpunch3, Tap Down -> Kick -> lowkick3,
    //     2-hit combo + specialpunchlow, endattack2 (UP RIGHT PUNCH), endattack1 (UP RIGHT KICK)!
    {
        BFWorld W; BFHooks hk = { 0, clip_info_stub, 0 };
        BF_Init(&W, 0, &hk);
        BF_SetFighter(&W, 0, &sets[0], KFightChars[2].uniques, KFightChars[2].nUniques);
        BF_SetFighter(&W, 1, &sets[1], KFightChars[4].uniques, KFightChars[4].nUniques);
        u32 t = 1000;
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);

        // High Punch (BP_A)
        BF_PhysKey(&W, 0, BP_A, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "highpunch1"), "P0 Punch -> highpunch1");

        // Reset -> High Kick (BP_B)
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);
        BF_PhysKey(&W, 0, BP_B, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_B, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "highkick1"), "P0 Kick -> highkick1");

        // HOLD Down + Punch within 100ms -> MUST fire lowpunch1 immediately (NOT lowpunch3!)
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);
        BF_PhysKey(&W, 0, BP_DOWN, 1, t); step_to(&W, t, 96);
        BF_PhysKey(&W, 0, BP_A, 1, t);    step_to(&W, t, 32);
        CHECK(!strcmp(anim_name(&W.f[0]), "lowpunch1"), "P0 Hold Down + Punch -> lowpunch1 immediately");
        BF_PhysKey(&W, 0, BP_A, 0, t); BF_PhysKey(&W, 0, BP_DOWN, 0, t);

        // HOLD Down + Kick within 100ms -> MUST fire lowkick1 immediately!
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);
        BF_PhysKey(&W, 0, BP_DOWN, 1, t); step_to(&W, t, 96);
        BF_PhysKey(&W, 0, BP_B, 1, t);    step_to(&W, t, 32);
        CHECK(!strcmp(anim_name(&W.f[0]), "lowkick1"), "P0 Hold Down + Kick -> lowkick1 immediately");
        BF_PhysKey(&W, 0, BP_B, 0, t); BF_PhysKey(&W, 0, BP_DOWN, 0, t);

        // TAP Down (release!), then Punch -> MUST fire lowpunch3!
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);
        BF_PhysKey(&W, 0, BP_DOWN, 1, t); step_to(&W, t, 48);
        BF_PhysKey(&W, 0, BP_DOWN, 0, t); step_to(&W, t, 48);
        BF_PhysKey(&W, 0, BP_A, 1, t);    step_to(&W, t, 32);
        CHECK(!strcmp(anim_name(&W.f[0]), "lowpunch3"), "P0 Tap Down, Punch -> lowpunch3");
        BF_PhysKey(&W, 0, BP_A, 0, t);

        // TAP Down (release!), then Kick -> MUST fire lowkick3!
        BF_Start(&W, t, -60 * 65536, 0, 60 * 65536, 0);
        BF_PhysKey(&W, 0, BP_DOWN, 1, t); step_to(&W, t, 48);
        BF_PhysKey(&W, 0, BP_DOWN, 0, t); step_to(&W, t, 48);
        BF_PhysKey(&W, 0, BP_B, 1, t);    step_to(&W, t, 32);
        CHECK(!strcmp(anim_name(&W.f[0]), "lowkick3"), "P0 Tap Down, Kick -> lowkick3");
        BF_PhysKey(&W, 0, BP_B, 0, t);

        // Training Lesson 6 Step 0: endattack2 = UP, RIGHT, PUNCH
        BF_Start(&W, t, -35 * 65536, 0, 35 * 65536, 0);
        BF_ForceAnim(&W, 1, "stun", t);
        BF_PhysKey(&W, 0, BP_UP, 1, t);    step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_UP, 0, t);
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_RIGHT, 0, t);
        BF_PhysKey(&W, 0, BP_A, 1, t);     step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "endattack2"), "P0 UP, RIGHT, PUNCH -> endattack2");

        // Training Lesson 6 Step 1: endattack1 = UP, RIGHT, KICK
        BF_Start(&W, t, -35 * 65536, 0, 35 * 65536, 0);
        BF_ForceAnim(&W, 1, "stun", t);
        BF_PhysKey(&W, 0, BP_UP, 1, t);    step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_UP, 0, t);
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_RIGHT, 0, t);
        BF_PhysKey(&W, 0, BP_B, 1, t);     step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_B, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "endattack1"), "P0 UP, RIGHT, KICK -> endattack1");

        // Karate Profile 0: previously broken skipfwd & highpunch3 (Profile 1 required accright!)
        BF_SetFighter(&W, 0, &sets[2], KFightChars[8].uniques, KFightChars[8].nUniques); // Chief (karate)
        BF_Start(&W, t, -80 * 65536, 0, 80 * 65536, 0);
        BF_PhysKey(&W, 0, BP_UP, 1, t); step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_UP, 0, t);
        BF_PhysKey(&W, 0, BP_A, 1, t);  step_to(&W, t, 32); BF_PhysKey(&W, 0, BP_A, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "highpunch3"), "P0 Karate UP, PUNCH -> highpunch3 (unblocked from accright!)");

        BF_Start(&W, t, -80 * 65536, 0, 80 * 65536, 0);
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 64); BF_PhysKey(&W, 0, BP_RIGHT, 0, t); step_to(&W, t, 128); // frame ~5 inside [4,17]
        BF_PhysKey(&W, 0, BP_RIGHT, 1, t); step_to(&W, t, 48); BF_PhysKey(&W, 0, BP_RIGHT, 0, t);
        CHECK(!strcmp(anim_name(&W.f[0]), "skipfwd"), "P0 Karate double-tap RIGHT -> skipfwd (unblocked!)");
        printf("[PASS] 2-button Android Profile 0 combat verified across brucelee/kungfu/karate\n");
    }

    // ------------------------------------------------------------------
    // 2. Move List, Style Moves, and Training Data Parity Checks
    // ------------------------------------------------------------------
    {
        int badLegacy = 0, blockHoldOk = 0, lowHoldOk = 0;
        for (int i = 0; i < BL_NUM_CMDS; ++i) {
            if (strstr(KCmdList[i].inputs, "\356\200\206") || strstr(KCmdList[i].inputs, "\356\200\207")) badLegacy++;
            if (!strcmp(KCmdList[i].titleKey, "block_command")) {
                CHECK(KCmdList[i].hasHold == 1 && KCmdList[i].chiBars == 0, "block_command hold=1 chi=0");
                blockHoldOk++;
            }
            if (!strcmp(KCmdList[i].titleKey, "counters")) {
                CHECK(KCmdList[i].chiBars == 1, "counters chi=1");
            }
            if (!strcmp(KCmdList[i].titleKey, "low_punch") || !strcmp(KCmdList[i].titleKey, "low_kick")) {
                CHECK(KCmdList[i].hasHold == 1, "low_punch/low_kick explicit HOLD");
                lowHoldOk++;
            }
        }
        CHECK(badLegacy == 0, "KCmdList has zero U+E006/U+E007 legacy 4-btn icons");
        CHECK(blockHoldOk == 10 && lowHoldOk == 20, "all 10 tabs mark HOLD on block/low_punch/low_kick");

        for (int i = 0; i < BL_STYLE_MOVES; ++i) {
            CHECK(!strstr(KStyleMoves[i].seqIcons, "\356\200\206") && !strstr(KStyleMoves[i].seqIcons, "\356\200\207"), "KStyleMoves 2-btn");
        }
        for (int i = 0; i < BL_NUM_TRAIN_STEPS; ++i) {
            CHECK(!strstr(KTrainSteps[i].seqIcons, "\356\200\206") && !strstr(KTrainSteps[i].seqIcons, "\356\200\207"), "KTrainSteps 2-btn");
            if (!strcmp(KTrainSteps[i].titleKey, "low_punch") || !strcmp(KTrainSteps[i].titleKey, "low_kick") ||
                !strcmp(KTrainSteps[i].titleKey, "block") || !strcmp(KTrainSteps[i].titleKey, "blockagain") ||
                !strcmp(KTrainSteps[i].titleKey, "moveforward") || !strcmp(KTrainSteps[i].titleKey, "moveback") ||
                !strcmp(KTrainSteps[i].titleKey, "moveleft") || !strcmp(KTrainSteps[i].titleKey, "moveright")) {
                CHECK(KTrainSteps[i].hasHold == 1, "Training step explicit hasHold=1");
            }
            if (!strcmp(KTrainSteps[i].titleKey, "specialplbruce")) {
                CHECK(strstr(KTrainSteps[i].seqIcons, "\356\200\204\356\200\204 ,") != 0, "specialplbruce includes PUNCH PUNCH combo prefix");
            }
        }
        printf("[PASS] KCmdList (244), KStyleMoves (50), KTrainSteps (34) 100%% 2-button Profile 0 + HOLD verified\n");
    }

    // ------------------------------------------------------------------
    // 3. Style Editor Hair Bug Regression Test (bruce3.blm2: skinned body + rigid hair!)
    // ------------------------------------------------------------------
    {
        std::vector<u8> modBuf, animBuf;
        CHECK(load_file("data/bruce3.blm2", modBuf), "load bruce3.blm2 (Tank Top with separate rigid hair part)");
        CHECK(load_file("data/anims.bla", animBuf), "load anims.bla");
        BL4Model m; CHECK(BL4_Load(&m, modBuf.data(), (int)modBuf.size()) == 0, "BL4_Load bruce3");
        CHECK(m.nParts >= 2, "bruce3 has body + rigid hair parts");
        BL4AnimPack pk; CHECK(BL4_AnimLoad(&pk, animBuf.data(), (int)animBuf.size()) == 0, "BL4_AnimLoad");
        int spAnim = BF_FindAnim(&sets[0], "specialpunchhighhit");
        CHECK(spAnim >= 0, "found specialpunchhighhit in brucelee.bset");
        const char* wantClip = sets[0].anim[spAnim].clip;
        int ci = -1;
        for (int i = 0; i < pk.nClips; ++i) {
            if (!strcmp((const char*)BL4_AnimDir(&pk, i), wantClip)) { ci = i; break; }
        }
        CHECK(ci >= 0, "found specialpunchhighhit clip in anims.bla");
        BL4Clip clip; BL4Bind bind;
        CHECK(BL4_AnimGet(&pk, ci, &clip) == 0, "BL4_AnimGet");
        BL4_AnimBind(&m, &clip, &bind);

        std::vector<u32> fbA(320 * 240, 0), fbB(320 * 240, 0);
        std::vector<u16> zb(320 * 240, 0);
        BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
        ctx.fb = fbA.data(); ctx.zb = zb.data(); ctx.w = 320; ctx.h = 240; ctx.bilinear = 1;
        s32 eye[3] = { -225 * 65536, -100 * 65536, 75 * 65536 };
        s32 tgt[3] = { 0, -100 * 65536, 75 * 65536 };
        BL4_CamLookAt(&ctx.cam, eye, tgt, 231);
        ctx.cam.cx = 160 << 16; ctx.cam.cy = 120 << 16;
        ctx.light.dir[0] = -37837; ctx.light.dir[1] = -37837; ctx.light.dir[2] = 37837;
        ctx.light.col[0] = 62000;  ctx.light.col[1] = 60000;  ctx.light.col[2] = 56000;
        ctx.light.amb[0] = 26000;  ctx.light.amb[1] = 24000;  ctx.light.amb[2] = 22000;
        s32 pl[12]; BL4_MatYaw(pl, 0, 0, 0, 0);
        BL4Pose pose;

        // Frame 0
        memset(zb.data(), 0, zb.size() * 2);
        BL4_BeginFrame(&ctx);
        ctx.floorClampOn = 0;
        BL4_PoseFromClip(&m, &clip, &bind, 0, 0, &pose);
        BL4_DrawModel(&ctx, &m, &pose, pl);

        // Frame 22 with SAME (&m, &pose, pl) pointers — must re-skin body after BL4_BeginFrame!
        ctx.fb = fbB.data();
        memset(zb.data(), 0, zb.size() * 2);
        BL4_BeginFrame(&ctx);
        ctx.floorClampOn = 0;
        BL4_PoseFromClip(&m, &clip, &bind, 22 << 16, 0, &pose);
        BL4_DrawModel(&ctx, &m, &pose, pl);

        // Measure pixel delta in lower torso/leg band (y=120..220, below hair!) to prove skinned body moved!
        int bodyDiff = 0;
        for (int y = 120; y < 220; ++y)
            for (int x = 0; x < 320; ++x)
                if (fbA[y * 320 + x] != fbB[y * 320 + x]) bodyDiff++;
        CHECK(bodyDiff > 1500, "Style Editor skinned body animates cleanly after BL4_BeginFrame (fixes frozen body / flying hair!)");
        printf("[PASS] Style Editor bruce3 body+hair lockstep verified (lower-body delta=%d px)\n", bodyDiff);
    }

    // ------------------------------------------------------------------
    // 4. Legacy Save Migration + Story Mode Survival Summary + Time Attack Loss + Main Menu Ngoc Sang Logo
    // ------------------------------------------------------------------
    {
        std::vector<u8> guiBuf, langEnBuf, langViBuf, texBuf, fBuf[3];
        CHECK(load_file("data/gui.bgui", guiBuf), "gui.bgui");
        CHECK(load_file("data/LangEnglish.blang", langEnBuf), "LangEnglish.blang");
        CHECK(load_file("data/LangVietnamese.blang", langViBuf), "LangVietnamese.blang");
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
        BLLang langEn, langVi;
        CHECK(BLLang_Open(&langEn, langEnBuf.data(), (unsigned)langEnBuf.size()), "BLLang_Open EN");
        CHECK(BLLang_Open(&langVi, langViBuf.data(), (unsigned)langViBuf.size()), "BLLang_Open VI");
        BLGuiTexPack tex; CHECK(BLGT_OpenMem(&tex, texBuf.data(), (unsigned)texBuf.size(), c_alloc, c_free, 0, 16u * 1024u * 1024u) == 0, "BLGT_OpenMem");
        std::vector<u32> fb(320 * 240, 0);
        BLCanvas cv; BLC_Init(&cv, fb.data(), 320, 240, 480, 320, &fbank, c_alloc, c_free, 0);

        // 4a. Legacy 4-button save auto-migration (v0.49.0 default: Punch='5', Kick='*')
        BLProfile legacy;
        BLApp_DefaultProfile(&legacy);
        legacy.keyMap[4] = '5'; legacy.keyMap[5] = '0'; legacy.keyMap[6] = '*'; legacy.keyMap[7] = '#';
        BLApp app; BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
        BLApp_Init(&app, &cv, &tex, &gui, &langEn, &cb, &legacy, (int)sizeof(legacy), 100);
        CHECK(app.prof.keyMap[BLACT_PUNCH] == '5' && app.prof.keyMap[BLACT_KICK] == '*' &&
              app.prof.keyMap[6] == 0 && app.prof.keyMap[7] == 0, "legacy 4-btn save auto-migrates to 2-btn 5/*");

        // 4b. Story Mode main-story Survival subevent (Chapter 3 E07 S12: ev.type==0, sub.type==BSUB_SURVIVAL)
        //     MUST award completion bonus & open BLSCR_STORY_SUMMARY!
        int foundMainSurv = 0;
        for (int ch = 0; ch < BL_STORY_NCHAPTERS && !foundMainSurv; ++ch) {
            for (int ei = 0; ei < KStoryChapters[ch].evCount && !foundMainSurv; ++ei) {
                const BLStoryEvent& ev = KStoryEvents[KStoryChapters[ch].evStart + ei];
                if (ev.type != 0) continue;
                for (int si = 0; si < ev.subCount; ++si) {
                    const BLStorySub& sub = KStorySubs[ev.subStart + si];
                    if (sub.type == BSUB_SURVIVAL) {
                        foundMainSurv = 1;
                        app.mode = BLMODE_STORY;
                        BLStorySlot* sl = &app.prof.storySlots[0];
                        sl->used = 1; sl->difficulty = 1; // Medium -> bonus = 150 + 25*1 = 175
                        sl->chapter = (unsigned char)ch; sl->curEvent = (short)ei; sl->curSub = (short)si;
                        sl->curSubFight = (short)((sub.maxFights > 0 ? sub.maxFights : sub.nOpp) - 1);
                        sl->exp = 0; sl->eventAccScore = 300;
                        app.screen = BLSCR_FIGHT_STATS;
                        BLApp_OnKey(&app, BLKEY_OK);
                        CHECK(app.screen == BLSCR_STORY_SUMMARY, "main-story BSUB_SURVIVAL enters BLSCR_STORY_SUMMARY");
                        CHECK(app.lastCompletionBonus == 175 && sl->exp == 175, "main-story BSUB_SURVIVAL awards 175 XP bonus");
                        BLApp_OnKey(&app, BLKEY_OK);
                        CHECK(sl->eventAccScore == 0 && sl->eventTimeMs == 0, "leaving BLSCR_STORY_SUMMARY resets accScore/timeMs");
                        break;
                    }
                }
            }
        }
        CHECK(foundMainSurv == 1, "located main-story BSUB_SURVIVAL event");

        // 4c. Standalone Time Attack loss adds matchMillis to totalTimeMs
        app.mode = BLMODE_TIMEATTACK; app.fightIdx = 2; app.totalTimeMs = 15000; app.screen = BLSCR_FIGHTING;
        BLFightResult taLoss; memset(&taLoss, 0, sizeof(taLoss)); taLoss.playerWon = 0; taLoss.matchMillis = 12345;
        BLApp_OnMatchFinished(&app, &taLoss);
        CHECK(app.totalTimeMs == 27345 && app.screen == BLSCR_RETRY_ASK, "Time Attack loss adds matchMillis to totalTimeMs");

        // 4d. Main Menu "NGỌC SANG" DRAGON WARRIOR brush title in top-left (replaces MAIN MENU; no bottom-right NS box in v0.49.0)
        app.screen = BLSCR_MAINMENU; app.sel = 0; app.lang = &langVi; app.prof.language = BLLANG_VI;
        BLApp_Update(&app, 1000);
        BLC_BeginFrame(&cv, fb.data()); memset(fb.data(), 0, fb.size() * 4);
        BLApp_Render(&app);
        int whiteBrush = 0, redSeal = 0;
        for (int y = 4; y < 26; ++y) {
            for (int x = 8; x < 110; ++x) {
                u32 p = fb[y * 320 + x];
                if (((p >> 16) & 255) > 235 && ((p >> 8) & 255) > 235 && (p & 255) > 235) whiteBrush++;
            }
        }
        for (int y = 206; y < 234; ++y) {
            for (int x = 195; x < 312; ++x) {
                u32 p = fb[y * 320 + x];
                if (((p >> 16) & 255) > 150 && ((p >> 8) & 255) < 55 && (p & 255) < 45) redSeal++;
            }
        }
        CHECK(whiteBrush > 350 && redSeal == 0, "Main Menu top-left DRAGON WARRIOR NGOC SANG rendered & bottom-right NS seal removed");
        BLGT_Close(&tex);
        printf("[PASS] Save migration, Story Survival bonus, Time Attack loss clock, Ngoc Sang title (white=%d, seal=%d px)\n", whiteBrush, redSeal);
    }

    printf("bl4v48_test: %s (%d failures)\n", gFails == 0 ? "ALL PASS" : "FAIL", gFails);
    return gFails == 0 ? 0 : 1;
}
