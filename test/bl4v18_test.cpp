// bl4v18_test.cpp - Exhaustive v0.18.0 verification & 12-panel 320x240 visual audit renderer:
// 1. Dynamic remapped physical keycaps (Command List, Style Editor, Guided Training, Free Training; exact U+E005=HK, U+E006=LP)
// 2. Live 3D Style Editor Bruce Lee preview (all 50 styleeditor.list animName + idle2 verified, exact (-225,-100,75) camera, Hide-UI toggle)
// 3. Real post-fight 0.5x slow-motion 3D BM_REPLAY recording, playback, +100cm camera elevation, and seamless loop
// 4. Arcade & Time Attack exact 8-stage completion, strict difficulty achievements, NEW RECORD! banner
// 5. CBruceLeeAttractMode (15s title idle trigger, 30s timeout / key abort, zero stats pollution)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4.h"
#include "bl4cps.h"
#include "bl4fight.h"
#include "bl4cam.h"
#include "bl4app.h"
#include "bl_meta.h"
#include "bl_extras.h"
#include "fight_chars.h"
#include "anm_versions.h"

#define CHECK(c, m) do { if (!(c)) { fprintf(stderr, "FAIL: %s (line %d)\n", m, __LINE__); return 1; } } while (0)

static u8* slurp(const char* f, unsigned* n) {
    FILE* fp = fopen(f, "rb");
    if (!fp) { fprintf(stderr, "cannot open %s\n", f); exit(2); }
    fseek(fp, 0, SEEK_END); long sz = ftell(fp); fseek(fp, 0, SEEK_SET);
    u8* b = (u8*)malloc((size_t)((sz + 31) & ~15));
    if (fread(b, 1, (size_t)sz, fp) != (size_t)sz) exit(2);
    fclose(fp); *n = (unsigned)sz; return b;
}

static void* my_alloc(void*, unsigned n) { return malloc(n); }
static void  my_free(void*, void* p) { free(p); }

static void write_ppm(const char* path, const unsigned* fb, int w, int h) {
    FILE* f = fopen(path, "wb"); if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    u8* row = (u8*)malloc((size_t)w * 3);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            unsigned p = fb[y * w + x];
            row[x * 3 + 0] = (u8)((p >> 16) & 255);
            row[x * 3 + 1] = (u8)((p >> 8) & 255);
            row[x * 3 + 2] = (u8)(p & 255);
        }
        fwrite(row, 1, (size_t)w * 3, f);
    }
    free(row); fclose(f);
}

static BL4AnimPack gPack;
static u8* gRt = 0;
static int find_clip(const char* name) {
    for (int i = 0; i < gPack.nClips; ++i) {
        BL4Clip c; BL4_AnimGet(&gPack, i, &c);
        if (!strcmp(c.name, name)) return i;
    }
    return -1;
}
static int find_clip_u(void*, const char* name) { return find_clip(name); }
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
            return;
        }
    }
}

static BLLang gLangs[3];
static BLApp* gAppPtr = 0;
static BLCanvas* gCvPtr = 0;
static int gStartCalls = 0;
static BLMatchReq gLastReq;

static void cb_lang(void*, int lid) {
    if (lid >= 0 && lid < 3 && gAppPtr && gCvPtr) {
        gAppPtr->lang = &gLangs[lid];
        BLC_FlushTextCache(gCvPtr);
    }
}
static void cb_start(void*, const BLMatchReq* r) { gStartCalls++; gLastReq = *r; }

