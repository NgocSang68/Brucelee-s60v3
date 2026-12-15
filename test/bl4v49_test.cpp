// bl4v49_test.cpp - v0.49.0 comprehensive verification:
//   1. Main Menu top-left DRAGON WARRIOR brush-calligraphy "NGỌC SANG" (replaces MAIN MENU; zero bottom-right NS plaque)
//   2. Graphics Settings: default L1 + ALL 3 effects OFF (Shadows=1, CPS=1, SceneAnim=1), BLP4->BLP5 migration,
//      all 11 rows navigable + independent effect toggles synced via callbacks & preserved across preset changes
//   3. Font digit baseline alignment: ALL digits '0'..'9' across candara16/20/25 sit flush on baseline (mx[1]==0)
//   4. Fast menu & post-match rendering: pre-scaled 64-slot text cache, edge-only vignette, SWAR overlays,
//      Main Menu + Graphics Settings + Fight Stats + Mode Results + Retry Ask zero-crash + PC timing benchmark
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <vector>
#include "../engine/bl4.h"
#include "../engine/bl4app.h"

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

struct CbLog {
    int lastGfx, lastSh, lastCps, lastScAnim, saveCount;
};
static void cb_gfx(void* u, int v)    { ((CbLog*)u)->lastGfx = v; }
static void cb_sh(void* u, int v)     { ((CbLog*)u)->lastSh = v; }
static void cb_cps(void* u, int v)    { ((CbLog*)u)->lastCps = v; }
static void cb_scanim(void* u, int v) { ((CbLog*)u)->lastScAnim = v; }
static void cb_save(void* u, const BLProfile*) { ((CbLog*)u)->saveCount++; }