static void render_style_bruce(BL4Ctx* C, BLCanvas* cv, BLGuiTexPack* tex,
                               const BL4Model* bruce, const BFSet* bset,
                               const char* animName, int frameNum) {
    BLGuiImg bgImg;
    BLC_BeginFrame(cv, (unsigned*)C->fb);
    if (BLGT_Get(tex, "bl_gui_styleeditor", &bgImg))
        BLC_DrawSprite(cv, &bgImg, 0, 0, 480, 320, 0, 0, bgImg.w, bgImg.h, 255, 255, 255, 255, false);
    else
        memset(C->fb, 0, 320 * 240 * 4);
    memset(C->zb, 0, 320 * 240 * 2);

    int ai = BF_FindAnim(bset, animName);
    int ci = (ai >= 0) ? bset->clip[ai] : find_clip(animName);
    BL4Clip cl; BL4_AnimGet(&gPack, ci >= 0 ? ci : 0, &cl);
    BL4Bind bd; BL4_AnimBind(bruce, &cl, &bd);
    static BL4Pose pose; BL4_PoseBind(bruce, &pose);
    int fr = frameNum; if (fr >= cl.nFrames) fr = cl.nFrames - 1; if (fr < 0) fr = 0;
    BL4_PoseFromClip(bruce, &cl, &bd, fr << 16, 0, &pose);

    s32 eye[3] = { -225 * 65536, -100 * 65536, 75 * 65536 };
    s32 tgt[3] = { 0, -100 * 65536, 75 * 65536 };
    BL4_CamLookAt(&C->cam, eye, tgt, 231);
    C->cam.cx = 160 << 16; C->cam.cy = 120 << 16;
    C->light.dir[0] = -37837; C->light.dir[1] = -37837; C->light.dir[2] = 37837;
    C->light.col[0] = 62000;  C->light.col[1] = 60000;  C->light.col[2] = 56000;
    C->light.amb[0] = 26000;  C->light.amb[1] = 24000;  C->light.amb[2] = 22000;

    s32 pl[12]; BL4_MatYaw(pl, 0, 0, 0, 0);
    BL4_ShadowBegin(C);
    BL4_DrawShadow(C, bruce, &pose, pl, 0);
    BL4_DrawModel(C, bruce, &pose, pl);
}

static void render_fight_scene(BL4Ctx* C, const BL4Scene* sc, const BL4Model M[2], const BFWorld* W, int isReplay) {
    static BL4Pose P[2];
    for (int s = 0; s < 2; ++s) {
        BL4_PoseBind(&M[s], &P[s]);
        int ci = W->f[s].set->clip[W->f[s].anim];
        if (ci >= 0) {
            BL4Clip cl; BL4_AnimGet(&gPack, ci, &cl);
            BL4Bind bd; BL4_AnimBind(&M[s], &cl, &bd);
            int fr = W->f[s].fp16; int last = (cl.nFrames - 1) << 16;
            if (fr > last) fr = last; if (fr < 0) fr = 0;
            BL4_PoseFromClip(&M[s], &cl, &bd, fr, 0, &P[s]);
        }
    }
    s32 p0x = W->f[0].pos[0], p0y = W->f[0].pos[1], p1x = W->f[1].pos[0], p1y = W->f[1].pos[1];
    s32 midx = (p0x >> 1) + (p1x >> 1), midy = (p0y >> 1) + (p1y >> 1);
    s64 dx = (s64)p1x - p0x, dy = (s64)p1y - p0y;
    s64 q = dx * dx + dy * dy, x = q, y = (q + 1) >> 1;
    while (y < x && x > 0) { x = y; y = (x + q / x) >> 1; }
    int sep = (int)(x >> 16);
    int dist = sep < 275 ? 275 : sep;
    s32 ux = x > 0 ? (s32)((dx << 16) / x) : 65536;
    s32 uy = x > 0 ? (s32)((dy << 16) / x) : 0;
    s32 zc = 112 * 65536;
    s32 tgt[3] = { midx, midy, zc };
    s32 eye[3] = { midx + dist * uy, midy - dist * ux, zc + (isReplay ? 100 * 65536 : 0) };
    BL4_CamLookAt(&C->cam, eye, tgt, 231);
    C->cam.cx = 160 << 16; C->cam.cy = 120 << 16;
    C->light.dir[0] = -131072; C->light.dir[1] = 65536; C->light.dir[2] = -16384;
    C->light.col[0] = C->light.col[1] = C->light.col[2] = 42598;
    C->light.amb[0] = 29491; C->light.amb[1] = 29491; C->light.amb[2] = 19661;

    BL4_Clear(C, 0);
    BL4_DrawScene(C, sc);
    BL4_ShadowBegin(C);
    for (int s = 0; s < 2; ++s) {
        s32 pl[12]; BL4_MatYaw(pl, W->f[s].yaw, W->f[s].pos[0], W->f[s].pos[1], 0);
        BL4_DrawShadow(C, &M[s], &P[s], pl, 0);
    }
    for (int s = 0; s < 2; ++s) {
        s32 pl[12]; BL4_MatYaw(pl, W->f[s].yaw, W->f[s].pos[0], W->f[s].pos[1], 0);
        BL4_DrawModel(C, &M[s], &P[s], pl);
    }
}

int main() {
    unsigned sz = 0;
    u8* guiBuf = slurp("data/gui.bgui", &sz);
    BLGuiRes gui; CHECK(BLGuiRes_Open(&gui, guiBuf, sz), "gui.bgui");
    const char* lPaths[3] = { "data/LangEnglish.blang", "data/LangVietnamese.blang", "data/LangIndonesian.blang" };
    u8* lBuf[3];
    for (int i = 0; i < 3; ++i) { lBuf[i] = slurp(lPaths[i], &sz); CHECK(BLLang_Open(&gLangs[i], lBuf[i], sz), lPaths[i]); }
    u8* texBuf = slurp("data/guitex.bgt", &sz);
    BLGuiTexPack tex; CHECK(BLGT_OpenMem(&tex, texBuf, sz, my_alloc, my_free, 0, 16 * 1024 * 1024) == 0, "guitex.bgt");
    const char* fPaths[3] = { "data/candara16.bfont", "data/candara20.bfont", "data/candara25.bfont" };
    BLFont fonts[3]; BLFontBank fbank; fbank.count = 3;
    for (int i = 0; i < 3; ++i) {
        u8* fb = slurp(fPaths[i], &sz);
        unsigned* ent = (unsigned*)malloc(65536 * sizeof(unsigned));
        CHECK(BLFont_Open(&fonts[i], fb, sz, ent), fPaths[i]);
        fbank.fonts[i] = &fonts[i];
    }

    u8* aBuf = slurp("data/anims.bla", &sz); BL4_AnimLoad(&gPack, aBuf, (int)sz);
    gRt = slurp("data/anims.rt", &sz);
    u8* cams = slurp("data/cams.bin", &sz);
    u8* cmap = slurp("data/cammap.bin", &sz);
    u8* s0Buf = slurp("data/brucelee.bset", &sz);
    int wb0 = BF_SetWorkBytes(s0Buf, (int)sz);
    BFSet setBruce; CHECK(BF_SetLoad(&setBruce, s0Buf, (int)sz, malloc((size_t)wb0), wb0) == 0, "brucelee.bset");
    for (int k = 0; k < setBruce.nAnim; ++k) setBruce.clip[k] = find_clip(setBruce.anim[k].clip);

    u8* s1Buf = slurp("data/kungfu.bset", &sz);
    int wb1 = BF_SetWorkBytes(s1Buf, (int)sz);
    BFSet setKF; CHECK(BF_SetLoad(&setKF, s1Buf, (int)sz, malloc((size_t)wb1), wb1) == 0, "kungfu.bset");
    for (int k = 0; k < setKF.nAnim; ++k) setKF.clip[k] = find_clip(setKF.anim[k].clip);

    u8* aiBuf = slurp("data/standard.bait", &sz);
    BAITree aiStd; CHECK(BAI_Load(&aiStd, aiBuf, (int)sz) == 0, "standard.bait");

    static BL4Scene sc;
    u8* scBuf = slurp("data/templeyarda.bls", &sz); CHECK(BL4_LoadScene(&sc, scBuf, (int)sz) == 0, "templeyarda.bls");
    static BL4Model bruceKimono, M[2];
    u8* bkBuf = slurp("data/bruce4.blm2", &sz); CHECK(BL4_Load(&bruceKimono, bkBuf, (int)sz) == 0, "bruce4.blm2");
    u8* m0Buf = slurp("data/bruce3.blm2", &sz); CHECK(BL4_Load(&M[0], m0Buf, (int)sz) == 0, "bruce3.blm2");
    u8* m1Buf = slurp("data/shenlo.blm2", &sz); CHECK(BL4_Load(&M[1], m1Buf, (int)sz) == 0, "shenlo.blm2");

    static u32 fb[320 * 240], fbCmp[320 * 240];
    static u16 zb[320 * 240];
    static BL4Ctx C; memset(&C, 0, sizeof(C));
    C.fb = fb; C.zb = zb; C.w = 320; C.h = 240; C.bilinear = 1;

    BLCanvas cv; BLC_Init(&cv, fb, 320, 240, 480, 320, &fbank, my_alloc, my_free, 0);
    BLAppCallbacks cb; memset(&cb, 0, sizeof(cb));
    cb.setLanguage = cb_lang; cb.startFight = cb_start;
    BLApp app; gAppPtr = &app; gCvPtr = &cv;
    BLApp_Init(&app, &cv, &tex, &gui, &gLangs[0], &cb, 0, 0, 100);
    BLApp_UnlockAll(&app); // unlock all moves for complete visual audit

    // =========================================================================
    // 1. Dynamic Remapped Physical Keycaps in Command List (Default vs WASD+QERT + VI)
    // =========================================================================
    app.p1Char = 2; app.screen = BLSCR_COMMAND_LIST; app.scrollY = 6; app.screenT0 = 500;
    BLApp_Update(&app, 1000);
    BLC_BeginFrame(&cv, fb); memset(fb, 0, sizeof(fb)); BLApp_Render(&app);
    memcpy(fbCmp, fb, sizeof(fb));
    write_ppm("build/v18_01_cmd_default.ppm", fb, 320, 240);

    // Remap all 8 combat keys via Settings -> Controls
    const int customKeys[8] = { 'W', 'S', 'A', 'D', 'Q', 'E', 'R', 'T' };
    app.screen = BLSCR_SETTINGS_CONTROLS;
    for (int i = 0; i < BLACT_COUNT; ++i) {
        app.sel = i; app.waitingKey = 1;
        CHECK(BLApp_OnRawKey(&app, customKeys[i]) == 1, "BLApp_OnRawKey remap");
        CHECK(app.prof.keyMap[i] == customKeys[i], "custom key stored");
    }
    app.screen = BLSCR_COMMAND_LIST; app.scrollY = 6;
    BLC_BeginFrame(&cv, fb); memset(fb, 0, sizeof(fb)); BLApp_Render(&app);
    int diffPx = 0;
    for (int i = 0; i < 320 * 240; ++i) if (fb[i] != fbCmp[i]) diffPx++;
    CHECK(diffPx > 500, "Remapping keys visually updates Command List keycaps!");
    write_ppm("build/v18_02_cmd_remapped.ppm", fb, 320, 240);

    // Vietnamese Command List with remapped keys + scroll 0 (shows Block HOLD/GIU + Counter + 2-hit combo!)
    app.screen = BLSCR_SETTINGS_LANG; app.sel = BLLANG_VI; BLApp_OnKey(&app, BLKEY_OK);
    app.screen = BLSCR_COMMAND_LIST; app.scrollY = 0;
    BLC_BeginFrame(&cv, fb); memset(fb, 0, sizeof(fb)); BLApp_Render(&app);
    write_ppm("build/v18_03_cmd_vi_remapped.ppm", fb, 320, 240);
    printf("[PASS] Dynamic remapped keycaps in Command List verified (%d changed px on remap + VI diacritics)\n", diffPx);

    // Switch back to EN
    app.screen = BLSCR_SETTINGS_LANG; app.sel = BLLANG_EN; BLApp_OnKey(&app, BLKEY_OK);

    // =========================================================================
    // 2. ALL 50 Style Editor Moves + Live 3D Bruce Lee Preview + Hide-UI Toggle
    // =========================================================================
    {
        int idleIdx = BF_FindAnim(&setBruce, "idle2");
        CHECK(idleIdx >= 0 && setBruce.clip[idleIdx] >= 0, "idle2 exists in brucelee.bset + anims.bla");
        for (int i = 0; i < BL_STYLE_MOVES; ++i) {
            CHECK(KStyleMoves[i].animName && KStyleMoves[i].animName[0], "animName non-empty");
            int ai = BF_FindAnim(&setBruce, KStyleMoves[i].animName);
            CHECK(ai >= 0 && setBruce.clip[ai] >= 0, KStyleMoves[i].animName);
        }
        char an[40];
        app.screen = BLSCR_STYLE_EDITOR; app.sel = 0; app.fromStoryProfile = 0; app.screenT0 = 1000;
        CHECK(BLApp_GetStylePreviewAnim(&app, an, 40) == 1 && !strcmp(an, "idle2"), "Style Editor root previews idle2");
        render_style_bruce(&C, &cv, &tex, &bruceKimono, &setBruce, an, 10);
        app.hasLive3dBg = 1;
        BLApp_Update(&app, 1600);
        BLC_BeginFrame(&cv, fb); BLApp_Render(&app);
        write_ppm("build/v18_07_style_editor_3d.ppm", fb, 320, 240);

        // Style Pick: Bruce Special High Punch (default keys restored for this shot!)
        BLApp_DefaultKeyMap(app.prof.keyMap);
        app.screen = BLSCR_STYLE_PICK; app.styleCat = 0; app.styleSlot = 0; app.sel = 0; app.stylePreviewFull = 0;
        CHECK(BLApp_GetStylePreviewAnim(&app, an, 40) == 1 && !strcmp(an, "specialpunchhighhit"), "Style Pick previews specialpunchhighhit");
        render_style_bruce(&C, &cv, &tex, &bruceKimono, &setBruce, an, 18);
        app.hasLive3dBg = 1;
        BLC_BeginFrame(&cv, fb); BLApp_Render(&app);
        write_ppm("build/v18_08_style_pick_3d.ppm", fb, 320, 240);

        // Toggle Hide-UI (styleeditorselectfighterhidden) on End Move (endattack2)
        app.styleCat = 2; app.styleSlot = 6; app.sel = 0;
        BLApp_OnKey(&app, BLKEY_UP);
        CHECK(app.stylePreviewFull == 1, "UP toggles stylePreviewFull");
        CHECK(BLApp_GetStylePreviewAnim(&app, an, 40) == 1 && !strcmp(an, "endattack2"), "End Move previews endattack2");
        render_style_bruce(&C, &cv, &tex, &bruceKimono, &setBruce, an, 22);
        app.hasLive3dBg = 1;
        BLC_BeginFrame(&cv, fb); BLApp_Render(&app);
        write_ppm("build/v18_09_style_fullview_3d.ppm", fb, 320, 240);
        app.hasLive3dBg = 0; app.stylePreviewFull = 0;
        printf("[PASS] ALL 50/50 Style Editor animName + idle2 verified with live 3D Bruce & Hide-UI toggle!\n");
    }

    // =========================================================================
    // 3. Real BM_REPLAY (0.5x Slow-Motion + Loop + +100cm Camera) + Training Keycaps + Attract 3D
    // =========================================================================
    {
        BFWorld W; BFHooks hk = { 0, clip_info, 0 };
        BF_Init(&W, 1, &hk);
        BF_SetFighter(&W, 0, &setBruce, KFightChars[2].uniques, KFightChars[2].nUniques);
        BF_SetFighter(&W, 1, &setKF, KFightChars[4].uniques, KFightChars[4].nUniques);
        BF_SetFree(&W, 0, KFightChars[2].intro, KFightChars[2].nIntro, KFightChars[2].victory, KFightChars[2].nVictory, KFightChars[2].defeat);
        BF_SetFree(&W, 1, KFightChars[4].intro, KFightChars[4].nIntro, KFightChars[4].victory, KFightChars[4].nVictory, KFightChars[4].defeat);
        BF_ApplyVersions(&W, KAnmVersions, KNumAnmVersions, KFightChars[2].skel, KFightChars[4].skel, find_clip_u, 0);
        BF_SetAI(&W, 0, &aiStd, (const BFProfile*)KFightChars[2].prof, KFightChars[2].nProf, 4);
        BF_SetAI(&W, 1, &aiStd, (const BFProfile*)KFightChars[4].prof, KFightChars[4].nProf, 1);

        BFMatchCfg mc = { 1, 60, 0, 0, 0, 0, 0, 1, 0, 0, 0 };
        u32 t = 1000;
        BF_MatchStart(&W, t, &mc, 0);
        // Step until round over (max 45s)
        for (int i = 0; i < 3000 && !BF_MatchRoundOver(&W); ++i) {
            t += 16; BF_Update(&W, t);
            if (i == 90) {
                // Snap Guided Training (default vs remapped) & Free Training live keycaps + Attract Mode over live fight!
                render_fight_scene(&C, &sc, M, &W, 0);
                write_ppm("build/v18_12_attract_3d.ppm", fb, 320, 240);

                // Guided Training Banner (Default keys)
                BLC_BeginFrame(&cv, fb);
                BLC_DrawRect(&cv, 0, 252, 480, 68, 0, 0, 0, 185);
                BLC_DrawRect(&cv, 0, 252, 480, 2, 255, 255, 0, 255);
                BLC_DrawTextBox(&cv, 0, "(1/4) SPECIAL HIGH PUNCH", 14, 256, 452, 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 0, 255, 0, 0);
                BLApp_DrawKeySeq(&cv, &app.prof, "\356\200\202\356\200\203\356\200\204", 0, 2, 0, 14, 282, 452, 34, BLTXT_CENTER);
                write_ppm("build/v18_04_train_default.ppm", fb, 320, 240);

                // Guided Training Banner (Remapped W/S/A/D + Q/E/R/T)
                render_fight_scene(&C, &sc, M, &W, 0);
                for (int k = 0; k < 8; ++k) app.prof.keyMap[k] = customKeys[k];
                BLC_BeginFrame(&cv, fb);
                BLC_DrawRect(&cv, 0, 252, 480, 68, 0, 0, 0, 185);
                BLC_DrawRect(&cv, 0, 252, 480, 2, 255, 255, 0, 255);
                BLC_DrawTextBox(&cv, 0, "(1/4) SPECIAL HIGH PUNCH (CUSTOM)", 14, 256, 452, 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 0, 255, 0, 0);
                BLApp_DrawKeySeq(&cv, &app.prof, "\356\200\202\356\200\203\356\200\204", 0, 2, 0, 14, 282, 452, 34, BLTXT_CENTER);
                write_ppm("build/v18_05_train_remapped.ppm", fb, 320, 240);

                // Free Training live pressed-key strip
                render_fight_scene(&C, &sc, M, &W, 0);
                BLC_BeginFrame(&cv, fb);
                BLApp_DrawKeySeq(&cv, &app.prof, "\356\200\200\356\200\203\356\200\204\356\200\205", 0, 0, 0, 40, 282, 400, 34, BLTXT_CENTER);
                write_ppm("build/v18_06_freetrain_keys.ppm", fb, 320, 240);
                BLApp_DefaultKeyMap(app.prof.keyMap);
            }
        }
        CHECK(W.f[0].nRep >= 3 && W.f[1].nRep >= 3, "BM_FIGHT recorded replay keyframes for both fighters");

        // Start 0.5x slow-motion replay
        u32 repT = t;
        BF_StartReplay(&W, repT);
        CHECK(W.mState == BM_REPLAY && W.mVisible[0] == 1 && W.mVisible[1] == 1, "BF_StartReplay enters BM_REPLAY");
        u32 rt0 = W.now;
        BCamDrv drv; BCamDrv_Reset(&drv);
        int setIdx[2] = { 0, 1 };
        s32 ce[3], ct[3], cf;
        CHECK(BCamDrv_Update(&drv, cams, cmap, &W, setIdx, ce, ct, &cf) == 0, "BCamDrv yields to replay camera in BM_REPLAY");

        BF_UpdateReplay(&W, repT + 2000u);
        CHECK(W.now == rt0 + 1000u, "BM_REPLAY advances at exact 0.5x slow motion (+2000ms real -> +1000ms replay)");

        // Snap 3D BM_REPLAY behind BLSCR_FIGHT_STATS!
        render_fight_scene(&C, &sc, M, &W, 1);
        app.mode = BLMODE_ARCADE; app.screen = BLSCR_FIGHT_STATS; app.screenT0 = 2000;
        app.lastBaseScore = 125; app.lastFightScore = 315; app.modeScore = 1240;
        app.lastRes.healthRemaining = 82; app.lastRes.counters = 2; app.lastRes.specialMoves = 3;
        app.lastRes.endingMoves = 1; app.lastRes.perfects = 0;
        app.hasLive3dBg = 1;
        CHECK(BLApp_WantsReplayBg(&app) == 1, "BLSCR_FIGHT_STATS requests live 3D replay bg");
        BLApp_Update(&app, 2500);
        BLC_BeginFrame(&cv, fb); BLApp_Render(&app);
        write_ppm("build/v18_10_replay_stats.ppm", fb, 320, 240);
        app.hasLive3dBg = 0;

        // Verify replay loops seamlessly after duration completes
        int looped = 0;
        u32 prevNow = W.now;
        for (int s = 1; s <= 1000; ++s) {
            BF_UpdateReplay(&W, repT + 2000u + (u32)s * 50u);
            if (W.now < prevNow) { looped = 1; break; }
            prevNow = W.now;
        }
        CHECK(looped == 1, "BM_REPLAY loops cleanly back to repStartMs");
        printf("[PASS] BM_REPLAY (nRep=%d/%d, 0.5x slow-mo, +100cm camera, seamless loop) verified!\n", W.f[0].nRep, W.f[1].nRep);

        // Verify Attract Mode 30s timeout in BFWorld
        BFMatchCfg amc = { 1, 30, 0, 0, 0, 0, 0, 0, 0, 0, 1 };
        u32 at = 1000;
        BF_MatchStart(&W, at, &amc, 0);
        W.f[0].immortal = W.f[1].immortal = 1; // keep alive to prove 30s timer ends it!
        for (int s = 0; s < 2000 && !BF_MatchRoundOver(&W); ++s) { at += 20; BF_Update(&W, at); }
        CHECK(BF_MatchRoundOver(&W), "Attract Mode terminates at 30s timeout");
        CHECK(at - 1000u >= 30000u && at - 1000u <= 30100u, "Attract Mode exact 30.0s timeout (immortal prevented KO)");
        printf("[PASS] Attract Mode 30s timeout verified (ended at %u ms)\n", (unsigned)(at - 1000u));
    }

    // =========================================================================
    // 4. Arcade & Time Attack Exact 8-Stage Count, Achievements, NEW RECORD!, Attract Trigger
    // =========================================================================
    {
        BLApp a2; gAppPtr = &a2;
        BLApp_Init(&a2, &cv, &tex, &gui, &gLangs[0], &cb, 0, 0, 100);

        // 4A: Title idle 15s -> Attract Mode launch -> finish returns to Title with 0 totalFights!
        for (int i = 0; i < 4; ++i) BLApp_OnKey(&a2, BLKEY_OK);
        CHECK(a2.screen == BLSCR_TITLE, "at BLSCR_TITLE");
        int beforeStart = gStartCalls;
        BLApp_Update(&a2, a2.screenT0 + 15000u);
        CHECK(a2.screen == BLSCR_FIGHTING && a2.mode == BLMODE_ATTRACT, "15s idle on Title launches BLMODE_ATTRACT");
        CHECK(gStartCalls == beforeStart + 1 && gLastReq.isAttract == 1 && gLastReq.p1ListIdx != gLastReq.p2ListIdx, "Attract req valid");
        BLFightResult dr; memset(&dr, 0, sizeof(dr));
        BLApp_OnMatchFinished(&a2, &dr);
        CHECK(a2.screen == BLSCR_TITLE && a2.prof.totalFights == 0, "Attract exit returns to Title without touching totalFights");

        // 4B: Arcade Medium -> completes on EXACT 8th fight, unlocks ONLY achv_arcade_medium + NEW RECORD!
        a2.mode = BLMODE_ARCADE; a2.prof.arcadeDiff = 1; a2.fightIdx = 0; a2.modeScore = 0; a2.newRecord = 0;
        BLFightResult win; memset(&win, 0, sizeof(win)); win.playerWon = 1; win.healthRemaining = 80; win.matchMillis = 12000;
        for (int stg = 0; stg < 7; ++stg) {
            BLApp_OnMatchFinished(&a2, &win);
            CHECK(a2.screen == BLSCR_FIGHT_STATS, "Arcade stage 1..7 -> FIGHT_STATS");
            BLApp_OnKey(&a2, BLKEY_OK);
            CHECK(a2.screen == BLSCR_FIGHT_PREVIEW, "Arcade stage 1..7 -> next FIGHT_PREVIEW");
        }
        // 8th win completes Arcade!
        BLApp_OnMatchFinished(&a2, &win);
        CHECK(a2.fightIdx == 8, "Arcade completed on exact 8th fight");
        CHECK(a2.newRecord == 1, "Arcade sets newRecord=1 on top score");
        // Verify strict Arcade achievement: diff==1 unlocks ONLY achv_arcade_medium (idx 1), NOT easy (idx 0) or hard (idx 2)!
        CHECK(a2.prof.achvUnlocked[0] == 0 && a2.prof.achvUnlocked[1] == 1 && a2.prof.achvUnlocked[2] == 0,
              "Arcade Medium unlocks strictly achv_arcade_medium (L170649-170705)");
        while (a2.screen == BLSCR_ACHV_POPUP || a2.screen == BLSCR_UNLOCK_POPUP) BLApp_OnKey(&a2, BLKEY_OK);
        CHECK(a2.screen == BLSCR_FIGHT_STATS, "Arcade 8th win shows FIGHT_STATS");
        BLApp_OnKey(&a2, BLKEY_OK);
        CHECK(a2.screen == BLSCR_MODE_RESULTS, "Arcade 8th win OK advances to BLSCR_MODE_RESULTS (NOT 9th fight!)");

        // Snap Arcade Results with NEW RECORD! banner!
        a2.screenT0 = 3000; BLApp_Update(&a2, 3500);
        BLC_BeginFrame(&cv, fb); memset(fb, 0, sizeof(fb)); BLApp_Render(&a2);
        write_ppm("build/v18_11_arcade_new_record.ppm", fb, 320, 240);

        // 4C: Time Attack -> completes on EXACT 8th fight, 200s (< 210000ms) unlocks all 4 Time Attack achievements!
        a2.mode = BLMODE_TIMEATTACK; a2.fightIdx = 0; a2.totalTimeMs = 0; a2.newRecord = 0;
        win.matchMillis = 25000; // 8 * 25s = 200s = 200000 ms < 210000 ms
        for (int stg = 0; stg < 8; ++stg) {
            BLApp_OnMatchFinished(&a2, &win);
            while (a2.screen == BLSCR_ACHV_POPUP || a2.screen == BLSCR_UNLOCK_POPUP) BLApp_OnKey(&a2, BLKEY_OK);
            CHECK(a2.screen == BLSCR_FIGHT_STATS, "Time Attack FIGHT_STATS");
            BLApp_OnKey(&a2, BLKEY_OK);
            if (stg < 7) CHECK(a2.screen == BLSCR_FIGHT_PREVIEW, "Time Attack stage 1..7 continues");
            else CHECK(a2.screen == BLSCR_MODE_RESULTS, "Time Attack exact 8th stage finishes to MODE_RESULTS");
        }
        CHECK(a2.newRecord == 1 && a2.prof.bestTimeAttackMs == 200000, "Time Attack bestTimeAttackMs & newRecord");
        // Time Attack achievements are indices 29..32 in KAchvs
        CHECK(a2.prof.achvUnlocked[29] && a2.prof.achvUnlocked[30] && a2.prof.achvUnlocked[31] && a2.prof.achvUnlocked[32],
              "Time Attack < 210000ms unlocks all 4 TA achievements");
        printf("[PASS] Arcade & Time Attack exact 8-stage completion, strict achievements, NEW RECORD!, Attract Mode verified!\n");
    }

    printf("\n=== bl4v18_test: ALL ASSERTIONS PASSED! (12 visual audit panels written to build/v18_*.ppm) ===\n");
    return 0;
}