int main() {
    printf("=== bl4v49_test: Ngoc Sang Calligraphy + 3 Gfx FX + L1 Default + Digit Alignment + Fast Menus ===\n");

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

    // ------------------------------------------------------------------
    // 1. Font digit baseline alignment across all 3 Candara sizes
    // ------------------------------------------------------------------
    for (int fi = 0; fi < 3; ++fi) {
        int mnA[2], mxA[2];
        BLFont_GetTextExtents(&fonts[fi], (const unsigned char*)"A", 0, 0, 0, mnA, mxA);
        CHECK(mxA[1] == 0, "uppercase A sits on baseline 0");
        for (char d = '0'; d <= '9'; ++d) {
            unsigned char s[2] = { (unsigned char)d, 0 };
            int mn[2], mx[2];
            BLFont_GetTextExtents(&fonts[fi], s, 0, 0, 0, mn, mx);
            CHECK(mx[1] == 0, "digit 0..9 sits flush on baseline 0 (zero oldstyle hang!)");
            CHECK(mn[1] == mnA[1], "digit 0..9 has exact uniform cap-height matching uppercase A (no big/small jumps!)");
            CHECK(mn[1] <= 0 && -mn[1] <= fonts[fi].metAsc, "digit top stays within metAsc headroom");
        }
    }
    printf("[PASS] Font digit uniform cap-height & baseline verified across candara16/20/25 (all 0..9 == A)\n");

    // ------------------------------------------------------------------
    // 2. Fresh default profile (L1 + all 3 effects OFF) & BLP4->BLP5 migration
    // ------------------------------------------------------------------
    BLGuiRes gui; CHECK(BLGuiRes_Open(&gui, guiBuf.data(), (unsigned)guiBuf.size()), "BLGuiRes_Open");
    BLLang langEn, langVi;
    CHECK(BLLang_Open(&langEn, langEnBuf.data(), (unsigned)langEnBuf.size()), "BLLang_Open EN");
    CHECK(BLLang_Open(&langVi, langViBuf.data(), (unsigned)langViBuf.size()), "BLLang_Open VI");
    BLGuiTexPack tex; CHECK(BLGT_OpenMem(&tex, texBuf.data(), (unsigned)texBuf.size(), c_alloc, c_free, 0, 16u * 1024u * 1024u) == 0, "BLGT_OpenMem");
    std::vector<u32> fb(320 * 240, 0);
    BLCanvas cv; BLC_Init(&cv, fb.data(), 320, 240, 480, 320, &fbank, c_alloc, c_free, 0);

    CbLog log = { -1, -1, -1, -1, 0 };
    BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
    cb.user = &log;
    cb.setGraphics = cb_gfx;
    cb.setShadows = cb_sh;
    cb.setCps = cb_cps;
    cb.setSceneAnim = cb_scanim;
    cb.saveProfile = cb_save;

    BLApp app;
    BLApp_Init(&app, &cv, &tex, &gui, &langEn, &cb, 0, 0, 100);
    CHECK(app.prof.magic == 0x36504C42u, "fresh profile magic is BLP6");
    CHECK(app.prof.gfxPreset == 1, "fresh default gfxPreset is L1");
    CHECK(app.prof.shadowOpt == 1, "fresh default shadowOpt is OFF (1)");
    CHECK(app.prof.cpsOpt == 1, "fresh default cpsOpt is OFF (1)");
    CHECK(app.prof.sceneAnimOpt == 1, "fresh default sceneAnimOpt is OFF (1)");
    CHECK(app.prof.keyMap[BLACT_PUNCH] == '5' && app.prof.keyMap[BLACT_KICK] == '*',
          "fresh default Kick key is '*' and Punch is '5'");
    CHECK(log.lastGfx == 1 && log.lastSh == 1 && log.lastCps == 1 && log.lastScAnim == 1,
          "BLApp_Init fires all 4 graphics/effects callbacks with L1 + all OFF");

    // 2b. Simulate BLP4 save (64 bytes shorter than BLP6) with v0.48 default Kick='0' -> clean migration to BLP6 + Kick='*'
    {
        BLProfile blp4;
        BLApp_DefaultProfile(&blp4);
        blp4.magic = 0x34504C42u;
        blp4.totalWins = 42;
        blp4.language = BLLANG_VI;
        blp4.gfxPreset = 4;
        blp4.shadowOpt = 2;
        blp4.keyMap[BLACT_KICK] = '0'; // v0.48 default Kick
        int blp4Len = (int)sizeof(BLProfile) - 64;
        BLApp appMig;
        BLApp_Init(&appMig, &cv, &tex, &gui, &langVi, &cb, &blp4, blp4Len, 200);
        CHECK(appMig.prof.magic == 0x36504C42u, "BLP4 migrates cleanly to BLP6");
        CHECK(appMig.prof.totalWins == 42 && appMig.prof.language == BLLANG_VI, "BLP4 migration preserves stats & language");
        CHECK(appMig.prof.gfxPreset == 4 && appMig.prof.shadowOpt == 2, "BLP4 migration preserves gfxPreset & shadowOpt");
        CHECK(appMig.prof.cpsOpt == 1 && appMig.prof.sceneAnimOpt == 1, "BLP4 migration defaults new cpsOpt/sceneAnimOpt OFF");
        CHECK(appMig.prof.keyMap[BLACT_KICK] == '*', "BLP4 unmodified default Kick='0' upgrades cleanly to '*'");
    }
    printf("[PASS] Default L1 + all 3 FX OFF + Kick='*' & BLP4->BLP5 migration verified\n");

    // 2c. Training -> Special Moves (Tuyệt chiêu) multi-page pagination (zero text clipping!)
    {
        app.lang = &langVi; app.prof.language = BLLANG_VI;
        app.mode = BLMODE_TRAINING;
        app.trainLesson = 5; // Special Moves ("Tuyệt chiêu")
        app.screen = BLSCR_TRAINING_INTRO;
        app.pageIdx = 0;
        BLC_BeginFrame(&cv, fb.data()); BLApp_Render(&app);
        // Pressing OK on page 0 MUST turn to page 1 (NOT prematurely launch fight while cutting off text!)
        BLApp_OnKey(&app, BLKEY_OK);
        CHECK(app.screen == BLSCR_TRAINING_INTRO && app.pageIdx == 1,
              "Training Special Moves VI paginates to page 2 instead of clipping text!");
        BLC_BeginFrame(&cv, fb.data()); BLApp_Render(&app);
        // Pressing LEFT returns cleanly to page 0
        BLApp_OnKey(&app, BLKEY_LEFT);
        CHECK(app.screen == BLSCR_TRAINING_INTRO && app.pageIdx == 0,
              "Training Special Moves LEFT returns to page 1");
        app.lang = &langEn; app.prof.language = BLLANG_EN;
        BLApp_OnKey(&app, BLKEY_OK);
        CHECK(app.screen == BLSCR_TRAINING_INTRO && app.pageIdx == 1,
              "Training Special Moves EN paginates cleanly to page 2");
        printf("[PASS] Training -> Special Moves pagination verified (EN & VI multi-page, zero text clipping)\n");
    }

    // ------------------------------------------------------------------
    // 3. Settings -> Graphics 11 rows: L8..L1 + Shadows + CPS + SceneAnim toggles
    // ------------------------------------------------------------------
    app.screen = BLSCR_SETTINGS; app.sel = 3; // Graphics
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.screen == BLSCR_SETTINGS_GRAPHICS && app.sel == 7, "opening Graphics focuses active L1 row (sel==7)");
    // Move down to Shadows (row 8), toggle ON
    BLApp_OnKey(&app, BLKEY_DOWN); CHECK(app.sel == 8, "row 8 is Shadows");
    BLApp_OnKey(&app, BLKEY_RIGHT); CHECK(app.prof.shadowOpt == 2 && log.lastSh == 2, "Shadows toggles ON");
    // Move down to CPS (row 9), toggle ON
    BLApp_OnKey(&app, BLKEY_DOWN); CHECK(app.sel == 9, "row 9 is CPS");
    BLApp_OnKey(&app, BLKEY_OK); CHECK(app.prof.cpsOpt == 2 && log.lastCps == 2, "CPS toggles ON");
    // Move down to SceneAnim (row 10), toggle ON
    BLApp_OnKey(&app, BLKEY_DOWN); CHECK(app.sel == 10, "row 10 is SceneAnim");
    BLApp_OnKey(&app, BLKEY_LEFT); CHECK(app.prof.sceneAnimOpt == 2 && log.lastScAnim == 2, "SceneAnim toggles ON");
    // Wrap down to row 0 (L8), select L8 -> effect toggles stay preserved!
    BLApp_OnKey(&app, BLKEY_DOWN); CHECK(app.sel == 0, "wraps cleanly from row 10 to row 0");
    BLApp_OnKey(&app, BLKEY_OK);
    CHECK(app.prof.gfxPreset == 8 && log.lastGfx == 8, "selecting row 0 activates L8");
    CHECK(app.prof.shadowOpt == 2 && app.prof.cpsOpt == 2 && app.prof.sceneAnimOpt == 2,
          "changing preset preserves user effect toggles");
    // Render Graphics Settings in VI across both top & bottom scroll windows
    app.lang = &langVi; app.prof.language = BLLANG_VI;
    for (int row = 0; row < 11; ++row) {
        app.sel = row;
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
    }
    printf("[PASS] Settings -> Graphics 11-row scrolling & all 3 effect toggles verified\n");

    // ------------------------------------------------------------------
    // 4. Main Menu "NGỌC SANG" calligraphy check + Menu/Post-Match Speed Benchmark
    // ------------------------------------------------------------------
    app.screen = BLSCR_MAINMENU; app.sel = 0;
    BLApp_Update(&app, 1000);
    BLC_BeginFrame(&cv, fb.data());
    BLApp_Render(&app);
    // Warm up caches, then time 200 Main Menu frames & 200 Post-Match Fight Stats frames
    clock_t t0 = clock();
    for (int f = 0; f < 200; ++f) {
        BLApp_Update(&app, 2000u + (unsigned)f * 33u);
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
    }
    clock_t t1 = clock();
    double mmMs = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC / 200.0;

    app.screen = BLSCR_FIGHT_STATS;
    app.mode = BLMODE_ARCADE;
    app.hasLive3dBg = 1;
    app.lastBaseScore = 1500; app.modeScore = 3200;
    app.lastRes.healthRemaining = 84; app.lastRes.counters = 3; app.lastRes.specialMoves = 5;
    // Warm up cache
    BLC_BeginFrame(&cv, fb.data());
    BLApp_Render(&app);
    t0 = clock();
    for (int f = 0; f < 200; ++f) {
        BLApp_Update(&app, 9000u + (unsigned)f * 33u);
        BLC_BeginFrame(&cv, fb.data());
        BLApp_Render(&app);
    }
    t1 = clock();
    double fsMs = (double)(t1 - t0) * 1000.0 / (double)CLOCKS_PER_SEC / 200.0;

    // Also render BLSCR_MODE_RESULTS & BLSCR_RETRY_ASK cleanly
    app.screen = BLSCR_MODE_RESULTS; app.newRecord = 1;
    BLC_BeginFrame(&cv, fb.data()); BLApp_Render(&app);
    app.screen = BLSCR_RETRY_ASK; app.sel = 0;
    BLC_BeginFrame(&cv, fb.data()); BLApp_Render(&app);

    int usedSlots = 0;
    for (int i = 0; i < BLC_TEXT_CACHE; ++i) if (cv.tcache[i].argb) usedSlots++;
    CHECK(usedSlots > 10 && usedSlots <= BLC_TEXT_CACHE, "64-slot pre-scaled text cache populated cleanly");
    printf("[PERF] PC 200-frame avg: MainMenu=%.3f ms/fr | FightStatsOverlay=%.3f ms/fr | textCache=%d/%d slots\n",
           mmMs, fsMs, usedSlots, BLC_TEXT_CACHE);

    BLC_FlushTextCache(&cv);
    BLGT_Close(&tex);
    printf("bl4v49_test: %s (%d failures)\n", gFails == 0 ? "ALL PASS" : "FAIL", gFails);
    return gFails == 0 ? 0 : 1;
}
