// bl4app.cpp - Complete authentic original GUI screen engine & all game modes for Bruce Lee Dragon Warrior (v0.17.0).
// Pure C++98, zero STL, zero libc (safe on Symbian S60v3 without estlib/libc).
#include "bl4app.h"
#include "bl_meta.h"
#include "bl_story.h"
#include "bl_extras.h"
#include "bl_ngocsang.h"

static void m_zero(void* p, unsigned n) { unsigned char* b = (unsigned char*)p; for (unsigned i = 0; i < n; ++i) b[i] = 0; }
static void m_copy(void* d, const void* s, unsigned n) {
    unsigned char* dst = (unsigned char*)d;
    const unsigned char* src = (const unsigned char*)s;
    for (unsigned i = 0; i < n; ++i) dst[i] = src[i];
}
static int s_eq(const char* a, const char* b) {
    if (!a || !b) return a == b;
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}
static int s_eq_ci(const char* a, const char* b) {
    if (!a || !b) return a == b;
    while (*a && *b) {
        unsigned char ca = (unsigned char)*a++, cb = (unsigned char)*b++;
        if (ca >= 'A' && ca <= 'Z') ca = (unsigned char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (unsigned char)(cb + 32);
        if (ca != cb) return 0;
    }
    return *a == *b;
}
static void s_cpy(char* dst, const char* src, int maxLen) {
    if (!dst || maxLen <= 0) return;
    if (!src) { dst[0] = 0; return; }
    int i = 0;
    while (i + 1 < maxLen && src[i]) { dst[i] = src[i]; ++i; }
    dst[i] = 0;
}
static char* put_s(char* o, const char* s) { if (s) { while (*s) *o++ = *s++; } *o = 0; return o; }
static char* put_i(char* o, int v) {
    char t[16]; int n = 0;
    if (v < 0) { *o++ = '-'; v = -v; }
    do { t[n++] = (char)('0' + (v % 10)); v /= 10; } while (v);
    while (n) *o++ = t[--n];
    *o = 0;
    return o;
}
static char* put_2(char* o, int v) { if (v < 0) v = 0; *o++ = (char)('0' + (v / 10) % 10); *o++ = (char)('0' + (v % 10)); *o = 0; return o; }
static char* put_3(char* o, int v) { if (v < 0) v = 0; *o++ = (char)('0' + (v / 100) % 10); *o++ = (char)('0' + (v / 10) % 10); *o++ = (char)('0' + (v % 10)); *o = 0; return o; }

static void fmt_d(char* dst, int cap, const char* fmt, int val) {
    int o = 0;
    const char* p = fmt ? fmt : "";
    while (*p && o + 1 < cap) {
        if (p[0] == '%' && p[1] == 'd') {
            char nb[20]; put_i(nb, val);
            for (int i = 0; nb[i] && o + 1 < cap; ++i) dst[o++] = nb[i];
            p += 2;
        } else {
            dst[o++] = *p++;
        }
    }
    dst[o] = 0;
}

static void fmt_dd(char* dst, int cap, const char* fmt, int v1, int v2) {
    int o = 0, which = 0;
    const char* p = fmt ? fmt : "";
    while (*p && o + 1 < cap) {
        if (p[0] == '%' && p[1] == 'd') {
            char nb[20]; put_i(nb, which == 0 ? v1 : v2);
            which++;
            for (int i = 0; nb[i] && o + 1 < cap; ++i) dst[o++] = nb[i];
            p += 2;
        } else {
            dst[o++] = *p++;
        }
    }
    dst[o] = 0;
}

static void fmt_s(char* dst, int cap, const char* fmt, const char* str) {
    int o = 0;
    const char* p = fmt ? fmt : "";
    const char* s = str ? str : "";
    while (*p && o + 1 < cap) {
        if (p[0] == '%' && p[1] == 's') {
            for (int i = 0; s[i] && o + 1 < cap; ++i) dst[o++] = s[i];
            p += 2;
        } else {
            dst[o++] = *p++;
        }
    }
    dst[o] = 0;
}

// Original SFX indices in data/sfx.bsnd (verified from sfx.bsnd directory)
enum {
    SFX_BACK      = 4,    // back_bl_shout_short
    SFX_BONUS     = 9,    // bonus_2_kata_scream
    SFX_GONG      = 18,   // combat_loading_gong
    SFX_MOVE      = 155,  // menu_punch_2
    SFX_PLAY      = 169,  // select_play_bl_shout
    SFX_PAGEFLIP  = 178   // story_page_flip_short_version
};

static unsigned lcg_next(unsigned* s) {
    *s = (*s) * 1103515245u + 12345u;
    return (*s >> 16) & 0x7FFFu;
}

static const char* tr(const BLApp* a, const char* key) {
    if (!key || !key[0]) return "";
    if (a && a->lang) {
        const char* v = BLLang_Get(a->lang, key);
        if (v) return v;
    }
    return key;
}

static void play_sfx(BLApp* a, int idx) {
    if (a && a->cb.playSfx) a->cb.playSfx(a->cb.user, idx);
}

static void play_music(BLApp* a, const char* track) {
    if (!a || !a->cb.playMusic || !track || !track[0]) return;
    if (s_eq(a->curMusic, track)) return;
    s_cpy(a->curMusic, track, (int)sizeof(a->curMusic));
    a->cb.playMusic(a->cb.user, track);
}

static void apply_audio(BLApp* a) {
    if (a && a->cb.setAudio) {
        int sv = (a->prof.soundVol * 256) / 10;
        int mv = (a->prof.musicVol * 256) / 10;
        a->cb.setAudio(a->cb.user, sv, mv);
    }
}

static void save_prof(BLApp* a) {
    if (a && a->cb.saveProfile) a->cb.saveProfile(a->cb.user, &a->prof);
}

int BLApp_RoundsFromSetting(int v) {
    if (v <= 0) return 1;
    if (v == 1) return 2;
    if (v == 2) return 3;
    return 4;
}
int BLApp_TimeFromSetting(int v) {
    if (v == 0) return 30;
    if (v == 1) return 60;
    if (v == 2) return 90;
    if (v == 3) return 0;
    return 60;
}

// Default combat keymap (Android 2-button Profile 0): 2/8/4/6 move, 5 = Punch, * = Kick (Hold Down + 5/* = Low Attacks)
void BLApp_DefaultKeyMap(int keyMap[BLACT_STORAGE]) {
    keyMap[BLACT_UP]    = '2';
    keyMap[BLACT_DOWN]  = '8';
    keyMap[BLACT_LEFT]  = '4';
    keyMap[BLACT_RIGHT] = '6';
    keyMap[BLACT_PUNCH] = '5';
    keyMap[BLACT_KICK]  = '*';
    keyMap[6]           = 0;
    keyMap[7]           = 0;
}

const char* BLApp_KeyName(int kc) {
    static char buf[8];
    if (kc == BLKC_UP)    return "D-UP";
    if (kc == BLKC_DOWN)  return "D-DOWN";
    if (kc == BLKC_LEFT)  return "D-LEFT";
    if (kc == BLKC_RIGHT) return "D-RIGHT";
    if (kc == BLKC_OK)    return "OK";
    if (kc == BLKC_LSK)   return "LSK";
    if (kc == BLKC_SPACE) return "SPACE";
    if (kc >= 33 && kc <= 126) {
        buf[0] = (char)kc;
        buf[1] = 0;
        return buf;
    }
    return "?";
}

void BLApp_DefaultProfile(BLProfile* p) {
    m_zero(p, (unsigned)sizeof(*p));
    p->magic = 0x36504C42u; // 'BLP6'
    p->soundVol = 5;
    p->musicVol = 5;
    p->arcadeRounds = 0;
    p->arcadeTime = 1;
    p->arcadeDiff = 0;
    p->versusRounds = 1;
    p->versusTime = 1;
    p->versusDiff = 0;
    p->survivalTime = 1;
    p->survivalDiff = 0;
    p->timeAttackDiff = 0;
    p->language = BLLANG_EN;
    p->gfxPreset = 1;    // Default Level 1: Max FPS E72 (Full crisp 320x240)
    p->hwVol = 0;        // 0 = default max (10/10)
    p->shadowOpt = 1;    // Default OFF (independent toggle)
    p->cpsOpt = 1;       // Default OFF (independent toggle)
    p->sceneAnimOpt = 1; // Default OFF (independent toggle)
    BLApp_DefaultKeyMap(p->keyMap);
    for (int i = 0; i < 7; ++i) p->stylePick[i] = 0;
    for (int s = 0; s < 3; ++s) {
        p->storySlots[s].used = 0;
        p->storySlots[s].level = 1;
        p->storySlots[s].curEvent = -1;
    }
    p->activeSlot = 0;
    p->newStoryDiff = 0;
}

// ============================================================================
// Unified 117-ID CUnlocker & Achievements
// ============================================================================

static int find_unlock_id(int type, int param) {
    for (int i = 0; i < BL_MAX_UNLOCK_IDS; ++i) {
        if (KUnlockItems[i].valid && KUnlockItems[i].type == type && KUnlockItems[i].param == param)
            return i;
    }
    return -1;
}

int BLApp_IsFighterUnlocked(const BLApp* a, int charIdx) {
    if (!a || charIdx < 0 || charIdx >= BL_NUM_CHARS) return 0;
    if (a->prof.unlockAllFlag || KCharMeta[charIdx].alwaysAvail) return 1;
    int id = find_unlock_id(BLUNL_FIGHTER, charIdx);
    return (id >= 0 && id < 120) ? (a->prof.unlockedIds[id] != 0) : 1;
}

int BLApp_IsSceneryUnlocked(const BLApp* a, int scnIdx) {
    if (!a || scnIdx < 0 || scnIdx >= BL_NUM_SCENES) return 0;
    if (a->prof.unlockAllFlag || KSceneMeta[scnIdx].alwaysAvail) return 1;
    int id = find_unlock_id(BLUNL_SCENERY, scnIdx);
    return (id >= 0 && id < 120) ? (a->prof.unlockedIds[id] != 0) : 1;
}

int BLApp_IsProfileUnlocked(const BLApp* a, int profIdx) {
    if (!a || profIdx < 0 || profIdx >= BL_NUM_PROFILES) return 0;
    if (a->prof.unlockAllFlag || KUniqueProfiles[profIdx].alwaysAvail) return 1;
    int id = find_unlock_id(BLUNL_PROFILE, profIdx);
    return (id >= 0 && id < 120) ? (a->prof.unlockedIds[id] != 0) : 1;
}

int BLApp_IsStyleMoveUnlocked(const BLApp* a, int moveIdx) {
    if (!a || moveIdx < 0 || moveIdx >= BL_STYLE_MOVES) return 0;
    if (a->prof.unlockAllFlag || KStyleMoves[moveIdx].alwaysAvail) return 1;
    int id = find_unlock_id(BLUNL_STYLE, moveIdx);
    return (id >= 0 && id < 120) ? (a->prof.unlockedIds[id] != 0) : 1;
}

int BLApp_IsArtUnlocked(const BLApp* a, int artIdx) {
    if (!a || artIdx < 0 || artIdx >= BL_NUM_ARTS) return 0;
    if (a->prof.unlockAllFlag || KArtMeta[artIdx].alwaysAvail) return 1;
    int id = find_unlock_id(BLUNL_ART, artIdx);
    return (id >= 0 && id < 120) ? (a->prof.unlockedIds[id] != 0) : 1;
}

static void queue_achv(BLApp* a, int idx) {
    if (idx < 0 || idx >= BL_NUM_ACHVS || a->prof.achvUnlocked[idx]) return;
    a->prof.achvUnlocked[idx] = 1;
    int next = (a->achvQTail + 1) & 31;
    if (next != a->achvQHead) {
        a->achvQueue[a->achvQTail] = idx;
        a->achvQTail = next;
    }
}

// CUnlocker::UnlockItem (0x18226c)
static int unlock_item_by_id(BLApp* a, int uid) {
    if (uid < 0 || uid >= BL_MAX_UNLOCK_IDS || !KUnlockItems[uid].valid) return 0;
    if (a->prof.unlockedIds[uid]) return 0;
    a->prof.unlockedIds[uid] = 1;
    // Keep legacy unlockDone synced
    for (int i = 0; i < BL_NUM_EXP_UNLOCKS && i < 44; ++i) {
        if (KStoryExpUnlocks[i].id == uid) a->prof.unlockDone[i] = 1;
    }
    int next = (a->unlQTail + 1) & 31;
    if (next != a->unlQHead) {
        a->unlQueue[a->unlQTail] = uid;
        a->unlQTail = next;
    }
    return 1;
}

static int find_achv_by_key(const char* key) {
    for (int i = 0; i < BL_NUM_ACHVS; ++i)
        if (s_eq(KAchvs[i].descKey, key)) return i;
    return -1;
}

static void reach_achv(BLApp* a, const char* key) {
    int i = find_achv_by_key(key);
    if (i >= 0) queue_achv(a, i);
}

static void check_story_exp_unlocks(BLApp* a, int exp) {
    for (int i = 0; i < BL_NUM_EXP_UNLOCKS; ++i) {
        if (exp >= KStoryExpUnlocks[i].expNeeded) {
            unlock_item_by_id(a, KStoryExpUnlocks[i].id);
        }
    }
}

// Exact trigger thresholds verified from RegisterLastFightVariables @ 0x16ca6c & achievements.list
static void check_stat_achievements(BLApp* a) {
    if (a->prof.totalPerfects >= 5)  reach_achv(a, "achv_perfects_5");
    if (a->prof.totalPerfects >= 15) reach_achv(a, "achv_perfects_15");
    if (a->prof.totalPerfects >= 25) reach_achv(a, "achv_perfects_25");

    if (a->prof.totalEndMoves >= 5)  reach_achv(a, "achv_final_attacks_5");
    if (a->prof.totalEndMoves >= 15) reach_achv(a, "achv_final_attacks_15");
    if (a->prof.totalEndMoves >= 25) reach_achv(a, "achv_final_attacks_25");

    if (a->prof.totalGrabs >= 5)     reach_achv(a, "achv_grabs_5");
    if (a->prof.totalGrabs >= 15)    reach_achv(a, "achv_grabs_15");
    if (a->prof.totalGrabs >= 25)    reach_achv(a, "achv_grabs_25");

    if (a->prof.totalGreats >= 5)    reach_achv(a, "achv_greats_5");
    if (a->prof.totalGreats >= 15)   reach_achv(a, "achv_greats_15");
    if (a->prof.totalGreats >= 25)   reach_achv(a, "achv_greats_25");

    if (a->prof.totalVersusWins >= 1)  reach_achv(a, "achv_versus_1");
    if (a->prof.totalVersusWins >= 5)  reach_achv(a, "achv_versus_5");
    if (a->prof.totalVersusWins >= 15) reach_achv(a, "achv_versus_15");
    if (a->prof.totalVersusWins >= 25) reach_achv(a, "achv_versus_25");
    if (a->prof.totalVersusWins >= 50) reach_achv(a, "achv_versus_50");

    if (a->prof.topSurvivalWins >= 5)  reach_achv(a, "achv_survival_5");
    if (a->prof.topSurvivalWins >= 10) reach_achv(a, "achv_survival_10");
    if (a->prof.topSurvivalWins >= 20) reach_achv(a, "achv_survival_20");

    if (a->prof.completedSideEvents >= 5)  reach_achv(a, "achv_events_5");
    if (a->prof.completedSideEvents >= 10) reach_achv(a, "achv_events_10");
    if (a->prof.completedSideEvents >= 25) reach_achv(a, "achv_events_25");
}

void BLApp_UnlockAll(BLApp* a) {
    if (!a) return;
    a->prof.unlockAllFlag = 1;
    for (int i = 0; i < BL_NUM_ACHVS; ++i) a->prof.achvUnlocked[i] = 1;
    for (int i = 0; i < BL_NUM_EXP_UNLOCKS && i < 44; ++i) a->prof.unlockDone[i] = 1;
    for (int i = 0; i < BL_MAX_UNLOCK_IDS; ++i) if (KUnlockItems[i].valid) a->prof.unlockedIds[i] = 1;
    if (a->prof.storyExp < 20000) a->prof.storyExp = 20000;
    save_prof(a);
}

// Exact CreateOpponentsRandomSequence @ 0x20f00c & CreateSceneriesRandomSequence @ 0x20ed68:
// Picks 1 random skin from each of the 9 OTHER unique fighters (ignoring lock state!) + all 10 sceneries.
static void shuffle_sequences(BLApp* a) {
    int myUniq = KCharMeta[a->p1Char % BL_NUM_CHARS].uniqueIdx;
    int n = 0;
    for (int u = 0; u < BL_NUM_PROFILES; ++u) {
        if (u == myUniq) continue;
        int skins[4], ns = 0;
        for (int c = 0; c < BL_NUM_CHARS && ns < 4; ++c) {
            if (KCharMeta[c].uniqueIdx == u) skins[ns++] = c;
        }
        if (ns > 0) a->oppSeq[n++] = skins[lcg_next(&a->rng) % (unsigned)ns];
    }
    for (int i = 0; i < n; ++i) {
        int j = (int)(lcg_next(&a->rng) % (unsigned)n);
        int t = a->oppSeq[i]; a->oppSeq[i] = a->oppSeq[j]; a->oppSeq[j] = t;
    }
    // Pad remaining slots cleanly for Survival runs beyond 9 wins
    while (n < BL_NUM_CHARS) {
        int c = (int)(lcg_next(&a->rng) % (unsigned)BL_NUM_CHARS);
        a->oppSeq[n++] = c;
    }
    for (int i = 0; i < BL_NUM_SCENES; ++i) a->scnSeq[i] = i;
    for (int i = 0; i < BL_NUM_SCENES; ++i) {
        int j = (int)(lcg_next(&a->rng) % (unsigned)BL_NUM_SCENES);
        int t = a->scnSeq[i]; a->scnSeq[i] = a->scnSeq[j]; a->scnSeq[j] = t;
    }
}

// ============================================================================
// Story Mode Core (CBruceLeeStoryMode @ 0x1f44ac..0x20593c & CStoryModeMap)
// ============================================================================

static BLStorySlot* active_slot(BLApp* a) {
    if (a->prof.activeSlot < 0 || a->prof.activeSlot > 2) a->prof.activeSlot = 0;
    return &a->prof.storySlots[a->prof.activeSlot];
}

static const BLStorySlot* active_slot_c(const BLApp* a) {
    int idx = (a->prof.activeSlot >= 0 && a->prof.activeSlot <= 2) ? a->prof.activeSlot : 0;
    return &a->prof.storySlots[idx];
}

static int story_any_slot_used(const BLApp* a) {
    for (int i = 0; i < 3; ++i) if (a->prof.storySlots[i].used) return 1;
    return 0;
}

// CBruceLeeStoryMode::StoryNewChapter (0x1f8c60)
static void story_new_chapter(BLStorySlot* s, int chIdx) {
    if (chIdx < 0) chIdx = 0;
    if (chIdx >= BL_STORY_NCHAPTERS) chIdx = BL_STORY_NCHAPTERS - 1;
    s->chapter = (unsigned char)chIdx;
    s->completedMask = 0;
    s->curEvent = -1;
    s->curSub = 0;
    s->curSubFight = 0;
    s->eventAccScore = 0;
    s->eventTimeMs = 0;
    s->qCount = 0;
    const BLStoryChapter& ch = KStoryChapters[chIdx];
    for (int i = 0; i < ch.evCount && s->qCount < 16; ++i) {
        if (KStoryEvents[ch.evStart + i].type != 0) {
            s->queue[s->qCount++] = (unsigned char)i;
        }
    }
}

// CBruceLeeStoryMode::StoryEventCanBePlayed
static int story_event_can_play(const BLStorySlot* s, int chIdx, int localIdx) {
    const BLStoryChapter& ch = KStoryChapters[chIdx % BL_STORY_NCHAPTERS];
    if (localIdx < 0 || localIdx >= ch.evCount) return 0;
    const BLStoryEvent& ev = KStoryEvents[ch.evStart + localIdx];
    if (ev.reqExp > 0 && s->exp < ev.reqExp) return 0;
    for (int r = 0; r < 2; ++r) {
        if (ev.reqComp[r] >= 0) {
            if (((s->completedMask >> ev.reqComp[r]) & 1u) == 0u) return 0;
        }
    }
    return 1;
}

// CBruceLeeStoryMode::StoryIsEventAvailable (0x203db0)
static int story_is_event_available(const BLStorySlot* s, int chIdx, int localIdx) {
    const BLStoryChapter& ch = KStoryChapters[chIdx % BL_STORY_NCHAPTERS];
    if (localIdx < 0 || localIdx >= ch.evCount) return 0;
    const BLStoryEvent& ev = KStoryEvents[ch.evStart + localIdx];
    if (ev.type == 0) {
        // story_event: disappears once completed!
        if ((s->completedMask >> localIdx) & 1u) return 0;
        return story_event_can_play(s, chIdx, localIdx);
    }
    // Side events: only the FIRST 2 playable side events in s->queue[] appear on the map!
    int playable = 0;
    for (int k = 0; k < (int)s->qCount; ++k) {
        int qi = (int)s->queue[k];
        if (story_event_can_play(s, chIdx, qi)) {
            playable++;
            if (qi == localIdx) return (playable <= 2) ? 1 : 0;
        }
    }
    return 0;
}

// CBruceLeeStoryMode::GetStoryFirstAutomaticEvent (0x2047fc)
static int story_first_auto_event(const BLStorySlot* s) {
    const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
    for (int i = 0; i < ch.evCount; ++i) {
        const BLStoryEvent& ev = KStoryEvents[ch.evStart + i];
        if (ev.autoLaunch && story_is_event_available(s, s->chapter, i)) return i;
    }
    return -1;
}

static int story_first_map_event(const BLStorySlot* s) {
    const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
    // Prefer an available story_event first so the main plot icon is highlighted on entry
    for (int i = 0; i < ch.evCount; ++i) {
        if (KStoryEvents[ch.evStart + i].type == 0 && story_is_event_available(s, s->chapter, i))
            return i;
    }
    for (int i = 0; i < ch.evCount; ++i) {
        if (story_is_event_available(s, s->chapter, i)) return i;
    }
    return ch.evCount; // fallback to Bruce profile button if nothing else
}

static void story_update_level_and_exp_unlocks(BLApp* a, BLStorySlot* s) {
    if (s->exp > a->prof.storyExp) a->prof.storyExp = s->exp;
    if ((int)s->chapter > a->prof.storyChapter) a->prof.storyChapter = s->chapter;
    while (s->level < 50 && s->exp >= (int)KStoryXpTable[s->level]) {
        s->level++;
        a->levelUpPending = 1;
    }
    check_story_exp_unlocks(a, s->exp);
}

static void goto_screen(BLApp* a, BLScreen scr, int defaultSel = 0);
static void story_launch_state(BLApp* a);
static void story_play_subevent(BLApp* a);
static void story_complete_current_event(BLApp* a);

// Show any queued Unlock / LevelUp / Achievement popups before nextScreen (or Story resume)
static void drain_popups_or_goto(BLApp* a, BLScreen nextScr, int nextSel, int resumeStory) {
    a->afterPopupScreen = nextScr;
    a->afterPopupSel = nextSel;
    a->afterPopupResumeStory = resumeStory;
    if (a->unlQHead != a->unlQTail) {
        goto_screen(a, BLSCR_UNLOCK_POPUP, 0);
        return;
    }
    if (a->levelUpPending) {
        a->levelUpPending = 0;
        goto_screen(a, BLSCR_LEVEL_UP, 0);
        return;
    }
    if (a->achvQHead != a->achvQTail) {
        goto_screen(a, BLSCR_ACHV_POPUP, 0);
        return;
    }
    if (resumeStory) {
        if (a->storyCreditsPending) {
            a->storyCreditsPending = 0;
            a->creditsIdx = 0;
            a->scrollY = 0;
            play_music(a, "tournament_night_bl"); // PlayCreditsMusic @ 0x1a18b4
            goto_screen(a, BLSCR_CREDITS_ROLL, 0);
            return;
        }
        BLStorySlot* s = active_slot(a);
        if (s->curEvent >= 0) {
            story_play_subevent(a);
            return;
        }
        story_launch_state(a);
        return;
    }
    goto_screen(a, nextScr, nextSel);
}

static void goto_screen_or_popups(BLApp* a, BLScreen nextScr, int nextSel) {
    drain_popups_or_goto(a, nextScr, nextSel, 0);
}

static void goto_screen(BLApp* a, BLScreen scr, int defaultSel) {
    a->screen = scr;
    a->screenT0 = a->nowMs;
    a->sel = defaultSel;
    a->subSel = 0;
    a->scrollY = 0;
    a->pageIdx = 0;
    a->waitingKey = 0;
    a->stylePreviewFull = 0;

    switch (scr) {
        case BLSCR_TITLE:
        case BLSCR_MAINMENU:
            BLMenuBg_SetPic(&a->bg, 0, a->nowMs);
            play_music(a, "main_theme_bl");
            break;
        case BLSCR_PLAYMENU:
            BLMenuBg_SetPic(&a->bg, 1, a->nowMs);
            play_music(a, "main_theme_bl");
            break;
        case BLSCR_STORY_CONTINUE:
        case BLSCR_STORY_NEW_SELECT:
        case BLSCR_STORY_LOAD_SELECT:
            BLMenuBg_SetPic(&a->bg, 2, a->nowMs);
            play_music(a, "main_theme_bl");
            break;
        case BLSCR_STORY_MAP:
            play_music(a, "map_bl");
            break;
        case BLSCR_MODE_CONFIG:
        case BLSCR_TRAINING_ROOT:
        case BLSCR_TRAINING_MENU:
        case BLSCR_STYLE_EDITOR:
            if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_TIMEATTACK) BLMenuBg_SetPic(&a->bg, 3, a->nowMs);
            else if (a->mode == BLMODE_VERSUS) BLMenuBg_SetPic(&a->bg, 4, a->nowMs);
            else if (a->mode == BLMODE_TRAINING) BLMenuBg_SetPic(&a->bg, 5, a->nowMs);
            else if (a->mode == BLMODE_SURVIVAL) BLMenuBg_SetPic(&a->bg, 2, a->nowMs);
            if (!a->fromStoryProfile) play_music(a, "main_theme_bl");
            break;
        case BLSCR_PLAYER_PROFILE:
        case BLSCR_STORY_PROFILE:
        case BLSCR_STATS:
        case BLSCR_ACHIEVEMENTS:
        case BLSCR_FIGHTER_GALLERY_SELECT:
        case BLSCR_FIGHTER_GALLERY:
            BLMenuBg_SetPic(&a->bg, 6, a->nowMs);
            break;
        case BLSCR_FIGHT_PREVIEW:
            a->vsStage = 0;
            a->vsSlideT0 = a->nowMs;
            play_sfx(a, SFX_GONG);
            break;
        case BLSCR_ACHV_POPUP:
        case BLSCR_UNLOCK_POPUP:
        case BLSCR_LEVEL_UP:
            play_sfx(a, SFX_BONUS);
            break;
        default:
            break;
    }
}

static void pick_loading_tip(BLApp* a, const char* preferred) {
    if (preferred && preferred[0]) {
        s_cpy(a->loadingTipKey, preferred, (int)sizeof(a->loadingTipKey));
        return;
    }
    static const char* const KTips[7] = {
        "loading1", "loading2", "loading3", "loading4", "loading5", "loading6", "loading7"
    };
    s_cpy(a->loadingTipKey, KTips[lcg_next(&a->rng) % 7u], (int)sizeof(a->loadingTipKey));
}

// CBruceLeeStoryMode::PlayStorySubEvent (0x1f7600+)
static void story_play_subevent(BLApp* a) {
    BLStorySlot* s = active_slot(a);
    const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
    if (s->curEvent < 0 || s->curEvent >= ch.evCount) {
        s->curEvent = -1;
        story_launch_state(a);
        return;
    }
    const BLStoryEvent& ev = KStoryEvents[ch.evStart + s->curEvent];
    while (s->curSub < ev.subCount) {
        const BLStorySub& sub = KStorySubs[ev.subStart + s->curSub];
        if (sub.type == BSUB_UNLOCK) {
            int uid = (int)sub.timeSec;
            s->curSub++;
            int newly = unlock_item_by_id(a, uid);
            save_prof(a);
            if (newly) {
                drain_popups_or_goto(a, BLSCR_STORY_MAP, 0, 1);
                return;
            }
            continue;
        }
        if (sub.type == BSUB_PIC) {
            if (sub.music && sub.music[0]) play_music(a, sub.music);
            goto_screen(a, BLSCR_STORY_PICTURE, 0);
            return;
        }
        // Combat subevent: BSUB_VS, BSUB_ARCADE, BSUB_SURVIVAL, BSUB_TIMEATTACK
        a->p1Char = sub.player;
        a->p2Char = sub.opp[s->curSubFight < sub.nOpp ? s->curSubFight : 0];
        a->scenery = sub.scenery;
        pick_loading_tip(a, sub.textKey);
        goto_screen(a, BLSCR_FIGHT_PREVIEW, 0);
        return;
    }
    story_complete_current_event(a);
}

// CBruceLeeStoryMode::StoryCurrentEventComplete (0x204c24)
static void story_complete_current_event(BLApp* a) {
    BLStorySlot* s = active_slot(a);
    const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
    if (s->curEvent >= 0 && s->curEvent < ch.evCount) {
        int localIdx = s->curEvent;
        const BLStoryEvent& ev = KStoryEvents[ch.evStart + localIdx];
        s->completedMask |= (1u << localIdx);
        int gIdx = ch.evStart + localIdx;
        if (gIdx >= 0 && gIdx < 64) a->prof.storyCompleted[gIdx] = 1;

        if (ev.type != 0) {
            // Side event: rotate to the back of eventsqueue & count toward achv_events_5/10/25
            for (int k = 0; k < (int)s->qCount; ++k) {
                if ((int)s->queue[k] == localIdx) {
                    for (int j = k; j + 1 < (int)s->qCount; ++j) s->queue[j] = s->queue[j + 1];
                    s->queue[s->qCount - 1] = (unsigned char)localIdx;
                    break;
                }
            }
            a->prof.completedSideEvents++;
        } else if (ev.chapterEnd) {
            static const char* const KChapAchv[5] = {
                "achv_finish_chapter_1", "achv_finish_chapter_2", "achv_finish_chapter_3",
                "achv_finish_chapter_4", "achv_finish_chapter_5"
            };
            int cIdx = s->chapter % 5;
            reach_achv(a, KChapAchv[cIdx]);
            if (cIdx == 4) {
                reach_achv(a, "achv_story_completed_easy");
                if (s->difficulty >= 1) reach_achv(a, "achv_story_completed_medium");
                if (s->difficulty >= 2) reach_achv(a, "achv_story_completed_hard");
                s->finished = 1;
                if (!s->creditsPlayed) {
                    s->creditsPlayed = 1;
                    a->storyCreditsPending = 1;
                }
            } else {
                story_new_chapter(s, cIdx + 1);
            }
        }
    }
    s->curEvent = -1;
    s->curSub = 0;
    s->curSubFight = 0;
    s->eventAccScore = 0;
    s->eventTimeMs = 0;
    story_update_level_and_exp_unlocks(a, s);
    check_stat_achievements(a);
    save_prof(a);
    drain_popups_or_goto(a, BLSCR_STORY_MAP, 0, 1);
}

// LaunchStoryState (0x19f894)
static void story_launch_state(BLApp* a) {
    BLStorySlot* s = active_slot(a);
    if (a->unlQHead != a->unlQTail || a->levelUpPending || a->achvQHead != a->achvQTail || a->storyCreditsPending) {
        drain_popups_or_goto(a, BLSCR_STORY_MAP, 0, 1);
        return;
    }
    int autoIdx = story_first_auto_event(s);
    if (autoIdx >= 0) {
        s->curEvent = (short)autoIdx;
        s->curSub = 0;
        s->curSubFight = 0;
        s->eventAccScore = 0;
        s->eventTimeMs = 0;
        a->survivalHp = 100;
        save_prof(a);
        story_play_subevent(a);
        return;
    }
    s->curEvent = -1;
    if (!story_is_event_available(s, s->chapter, a->storyMapSel)) {
        a->storyMapSel = story_first_map_event(s);
    }
    goto_screen(a, BLSCR_STORY_MAP, 0);
}

static void story_start_new(BLApp* a, int slotIdx) {
    if (slotIdx < 0 || slotIdx > 2) slotIdx = 0;
    a->prof.activeSlot = slotIdx;
    BLStorySlot* s = &a->prof.storySlots[slotIdx];
    m_zero(s, (unsigned)sizeof(*s));
    s->used = 1;
    s->difficulty = (unsigned char)(a->prof.newStoryDiff % 3);
    s->level = 1;
    story_new_chapter(s, 0);
    a->storyMapSel = 0;
    save_prof(a);
    story_launch_state(a);
}

static void story_continue_slot(BLApp* a, int slotIdx) {
    if (slotIdx < 0 || slotIdx > 2) slotIdx = 0;
    a->prof.activeSlot = slotIdx;
    BLStorySlot* s = &a->prof.storySlots[slotIdx];
    save_prof(a);
    if (s->curEvent >= 0 && s->curSub > 0) {
        a->survivalHp = 100;
        story_play_subevent(a);
        return;
    }
    story_launch_state(a);
}

// Find preview scenery & opponent for storymapeventdetails (scans past leading BSUB_PIC subevents)
static void story_event_preview_info(const BLStoryEvent& ev, int* outScenery, int* outOpp) {
    *outScenery = 2;
    *outOpp = 4;
    for (int i = 0; i < ev.subCount; ++i) {
        const BLStorySub& sub = KStorySubs[ev.subStart + i];
        if (sub.type == BSUB_VS || sub.type == BSUB_ARCADE || sub.type == BSUB_SURVIVAL || sub.type == BSUB_TIMEATTACK) {
            *outScenery = sub.scenery;
            *outOpp = sub.opp[0];
            return;
        }
    }
}

void BLApp_Init(BLApp* a, BLCanvas* cv, BLGuiTexPack* tex, const BLGuiRes* gui, const BLLang* lang,
                const BLAppCallbacks* cb, const void* savedData, int savedLen, unsigned nowMs) {
    m_zero(a, (unsigned)sizeof(*a));
    a->cv = cv; a->tex = tex; a->gui = gui; a->lang = lang;
    if (cb) a->cb = *cb;
    a->nowMs = nowMs;
    a->rng = (nowMs ^ 0x5A3C1E79u) | 1u;
    BLApp_DefaultProfile(&a->prof);
    if (savedData && savedLen >= 4) {
        unsigned magic = 0;
        m_copy(&magic, savedData, 4);
        if (magic == 0x36504C42u && savedLen == (int)sizeof(BLProfile)) {
            m_copy(&a->prof, savedData, (unsigned)sizeof(BLProfile));
        } else if ((magic == 0x35504C42u || magic == 0x34504C42u || magic == 0x33504C42u || magic == 0x32504C42u || magic == 0x31504C42u) && savedLen < (int)sizeof(BLProfile)) {
            // Migrate v0.14..v0.49 ('BLP1'..'BLP5') cleanly to 'BLP6' (preserves progress; defaults new Dev Intro/Outro to AUTO=0)
            m_copy(&a->prof, savedData, (unsigned)savedLen);
            a->prof.magic = 0x36504C42u;
            if (magic != 0x35504C42u) {
                a->prof.cpsOpt = 1;
                a->prof.sceneAnimOpt = 1;
                if (a->prof.shadowOpt == 0) a->prof.shadowOpt = 1;
            }
            if (magic != 0x35504C42u && magic != 0x34504C42u && magic != 0x33504C42u) {
                for (int i = 0; i < BL_NUM_EXP_UNLOCKS && i < 44; ++i) {
                    if (a->prof.unlockDone[i]) {
                        int uid = KStoryExpUnlocks[i].id;
                        if (uid >= 0 && uid < 120) a->prof.unlockedIds[uid] = 1;
                    }
                }
                if (a->prof.unlockAllFlag) {
                    for (int i = 0; i < BL_MAX_UNLOCK_IDS; ++i)
                        if (KUnlockItems[i].valid) a->prof.unlockedIds[i] = 1;
                }
            }
        }
    }
    if (a->prof.language < 0 || a->prof.language >= BLLANG_COUNT) a->prof.language = BLLANG_EN;
    if (a->prof.gfxPreset < 1 || a->prof.gfxPreset > 8) a->prof.gfxPreset = 1;
    if (a->prof.hwVol > 11) a->prof.hwVol = 0;
    if (a->prof.shadowOpt != 1 && a->prof.shadowOpt != 2) a->prof.shadowOpt = 1;
    if (a->prof.cpsOpt != 1 && a->prof.cpsOpt != 2) a->prof.cpsOpt = 1;
    if (a->prof.sceneAnimOpt != 1 && a->prof.sceneAnimOpt != 2) a->prof.sceneAnimOpt = 1;
    if (a->prof.keyMap[0] == 0) {
        BLApp_DefaultKeyMap(a->prof.keyMap);
    } else if (a->prof.keyMap[6] != 0 || a->prof.keyMap[7] != 0) {
        // Auto-migrate legacy 4-button (HP/LP/HK/LK = 5/0/*/#) save cleanly to authentic Android 2-button (Punch=5, Kick=*)
        if (a->prof.keyMap[4] == '5' && a->prof.keyMap[5] == '0' && a->prof.keyMap[6] == '*' && a->prof.keyMap[7] == '#') {
            a->prof.keyMap[BLACT_PUNCH] = '5';
            a->prof.keyMap[BLACT_KICK]  = '*';
        } else {
            if (a->prof.keyMap[BLACT_PUNCH] == 0) a->prof.keyMap[BLACT_PUNCH] = '5';
            if (a->prof.keyMap[BLACT_KICK]  == 0) a->prof.keyMap[BLACT_KICK]  = '*';
        }
        a->prof.keyMap[6] = 0;
        a->prof.keyMap[7] = 0;
    } else if (savedData && savedLen >= 4) {
        unsigned origMagic = 0;
        m_copy(&origMagic, savedData, 4);
        // Upgrade v0.48 BLP4 unmodified default (2/8/4/6/5/0) to v0.49+ default Kick='*'
        if (origMagic != 0x35504C42u && origMagic != 0x36504C42u &&
            a->prof.keyMap[BLACT_UP] == '2' && a->prof.keyMap[BLACT_DOWN] == '8' &&
            a->prof.keyMap[BLACT_LEFT] == '4' && a->prof.keyMap[BLACT_RIGHT] == '6' &&
            a->prof.keyMap[BLACT_PUNCH] == '5' && a->prof.keyMap[BLACT_KICK] == '0') {
            a->prof.keyMap[BLACT_KICK] = '*';
        }
    }
    if (a->prof.activeSlot < 0 || a->prof.activeSlot > 2) a->prof.activeSlot = 0;
    if (a->prof.newStoryDiff < 0 || a->prof.newStoryDiff > 2) a->prof.newStoryDiff = 0;
    for (int i = 0; i < 7; ++i) {
        if (a->prof.stylePick[i] < 0 || a->prof.stylePick[i] >= KStyleSlotCount[i]) a->prof.stylePick[i] = 0;
    }

    BLMenuBg_Init(&a->bg, nowMs, a->rng);
    // Authentic initial unlocked selections (always_available = true in characters.list & sceneries.list)
    a->p1Char = 2;   // Bruce Lee C (Tank)
    a->p2Char = 4;   // Shen Lo
    a->scenery = 0;  // Market Day
    a->trainAiMode = 0;
    a->trainLesson = 0;
    apply_audio(a);
    if (a->prof.language != BLLANG_EN && a->cb.setLanguage) {
        a->cb.setLanguage(a->cb.user, a->prof.language);
    }
    if (a->cb.setGraphics) {
        a->cb.setGraphics(a->cb.user, (int)a->prof.gfxPreset);
    }
    if (a->cb.setShadows) {
        a->cb.setShadows(a->cb.user, (int)a->prof.shadowOpt);
    }
    if (a->cb.setCps) {
        a->cb.setCps(a->cb.user, (int)a->prof.cpsOpt);
    }
    if (a->cb.setSceneAnim) {
        a->cb.setSceneAnim(a->cb.user, (int)a->prof.sceneAnimOpt);
    }
    goto_screen(a, BLSCR_LOGO_DLE, 0);
}

// ============================================================================
// Widget rendering & Multi-Page Text Pagination helpers
// ============================================================================

static void ui_widget_rect(const BLApp* a, const char* uiName, const char* wName,
                           float* x, float* y, float* w, float* h) {
    if (!a || !a->gui) return;
    BLGNode root;
    if (!BLGuiRes_Find(a->gui, uiName, &root)) return;
    BLGNode lay = BLGuiRes_Get(a->gui, root, "layout");
    if (!lay.p) return;
    int n = BLGuiRes_Count(lay);
    for (int i = 0; i < n; ++i) {
        BLGNode wi = BLGuiRes_At(lay, i);
        const char* nm = BLGuiRes_AsStr(a->gui, BLGuiRes_Get(a->gui, wi, "name"));
        if (nm && s_eq(nm, wName)) {
            BLGNode nx = BLGuiRes_Get(a->gui, wi, "x");
            BLGNode ny = BLGuiRes_Get(a->gui, wi, "y");
            BLGNode nw = BLGuiRes_Get(a->gui, wi, "width");
            BLGNode nh = BLGuiRes_Get(a->gui, wi, "height");
            if (nx.p) *x = BLGuiRes_AsReal(nx);
            if (ny.p) *y = BLGuiRes_AsReal(ny);
            if (nw.p) *w = BLGuiRes_AsReal(nw);
            if (nh.p) *h = BLGuiRes_AsReal(nh);
            return;
        }
    }
}

static void draw_bllabel_fx(BLApp* a, float x, float y, float w, float h, const char* text,
                            int fontId, int align, float borderOff, bool underline, int effect,
                            int r, int g, int b, int alpha) {
    static unsigned char up[256];
    BLText_Utf8ToUpper((const unsigned char*)text, up, (int)sizeof(up));
    BLC_PushSection(a->cv, x, y, w, h);
    int tw = 0, th = 0;
    if (align == BLTXT_LEFT) {
        BLC_DrawText(a->cv, fontId, (const char*)up, borderOff, 0.0f, (int)w, (int)h,
                     BLTXT_LEFT, effect, 0, r, g, b, alpha, true, &tw, &th);
        if (underline && tw > 0) {
            BLC_DrawRect(a->cv, 0.0f, (float)th + 4.0f, borderOff + (float)tw, 1.0f, r, g, b, alpha);
        }
    } else {
        BLC_DrawText(a->cv, fontId, (const char*)up, w - borderOff, 0.0f, (int)w, (int)h,
                     align, effect, 0, r, g, b, alpha, true, &tw, &th);
        if (underline && tw > 0) {
            float ux = (align == BLTXT_RIGHT) ? (w - (float)tw - borderOff) : (w - borderOff - (float)tw * 0.5f);
            BLC_DrawRect(a->cv, ux, (float)th + 4.0f, w - ux, 1.0f, r, g, b, alpha);
        }
    }
    BLC_PopSection(a->cv);
}

static void draw_bllabel(BLApp* a, float x, float y, float w, float h, const char* text,
                         int fontId, int align, float borderOff, bool underline,
                         int r, int g, int b, int alpha) {
    draw_bllabel_fx(a, x, y, w, h, text, fontId, align, borderOff, underline, BLTXT_SHADOW, r, g, b, alpha);
}

static void draw_label(BLApp* a, float x, float y, float w, float h, const char* text,
                       int fontId, int align, int valign, int effect, bool uppercase,
                       int r, int g, int b, int alpha) {
    static unsigned char up[1024];
    const char* s = text ? text : "";
    if (uppercase) {
        BLText_Utf8ToUpper((const unsigned char*)s, up, (int)sizeof(up));
        s = (const char*)up;
    }
    BLC_PushSection(a->cv, x, y, w, h);
    int tw = 0, th = 0;
    BLC_MeasureTextCached(a->cv, fontId, s, (int)w, (int)h, align, effect, 0, &tw, &th);
    int useH = th;
    if (valign != 0 && a->cv && a->cv->fonts && fontId >= 0 && fontId < a->cv->fonts->count && a->cv->fonts->fonts[fontId]) {
        int pad = (effect == BLTXT_BIGSTROKE) ? 3 : ((effect == BLTXT_STROKE || effect == BLTXT_SHADOW) ? 2 : 0);
        int singleH = a->cv->fonts->fonts[fontId]->metHeight + pad * 2;
        if (a->cv->dispW < a->cv->dispH && a->cv->scaleY > 0.0f) {
            singleH = (int)((float)singleH * (a->cv->textScaleY / a->cv->scaleY) + 0.5f);
        }
        // Stabilize single-line baseline across side-by-side text & numeric columns (e.g. "Máu còn lại" vs "100 %")
        if (th > 0 && th <= singleH + 8) useH = singleH;
    }
    float dy = (h - (float)useH) * 0.5f * (float)valign;
    if (dy < 0.0f) dy = 0.0f;
    BLC_DrawTextBox(a->cv, fontId, s, 0.0f, dy, (int)w, (int)h, align, effect, 0, r, g, b, alpha, 0, 0);
    BLC_PopSection(a->cv);
}

// Compute exact multi-page slices using BLText_Layout (matches krm::gui::CTextBox pagination!)
static int paginate_text_slice(const BLApp* a, const char* text, int fontId, int boxW, int boxH,
                               int align, int effect, bool uppercase, int pageIdx,
                               char* outSlice, int outCap) {
    static unsigned char upBuf[1536];
    const unsigned char* s = (const unsigned char*)(text ? text : "");
    if (uppercase) {
        BLText_Utf8ToUpper(s, upBuf, (int)sizeof(upBuf));
        s = upBuf;
    }
    static BLTextChunk ch[256];
    int layW = boxW, layH = boxH;
    if (a && a->cv) BLC_TextLayoutBox(a->cv, boxW, boxH, &layW, &layH);
    int nCh = 0, tw = 0, th = 0, d1 = 0, d2 = 0;
    if (!a || !a->cv || !a->cv->fonts ||
        !BLText_Layout(a->cv->fonts, fontId, s, layW, 2048, align, effect,
                       1.0f, 1.0f, 1.0f, 1.0f, ch, 256, &nCh, &tw, &th, &d1, &d2) || nCh <= 0) {
        if (outSlice && outCap > 0) s_cpy(outSlice, (const char*)s, outCap);
        return 1;
    }
    // Fits completely inside layH on a single page -> zero split needed!
    if (th <= layH) {
        if (outSlice && outCap > 0) s_cpy(outSlice, (const char*)s, outCap);
        return 1;
    }

    int pad = (effect == BLTXT_BIGSTROKE) ? 3 : ((effect == BLTXT_STROKE || effect == BLTXT_SHADOW) ? 2 : 0);
    // Reserve clean bottom strip for "1/2" + blinking arrow on tall multi-page boxes
    int maxPageH = (layH > 90) ? (layH - 22) : (layH - 2);
    if (maxPageH < 20) maxPageH = layH;

    const unsigned char* pageBeg[16];
    const unsigned char* pageEnd[16];
    int nPages = 0;
    int i = 0;
    while (i < nCh && nPages < 16) {
        int pageTop = ch[i].posY - ch[i].font->metAsc;
        int firstLine = ch[i].lineIdx;
        for (int k = i; k < nCh && ch[k].lineIdx == firstLine; ++k) {
            int ct = ch[k].posY + ch[k].minY;
            if (ct < pageTop) pageTop = ct;
        }
        const unsigned char* b = ch[i].beg;
        const unsigned char* e = ch[i].end;
        int j = i;
        while (j < nCh) {
            // Advance one whole visual line at a time so pages never split mid-line
            int curLine = ch[j].lineIdx;
            int le = j;
            int lineBot = ch[j].posY + ch[j].maxY;
            while (le < nCh && ch[le].lineIdx == curLine) {
                int cb = ch[le].posY + ch[le].maxY;
                if (cb > lineBot) lineBot = cb;
                le++;
            }
            int usedH = (lineBot - pageTop) + pad * 3 + 2;
            if (j > i && usedH > maxPageH) break;
            e = ch[le - 1].end;
            j = le;
        }
        if (j == i) { e = ch[i].end; j = i + 1; }
        pageBeg[nPages] = b;
        pageEnd[nPages] = e;
        nPages++;
        i = j;
    }
    if (nPages <= 0) nPages = 1;
    if (outSlice && outCap > 0) {
        int p = pageIdx < 0 ? 0 : (pageIdx >= nPages ? nPages - 1 : pageIdx);
        const unsigned char* b = pageBeg[p];
        const unsigned char* e = pageEnd[p];
        // Trim leading spaces/newlines on continuation pages
        while (b < e && (*b == ' ' || *b == '\n' || *b == '\r')) ++b;
        int len = (int)(e - b);
        if (len >= outCap) len = outCap - 1;
        if (len < 0) len = 0;
        for (int k = 0; k < len; ++k) outSlice[k] = (char)b[k];
        outSlice[len] = 0;
    }
    return nPages;
}

static void draw_picture(BLApp* a, const char* texStem, float x, float y, float w, float h,
                         bool maintainAspect, int sx, int sy, int sw, int sh, int alpha);

static int draw_paged_textbox(BLApp* a, float x, float y, float w, float h, const char* text,
                              int fontId, int align, int valign, int effect, bool uppercase,
                              int pageIdx, int r, int g, int b, int alpha) {
    static char slice[1024];
    int totalPages = paginate_text_slice(a, text, fontId, (int)w, (int)h, align, effect, uppercase,
                                         pageIdx, slice, (int)sizeof(slice));
    int effValign = (totalPages > 1 && h > 90.0f) ? 0 : valign;
    float textH = (totalPages > 1 && h > 90.0f) ? (h - 18.0f) : h;
    draw_label(a, x, y, w, textH, slice, fontId, align, effValign, effect, false, r, g, b, alpha);
    if (totalPages > 1) {
        int curP = pageIdx < 0 ? 0 : (pageIdx >= totalPages ? totalPages - 1 : pageIdx);
        char pbuf[20];
        char* o = put_i(pbuf, curP + 1);
        o = put_s(o, "/");
        put_i(o, totalPages);
        draw_label(a, x + w - 70.0f, y + h - 18.0f, 48.0f, 18.0f, pbuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false,
                   255, 235, 90, 240);
        if (curP + 1 < totalPages) {
            int blink = ((a->nowMs / 350u) & 1u) ? 255 : 110;
            bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            draw_picture(a, "bl_gui_page_16x16", x + w - (isP ? 28.0f : 18.0f), y + h - 16.0f,
                         isP ? 28.0f : 16.0f, 16.0f, isP, 0, 0, 0, 0, blink);
        }
    }
    return totalPages;
}

static void draw_blmenu(BLApp* a, float x, float y, float w, float h,
                        const char* const* labels, int count, int selected,
                        int fontId, float borderOff, bool underline, bool focused) {
    if (count <= 0) return;
    unsigned el = a->nowMs - a->screenT0;
    float progress = (el >= 420u) ? 1.0f : ((float)el / 420.0f);
    const bool isPort = (a->cv && a->cv->dispW < a->cv->dispH);

    int useFont = fontId;
    if (isPort && a->cv->fonts && useFont > 0) {
        // Step font down uniformly if any localized label (VI/ID/EN) would clip or wrap on 240px width
        while (useFont > 0) {
            const BLFont* tf = (useFont < a->cv->fonts->count) ? a->cv->fonts->fonts[useFont] : 0;
            int oneLineH = tf ? (int)((float)(tf->metHeight + 8) * (a->cv->textScaleY / a->cv->scaleY) + 0.5f) : 26;
            bool fits = true;
            float maxTextW = w - borderOff - 58.0f;
            if (maxTextW < 80.0f) maxTextW = 80.0f;
            for (int i = 0; i < count; ++i) {
                unsigned char up[128];
                BLText_Utf8ToUpper((const unsigned char*)labels[i], up, (int)sizeof(up));
                int tw = 0, th = 0;
                BLC_MeasureTextCached(a->cv, useFont, (const char*)up, (int)w, oneLineH * 2 + 8, BLTXT_LEFT, BLTXT_SHADOW, 0, &tw, &th);
                if ((float)tw > maxTextW || th > oneLineH + 5) { fits = false; break; }
            }
            if (fits) break;
            useFont--;
        }
    }

    const BLFont* f = (a->cv->fonts && useFont >= 0 && useFont < a->cv->fonts->count) ? a->cv->fonts->fonts[useFont] : 0;
    int fontH = f ? f->metHeight : 30;
    if (isPort && a->cv->scaleY > 0.0f) {
        fontH = (int)((float)fontH * (a->cv->textScaleY / a->cv->scaleY) + 0.5f);
        if (fontH < 14) fontH = 14;
    }
    float optH = (float)(fontH + (isPort ? 7 : 4));
    if (count * optH > h && count > 0) optH = h / (float)count;
    float baseY = 0.0f;
    if (isPort && count <= 2 && (float)count * optH < h) {
        // Keep 1-2 item confirmation menus compact and vertically balanced like 320x240
        float maxStep = (float)(fontH + 12);
        if (optH < maxStep) {
            optH = h / (float)count;
            if (optH > maxStep) optH = maxStep;
        }
        baseY = (h - (float)count * optH) * 0.35f;
    }

    BLGuiImg icoOff, icoOn;
    bool hasOff = BLGT_Get(a->tex, "bl_gui_circle_button_off", &icoOff);
    bool hasOn  = BLGT_Get(a->tex, "bl_gui_circle_button_on", &icoOn);

    BLC_PushSection(a->cv, x, y, w, h + 16.0f);
    for (int i = 0; i < count; ++i) {
        float oy = baseY + (float)i * optH;
        unsigned char up[128];
        BLText_Utf8ToUpper((const unsigned char*)labels[i], up, (int)sizeof(up));
        int boxH = isPort ? (int)(optH + 4.0f) : (fontH + 2);
        int tw = 0, th = 0;
        BLC_MeasureTextCached(a->cv, useFont, (const char*)up, (int)w, boxH, BLTXT_LEFT, BLTXT_SHADOW, 0, &tw, &th);

        float t = (1.0f - progress) * 3.0f - (float)i / (float)count;
        if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
        float k = 1.0f - t * t;

        bool isSel = (i == selected) && focused;
        const BLGuiImg* ico = isSel ? (hasOn ? &icoOn : 0) : (hasOff ? &icoOff : 0);
        float iconW, iconH;
        if (isPort) {
            // Keep menu bullet circle 1:1 round in display pixels!
            float iconDisp = optH * a->cv->scaleY * 0.80f;
            if (iconDisp > 22.0f) iconDisp = 22.0f;
            if (iconDisp < 14.0f) iconDisp = 14.0f;
            iconW = iconDisp / a->cv->scaleX;
            iconH = iconDisp / a->cv->scaleY;
        } else {
            iconW = ico ? (float)ico->w : 32.0f;
            iconH = ico ? (float)ico->h : 32.0f;
            if (iconH > optH + 6.0f) { float sc = (optH + 6.0f) / iconH; iconW *= sc; iconH *= sc; }
        }

        float gap = isPort ? 10.0f : 14.0f;
        float tx = w - ((float)tw + borderOff) * k + (1.0f - k) * (iconW + 16.0f);
        if (tx < iconW + gap) tx = iconW + gap;
        int cr = 255, cg = 255, cb = isSel ? 0 : 255;

        if (ico) {
            float ix = tx - gap - iconW * (isPort ? 0.82f : 0.5f);
            if (ix < 0.0f) ix = 0.0f;
            float iy = oy + optH * 0.5f - iconH * 0.5f;
            BLC_DrawSprite(a->cv, ico, ix, iy, iconW, iconH, 0, 0, ico->w, ico->h, cr, cg, cb, 255, true);
        }

        float ty = oy + (optH - (float)th) * 0.5f;
        BLC_DrawTextBox(a->cv, useFont, (const char*)up, tx, ty, (int)w, boxH,
                        BLTXT_LEFT, BLTXT_SHADOW, 0, cr, cg, cb, 255, 0, 0);

        if (underline) {
            BLC_DrawRect(a->cv, tx, oy + optH - 2.0f, w - tx, 1.0f, cr, cg, cb, 255);
        }
    }
    BLC_PopSection(a->cv);
}

static void draw_picture(BLApp* a, const char* texStem, float x, float y, float w, float h,
                         bool maintainAspect, int sx, int sy, int sw, int sh, int alpha) {
    BLGuiImg img;
    if (!texStem || !texStem[0] || !BLGT_Get(a->tex, texStem, &img)) return;
    int srcW = sw > 0 ? sw : img.w;
    int srcH = sh > 0 ? sh : img.h;
    float dw = w > 0.0f ? w : (float)srcW;
    float dh = h > 0.0f ? h : (float)srcH;
    float dx = x, dy = y;
    if (maintainAspect && srcW > 0 && srcH > 0) {
        if (a->cv && a->cv->dispW < a->cv->dispH && a->cv->scaleX > 0.0f && a->cv->scaleY > 0.0f) {
            // Preserve true 1:1 display pixel aspect ratio on portrait (where scaleX != scaleY)
            float boxDispW = dw * a->cv->scaleX;
            float boxDispH = dh * a->cv->scaleY;
            float scX = boxDispW / (float)srcW, scY = boxDispH / (float)srcH;
            float sc = scX < scY ? scX : scY;
            float nw = ((float)srcW * sc) / a->cv->scaleX;
            float nh = ((float)srcH * sc) / a->cv->scaleY;
            dx += (dw - nw) * 0.5f;
            dy += (dh - nh) * 0.5f;
            dw = nw; dh = nh;
        } else {
            float scX = dw / (float)srcW, scY = dh / (float)srcH;
            float sc = scX < scY ? scX : scY;
            float nw = (float)srcW * sc, nh = (float)srcH * sc;
            dx += (dw - nw) * 0.5f;
            dy += (dh - nh) * 0.5f;
            dw = nw; dh = nh;
        }
    }
    BLC_DrawSprite(a->cv, &img, dx, dy, dw, dh, sx, sy, srcW, srcH, 255, 255, 255, alpha, true);
}

static void draw_border_rect(BLApp* a, float x, float y, float w, float h, int r, int g, int b, int alpha) {
    float bh = (a->cv && a->cv->dispW < a->cv->dispH) ? 1.0f : 2.0f;
    BLC_DrawRect(a->cv, x, y, w, bh, r, g, b, alpha);
    BLC_DrawRect(a->cv, x, y + h - bh, w, bh, r, g, b, alpha);
    BLC_DrawRect(a->cv, x, y, 2.0f, h, r, g, b, alpha);
    BLC_DrawRect(a->cv, x + w - 2.0f, y, 2.0f, h, r, g, b, alpha);
}

static void draw_sliderbar(BLApp* a, float x, float y, float w, float h, float val01, bool focused) {
    if (val01 < 0.0f) val01 = 0.0f; else if (val01 > 1.0f) val01 = 1.0f;
    float border = 2.0f;
    float thumbW = 16.0f;
    BLC_PushSection(a->cv, x, y, w, h);
    BLC_DrawRect(a->cv, 1.0f, h * 0.5f - border * 0.5f, w - 2.0f, border, 200, 200, 200, 220);
    float tx = border * 2.0f + (w - thumbW - border * 4.0f) * val01;
    BLC_DrawRect(a->cv, 1.0f, h * 0.5f - border * 0.5f, tx, border, focused ? 255 : 220, focused ? 255 : 220, focused ? 0 : 220, 255);
    int tr = 255, tg = 255, tb = focused ? 0 : 255;
    BLC_DrawRect(a->cv, tx, border * 2.0f, thumbW, h - border * 4.0f, tr, tg, tb, 255);
    BLC_PopSection(a->cv);
}

// CBruceLeeDock::RenderOption (0x2110a4): displays lockedTex when unlockedMask[idx] == 0!
static void draw_dock(BLApp* a, float x, float y, float w, float h,
                      const char* const* iconStems, const unsigned char* unlockedMask, const char* lockedTex,
                      int count, int selected, float itemW, float itemH, float sep,
                      int srcW, int srcH) {
    BLC_PushSection(a->cv, x, y, w, h);
    const bool isPort = (a->cv && a->cv->dispW < a->cv->dispH && a->cv->scaleX > 0.0f && a->cv->scaleY > 0.0f);
    float baseW = itemW, baseH = itemH;
    if (isPort && srcW > 0 && srcH > 0) {
        // Keep exact true pixel aspect ratio of thumbnails on portrait!
        float dispW = itemW * a->cv->scaleX;
        float dispH = dispW * (float)srcH / (float)srcW;
        float maxDispH = (h - 6.0f) * a->cv->scaleY;
        if (maxDispH > 8.0f && dispH > maxDispH) {
            dispH = maxDispH;
            dispW = dispH * (float)srcW / (float)srcH;
        }
        baseW = dispW / a->cv->scaleX;
        baseH = dispH / a->cv->scaleY;
    }
    float cx = w * 0.5f;
    for (int dist = 4; dist >= 0; --dist) {
        for (int side = -1; side <= 1; side += 2) {
            if (dist == 0 && side == 1) continue;
            int off = dist * side;
            int idx = selected + off;
            if (idx < 0 || idx >= count) continue;
            float sc = (dist == 0) ? 1.0f : (dist == 1 ? 0.78f : (dist == 2 ? 0.62f : 0.48f));
            int alpha = (dist == 0) ? 255 : (dist == 1 ? 210 : (dist == 2 ? 150 : 90));
            float iw = baseW * sc, ih = baseH * sc;
            float step = baseW * 0.78f + sep;
            float px = cx + (float)off * step - iw * 0.5f;
            float py = (h - ih) * 0.5f;
            bool unl = (!unlockedMask || unlockedMask[idx] != 0);
            const char* stem = (unl || !lockedTex) ? iconStems[idx] : lockedTex;
            BLGuiImg img;
            if (BLGT_Get(a->tex, stem, &img)) {
                int sw = (srcW > 0 && srcW <= img.w) ? srcW : img.w;
                int sh = (srcH > 0 && srcH <= img.h) ? srcH : img.h;
                BLC_DrawSprite(a->cv, &img, px, py, iw, ih, 0, 0, sw, sh, 255, 255, 255, alpha, true);
            }
            if (dist == 0) {
                int br = unl ? 255 : 255, bg = unl ? 255 : 90, bb = unl ? 0 : 90;
                draw_border_rect(a, px - 2.0f, py - (isPort ? 1.0f : 2.0f),
                                 iw + 4.0f, ih + (isPort ? 2.0f : 4.0f), br, bg, bb, 255);
            }
        }
    }
    BLC_PopSection(a->cv);
}

static void draw_bg_cover(BLApp* a, const char* texStem, int sx, int sy, int sw, int sh) {
    BLGuiImg img;
    if (!texStem || !texStem[0] || !BLGT_Get(a->tex, texStem, &img)) return;
    if (a->cv && a->cv->dispW < a->cv->dispH) {
        BLC_DrawSpriteCover(a->cv, &img, sx, sy, sw, sh, 255, false);
    } else {
        int srcW = sw > 0 ? sw : img.w;
        int srcH = sh > 0 ? sh : img.h;
        BLC_DrawSprite(a->cv, &img, 0.0f, 0.0f, 480.0f, 320.0f, sx, sy, srcW, srcH, 255, 255, 255, 255, false);
    }
}

static void draw_back_hint(BLApp* a) {
    if (a->cv && a->cv->dispW < a->cv->dispH) {
        draw_picture(a, "bl_gui_back_button_stand", 4.0f, 286.0f, 60.0f, 30.0f, true, 8, 8, 48, 48, 255);
    } else {
        draw_picture(a, "bl_gui_back_button_stand", 2.0f, 270.0f, 48.0f, 48.0f, false, 8, 8, 48, 48, 255);
    }
}

// ============================================================================
// Dynamic Mapped Keycap Sequence Renderer (replaces PUA touch icons with prof->keyMap[])
// Exact PUA mapping verified from CStyleEditor::InputSequenceString (L161943-162218):
//   U+E000=UP, U+E001=DOWN, U+E002=LEFT, U+E003=RIGHT, U+E004=HP, U+E005=HK, U+E006=LP, U+E007=LK, U+E008=CHI
// ============================================================================
static const char* key_pill_label(int kc) {
    static char buf[4];
    if (kc == BLKC_UP)    return "UP";
    if (kc == BLKC_DOWN)  return "DN";
    if (kc == BLKC_LEFT)  return "LT";
    if (kc == BLKC_RIGHT) return "RT";
    if (kc == BLKC_OK)    return "OK";
    if (kc == BLKC_LSK)   return "LSK";
    if (kc == BLKC_SPACE) return "SPC";
    if (kc >= 33 && kc <= 126) { buf[0] = (char)kc; buf[1] = 0; return buf; }
    return "?";
}

static int measure_text0(const BLCanvas* cv, const char* s) {
    if (!cv || !cv->fonts || cv->fonts->count <= 0 || !cv->fonts->fonts[0] || !s || !s[0]) return 10;
    const unsigned char* beg = (const unsigned char*)s;
    const unsigned char* end = beg;
    while (*end) ++end;
    int mn[2], mx[2];
    BLFont_GetTextExtents(cv->fonts->fonts[0], beg, end, 0, 0, mn, mx);
    int w = mx[0] - mn[0];
    if (w <= 4) w = 8;
    if (cv->dispW < cv->dispH && cv->scaleX > 0.0f && cv->textScaleX > 0.0f) {
        w = (int)((float)w * (cv->textScaleX / cv->scaleX) + 0.99f);
    }
    return w;
}

void BLApp_DrawKeySeq(BLCanvas* cv, const BLProfile* prof, const char* puaSeq, int hasHold, int chiBars,
                      const char* holdWord, float x, float y, float w, float h, int align) {
    if (!cv || !prof) return;
    enum { KT_KEY = 0, KT_CHI = 1, KT_TEXT = 2, KT_SEP = 3, KT_GAP = 4 };
    struct KTok { unsigned char kind; signed char act; char txt[24]; int tw; };
    KTok toks[28];
    int nTok = 0;

    if (hasHold && holdWord && holdWord[0] && nTok < 28) {
        toks[nTok].kind = KT_TEXT;
        toks[nTok].act = -1;
        s_cpy(toks[nTok].txt, holdWord, (int)sizeof(toks[nTok].txt));
        toks[nTok].tw = measure_text0(cv, toks[nTok].txt);
        nTok++;
    }

    if (puaSeq) {
        const unsigned char* p = (const unsigned char*)puaSeq;
        int spaceRun = 0;
        while (*p && nTok < 24) {
            unsigned cp = BLFont_Utf8Next(&p);
            if (cp == 0) break;
            if (cp == ' ') {
                spaceRun++;
                continue;
            }
            if (spaceRun >= 2 && nTok > 0 && toks[nTok - 1].kind != KT_GAP) {
                toks[nTok].kind = KT_GAP; toks[nTok].act = -1; toks[nTok].txt[0] = 0; toks[nTok].tw = 0;
                nTok++;
                if (nTok >= 24) break;
            }
            spaceRun = 0;

            int act = -1;
            if      (cp == 0xE000u) act = BLACT_UP;
            else if (cp == 0xE001u) act = BLACT_DOWN;
            else if (cp == 0xE002u) act = BLACT_LEFT;
            else if (cp == 0xE003u) act = BLACT_RIGHT;
            else if (cp == 0xE004u || cp == 0xE006u) act = BLACT_PUNCH; // Android 2-button Profile 0: Punch
            else if (cp == 0xE005u || cp == 0xE007u) act = BLACT_KICK;  // Android 2-button Profile 0: Kick

            if (act >= 0) {
                toks[nTok].kind = KT_KEY;
                toks[nTok].act = (signed char)act;
                s_cpy(toks[nTok].txt, key_pill_label(prof->keyMap[act]), (int)sizeof(toks[nTok].txt));
                toks[nTok].tw = measure_text0(cv, toks[nTok].txt);
                nTok++;
            } else if (cp == 0xE008u) {
                toks[nTok].kind = KT_CHI; toks[nTok].act = -1; toks[nTok].txt[0] = 0; toks[nTok].tw = 18;
                nTok++;
            } else if (cp >= 33u && cp <= 126u) {
                toks[nTok].kind = KT_SEP; toks[nTok].act = -1;
                toks[nTok].txt[0] = (char)cp; toks[nTok].txt[1] = 0;
                toks[nTok].tw = measure_text0(cv, toks[nTok].txt);
                nTok++;
            }
        }
    }

    if (chiBars > 0 && nTok < 28) {
        if (nTok > 0 && toks[nTok - 1].kind != KT_GAP) {
            toks[nTok].kind = KT_GAP; toks[nTok].act = -1; toks[nTok].txt[0] = 0; toks[nTok].tw = 0;
            nTok++;
        }
        for (int c = 0; c < chiBars && nTok < 28; ++c) {
            toks[nTok].kind = KT_CHI; toks[nTok].act = -1; toks[nTok].txt[0] = 0; toks[nTok].tw = 18;
            nTok++;
        }
    }
    if (nTok <= 0) return;

    // Pick spacing tier so 8-icon rows (e.g. 2hitcomboa) and remapped multi-char keys never overflow w
    const bool isPort = (cv->dispW < cv->dispH);
    static const float KPadX[3]   = { 6.0f, 3.0f, 1.5f };
    static const float KMinW[3]   = { 22.0f, 18.0f, 15.0f };
    static const float KGap[3]    = { 4.0f, 2.0f, 1.0f };
    static const float KGrpGap[3] = { 10.0f, 6.0f, 3.0f };
    static const float KChiW[3]   = { 20.0f, 17.0f, 14.0f };
    static const float KChiWP[3]  = { 24.0f, 21.0f, 18.0f };

    float widths[28];
    float totW = 0.0f;
    float gap = KGap[0];
    for (int tier = 0; tier < 3; ++tier) {
        totW = 0.0f;
        gap = KGap[tier];
        for (int i = 0; i < nTok; ++i) {
            float iw = 0.0f;
            if (toks[i].kind == KT_KEY) {
                iw = (float)toks[i].tw + KPadX[tier] * 2.0f;
                float mw = isPort ? (KMinW[tier] + 4.0f) : KMinW[tier];
                if (iw < mw) iw = mw;
            } else if (toks[i].kind == KT_CHI) {
                iw = isPort ? KChiWP[tier] : KChiW[tier];
            } else if (toks[i].kind == KT_TEXT) {
                iw = (float)toks[i].tw + 4.0f;
            } else if (toks[i].kind == KT_SEP) {
                iw = (float)toks[i].tw + 4.0f;
            } else {
                iw = KGrpGap[tier];
            }
            widths[i] = iw;
            totW += iw;
            if (i + 1 < nTok && toks[i].kind != KT_GAP && toks[i + 1].kind != KT_GAP) totW += gap;
        }
        if (totW <= w) break;
    }

    float cx = x;
    if (align == BLTXT_RIGHT) cx = x + w - totW;
    else if (align == BLTXT_CENTER) cx = x + (w - totW) * 0.5f;
    if (cx < x) cx = x;

    float pillH = isPort ? 18.0f : 24.0f;
    if (pillH > h - 2.0f) pillH = h - 2.0f;
    if (pillH < 14.0f) pillH = 14.0f;
    float py = y + (h - pillH) * 0.5f;

    BLC_PushSection(cv, x, y, w, h);
    float rx = cx - x;
    float ry = py - y;
    float bhLine = isPort ? 1.0f : 1.5f;
    for (int i = 0; i < nTok; ++i) {
        float iw = widths[i];
        if (toks[i].kind == KT_KEY) {
            int act = (int)toks[i].act;
            int fr = 38, fg = 50, fb = 68;
            int br = 180, bg = 215, bb = 255;
            if (act == BLACT_PUNCH)      { fr = 156; fg = 34;  fb = 24;  br = 255; bg = 128; bb = 82;  }
            else if (act == BLACT_KICK)  { fr = 148; fg = 98;  fb = 14;  br = 255; bg = 220; bb = 72;  }

            BLC_DrawRect(cv, rx, ry, iw, pillH, fr, fg, fb, 240);
            BLC_DrawRect(cv, rx, ry, iw, bhLine, br, bg, bb, 255);
            BLC_DrawRect(cv, rx, ry + pillH - bhLine, iw, bhLine, br, bg, bb, 255);
            BLC_DrawRect(cv, rx, ry, 2.0f, pillH, br, bg, bb, 255);
            BLC_DrawRect(cv, rx + iw - 2.0f, ry, 2.0f, pillH, br, bg, bb, 255);

            // Subtle gold directional edge bar so UP/DOWN/LEFT/RIGHT are unmistakable even when remapped
            float dbar = isPort ? 2.0f : 3.0f;
            if (act == BLACT_UP)         BLC_DrawRect(cv, rx + 3.0f, ry, iw - 6.0f, dbar, 255, 235, 80, 255);
            else if (act == BLACT_DOWN)  BLC_DrawRect(cv, rx + 3.0f, ry + pillH - dbar, iw - 6.0f, dbar, 255, 235, 80, 255);
            else if (act == BLACT_LEFT)  BLC_DrawRect(cv, rx, ry + 2.0f, 3.0f, pillH - 4.0f, 255, 235, 80, 255);
            else if (act == BLACT_RIGHT) BLC_DrawRect(cv, rx + iw - 3.0f, ry + 2.0f, 3.0f, pillH - 4.0f, 255, 235, 80, 255);

            float tyOff = isPort ? ((toks[i].txt[0] == '*' && toks[i].txt[1] == 0) ? 2.5f : 1.0f)
                                 : ((toks[i].txt[0] == '*' && toks[i].txt[1] == 0) ? 4.0f : 2.0f);
            BLC_DrawTextBox(cv, 0, toks[i].txt, rx, ry + tyOff, (int)(iw + 0.5f), (int)(pillH + 0.5f),
                            BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 255, 0, 0);
        } else if (toks[i].kind == KT_CHI) {
            BLC_DrawTextBox(cv, 0, "\356\200\210", rx, ry + 1.0f, (int)(iw + 2.0f), (int)(pillH + 2.0f),
                            BLTXT_CENTER, BLTXT_NONE, 0, 255, 255, 255, 255, 0, 0);
        } else if (toks[i].kind == KT_TEXT) {
            BLC_DrawTextBox(cv, 0, toks[i].txt, rx, ry + (isPort ? 1.0f : 2.0f), (int)(iw + 2.0f), (int)(pillH + 0.5f),
                            BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 225, 90, 255, 0, 0);
        } else if (toks[i].kind == KT_SEP) {
            BLC_DrawTextBox(cv, 0, toks[i].txt, rx, ry + (isPort ? 1.0f : 2.0f), (int)(iw + 1.0f), (int)(pillH + 0.5f),
                            BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 225, 90, 255, 0, 0);
        }
        rx += iw;
        if (i + 1 < nTok && toks[i].kind != KT_GAP && toks[i + 1].kind != KT_GAP) rx += gap;
    }
    BLC_PopSection(cv);
}

int BLApp_GetStylePreviewAnim(const BLApp* a, char* outAnim, int cap) {
    if (!a || !outAnim || cap <= 0) return 0;
    outAnim[0] = 0;
    if (a->screen == BLSCR_STYLE_PICK) {
        int slot = (a->styleSlot >= 0 && a->styleSlot < BL_STYLE_SLOTS) ? a->styleSlot : 0;
        int base = KStyleSlotStart[slot];
        int cnt  = KStyleSlotCount[slot];
        int idx  = (a->sel >= 0 && a->sel < cnt) ? a->sel : 0;
        if (BLApp_IsStyleMoveUnlocked(a, base + idx) && KStyleMoves[base + idx].animName && KStyleMoves[base + idx].animName[0]) {
            s_cpy(outAnim, KStyleMoves[base + idx].animName, cap);
            return 1;
        }
        s_cpy(outAnim, "idle2", cap);
        return 1;
    }
    if (a->screen == BLSCR_STYLE_EDITOR || a->screen == BLSCR_STYLE_SUBCAT ||
        a->screen == BLSCR_STYLE_HELP || a->screen == BLSCR_CONFIRM_RESET_STYLE) {
        s_cpy(outAnim, "idle2", cap);
        return 1;
    }
    return 0;
}

int BLApp_WantsReplayBg(const BLApp* a) {
    if (!a) return 0;
    if (a->screen == BLSCR_FIGHT_STATS || a->screen == BLSCR_STORY_SUMMARY || a->screen == BLSCR_RETRY_ASK) return 1;
    if (a->screen == BLSCR_MODE_RESULTS && a->mode == BLMODE_VERSUS) return 1;
    return 0;
}

// CBruceLeeSlotMenu::RenderOption (0x214280): 3 save slots side by side
static void draw_story_slots(BLApp* a, float x, float y, float w, float h, int selected, bool focused) {
    const float gap = 8.0f;
    const float sw = (w - gap * 2.0f) / 3.0f;
    static const char* const KSlotKeys[3] = { "slot_1", "slot_2", "slot_3" };
    static const char* const KDiffKeys[3] = { "easy", "medium", "hard" };

    for (int i = 0; i < 3; ++i) {
        float sx = x + (float)i * (sw + gap);
        bool isSel = (i == selected);
        int al = focused ? 255 : 150;
        draw_picture(a, (isSel && focused) ? "bl_gui_slot_on" : "bl_gui_slot_off", sx, y, sw, h, false, 0, 0, 0, 0, al);
        if (isSel && focused) draw_border_rect(a, sx, y, sw, h, 255, 255, 0, 255);

        const BLStorySlot& sl = a->prof.storySlots[i];
        int tr_r = isSel && focused ? 255 : 230, tr_g = isSel && focused ? 255 : 230, tr_b = isSel && focused ? 0 : 230;
        draw_label(a, sx + 4, y + h * 0.10f, sw - 8, 22, tr(a, KSlotKeys[i]), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, tr_r, tr_g, tr_b, 255);

        if (sl.used) {
            char buf[64];
            fmt_d(buf, (int)sizeof(buf), tr(a, "chapter_x"), (int)sl.chapter + 1);
            draw_label(a, sx + 4, y + h * 0.36f, sw - 8, 20, buf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            draw_label(a, sx + 4, y + h * 0.56f, sw - 8, 20, tr(a, KDiffKeys[sl.difficulty % 3]), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 230, 120, 255);
            put_s(put_i(buf, sl.exp), " XP");
            draw_label(a, sx + 4, y + h * 0.75f, sw - 8, 20, buf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 160, 255, 160, 255);
        } else {
            draw_label(a, sx + 4, y + h * 0.50f, sw - 8, 24, tr(a, "empty"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 180, 180, 180, 220);
        }
    }
}

// ============================================================================
// Mode-specific Pause Menu & Command List Helpers
// ============================================================================

enum BLPauseAct {
    PA_RESUME = 0, PA_TRAIN_SEL, PA_STYLE, PA_CMD, PA_SETTINGS, PA_DEV, PA_MAP, PA_MAIN
};

static int build_pause_menu(const BLApp* a, const char* labels[8], int actions[8]) {
    int n = 0;
    labels[n] = tr(a, "resume"); actions[n++] = PA_RESUME;
    if (a->mode == BLMODE_TRAINING) {
        labels[n] = tr(a, "select_training"); actions[n++] = PA_TRAIN_SEL;
        // Exact trainingpause.ui vs trainingpausenoeditor.ui: Style Editor is available in Free Training (lesson 0), omitted in Guided Lessons (1..6)
        if (a->trainLesson == 0 || a->fromStyleEditor) {
            labels[n] = tr(a, "style_editor"); actions[n++] = PA_STYLE;
        }
    }
    labels[n] = tr(a, "command_list"); actions[n++] = PA_CMD;
    labels[n] = tr(a, "settings");     actions[n++] = PA_SETTINGS;
    labels[n] = tr(a, "dev_menu");     actions[n++] = PA_DEV;
    if (a->mode == BLMODE_STORY) {
        labels[n] = tr(a, "back_to_map"); actions[n++] = PA_MAP;
    }
    labels[n] = tr(a, "main_menu");    actions[n++] = PA_MAIN;
    return n;
}

// CStyleEditor::SetCommandListContent (0x1e9d04): builds per-fighter command rows (filtered by Style Editor on Bruce Lee)
static int build_command_rows(const BLApp* a, int outIdx[48]) {
    int p1 = (a->p1Char >= 0 && a->p1Char < BL_NUM_CHARS) ? a->p1Char : 2;
    int uidx = KCharMeta[p1].uniqueIdx;
    if (uidx < 0 || uidx >= BL_NUM_CMD_CHARS) uidx = 0;
    int st = KCmdCharStart[uidx], cnt = KCmdCharCount[uidx];
    int n = 0;
    for (int i = 0; i < cnt && n < 48; ++i) {
        const BLCmdEntry& ce = KCmdList[st + i];
        if (uidx == 0 && ce.uniqueTag[0] != 0) {
            int equipped = 0;
            for (int s = 0; s < BL_STYLE_SLOTS; ++s) {
                int pk = a->prof.stylePick[s];
                if (pk < 0 || pk >= KStyleSlotCount[s]) pk = 0;
                if (s_eq_ci(ce.uniqueTag, KStyleMoves[KStyleSlotStart[s] + pk].uniqueTag)) {
                    equipped = 1;
                    break;
                }
            }
            if (!equipped) continue;
        }
        outIdx[n++] = st + i;
    }
    return n;
}

// ============================================================================
// Match Launch & Story Progression
// ============================================================================

// CStyleEditor::SetUniquesList (0x1e6518): "brucelee" base voice/identity tag + 7 equipped Style Editor moves!
static void fill_custom_style(const BLApp* a, BLMatchReq* req) {
    req->useCustomStyle = 1;
    req->customUniques[0] = "brucelee";
    for (int s = 0; s < BL_STYLE_SLOTS; ++s) {
        int pick = a->prof.stylePick[s];
        if (pick < 0 || pick >= KStyleSlotCount[s]) pick = 0;
        req->customUniques[1 + s] = KStyleMoves[KStyleSlotStart[s] + pick].uniqueTag;
    }
}

static void launch_match_now(BLApp* a) {
    BLMatchReq req;
    m_zero(&req, (unsigned)sizeof(req));
    req.p1ListIdx = a->p1Char;
    req.p2ListIdx = a->p2Char;
    req.sceneryIdx = a->scenery;
    req.p1StartHealth = 100;
    req.p2AiMode = 1;
    req.trainLesson = -1;
    req.hudSurvivalWins = -1;

    if (a->mode == BLMODE_ARCADE) {
        req.roundsToWin = BLApp_RoundsFromSetting(a->prof.arcadeRounds);
        req.timeSec = BLApp_TimeFromSetting(a->prof.arcadeTime);
        req.aiLevel = a->prof.arcadeDiff * 2;
        req.hudStageNum = a->fightIdx + 1;
        if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
    } else if (a->mode == BLMODE_VERSUS) {
        req.roundsToWin = BLApp_RoundsFromSetting(a->prof.versusRounds);
        req.timeSec = BLApp_TimeFromSetting(a->prof.versusTime);
        req.aiLevel = a->prof.versusDiff * 2;
        if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
    } else if (a->mode == BLMODE_SURVIVAL) {
        req.roundsToWin = 1;
        req.timeSec = BLApp_TimeFromSetting(a->prof.survivalTime);
        req.aiLevel = a->prof.survivalDiff * 2;
        req.p1StartHealth = a->survivalHp > 0 ? a->survivalHp : 100;
        req.hudSurvivalWins = a->fightIdx;
        if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
    } else if (a->mode == BLMODE_TIMEATTACK) {
        req.roundsToWin = 1;
        req.timeSec = 0;
        req.aiLevel = a->prof.timeAttackDiff * 2;
        req.hudShowTimer = 1;
        req.timeAttackElapsedMs = a->totalTimeMs;
        if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
    } else if (a->mode == BLMODE_TRAINING) {
        req.roundsToWin = 2;
        req.timeSec = 0;
        req.aiLevel = 0;
        req.isTraining = 1;
        req.trainLesson = a->trainLesson;
        if (a->trainLesson > 0 && a->trainLesson < BL_NUM_TRAININGS) {
            req.p1ListIdx = 3; // Bruce Lee D (Kimono)
            req.p2ListIdx = 4; // Shen Lo dummy
            req.sceneryIdx = 2; // Temple Yard Day
            const BLTrainStep& st = KTrainSteps[KTrainLessons[a->trainLesson].stepStart];
            req.p2AiMode = st.dummyAi;
            // Guided lessons teach Bruce Lee's canonical default moves (only Free Training has use_custom_style=true)
            if (KTrainLessons[a->trainLesson].useCustomStyle) fill_custom_style(a, &req);
        } else {
            static const int KTrainModes[4] = { 5, 6, 7, 1 };
            req.p2AiMode = KTrainModes[a->trainAiMode & 3];
            if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
        }
    } else if (a->mode == BLMODE_STORY) {
        BLStorySlot* sl = active_slot(a);
        const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
        const BLStoryEvent& ev = KStoryEvents[ch.evStart + (sl->curEvent >= 0 ? sl->curEvent : 0)];
        const BLStorySub& sub = KStorySubs[ev.subStart + sl->curSub];
        req.p1ListIdx = sub.player;
        req.p2ListIdx = sub.opp[sl->curSubFight < sub.nOpp ? sl->curSubFight : 0];
        req.sceneryIdx = sub.scenery;
        req.roundsToWin = sub.rounds > 0 ? sub.rounds : 1;
        req.aiLevel = sub.diff[sl->difficulty % 3];
        if (req.aiLevel > 4) req.aiLevel = 4;
        req.p2AiMode = (sub.aiTree >= 1 && sub.aiTree <= 8) ? sub.aiTree : 1;
        req.p1InfRage = sub.p1InfRage;
        req.oppInfRage = sub.oppInfRage;
        req.winOnLose = sub.winOnLose;
        if (sub.type == BSUB_SURVIVAL) {
            req.timeSec = sub.timeSec > 0 ? sub.timeSec : 60;
            req.p1StartHealth = (sl->curSubFight > 0 && a->survivalHp > 0) ? a->survivalHp : 100;
            req.hudSurvivalWins = sl->curSubFight;
        } else if (sub.type == BSUB_TIMEATTACK) {
            int remSec = (int)sub.timeSec - (sl->eventTimeMs / 1000);
            if (remSec < 1) remSec = 1;
            req.timeSec = remSec;
            req.timeAttackLimitSec = (int)sub.timeSec;
            req.timeAttackElapsedMs = sl->eventTimeMs;
            req.hudShowTimer = 1;
        } else if (sub.type == BSUB_ARCADE) {
            req.timeSec = sub.timeSec > 0 ? sub.timeSec : 60;
            req.hudStageNum = sl->curSubFight + 1;
        } else {
            req.timeSec = sub.timeSec > 0 ? sub.timeSec : 60;
            req.p1StartHealth = (sub.hpParam > 0 && sub.hpParam <= 100) ? sub.hpParam : 100;
        }
        // Story Mode always uses Bruce Lee's Style Editor loadout
        if (req.p1ListIdx >= 0 && req.p1ListIdx <= 3) fill_custom_style(a, &req);
    } else if (a->mode == BLMODE_ATTRACT) {
        // CBruceLeeAttractMode: AI vs AI random 30s demo, no intros/HUD, any key exits
        req.roundsToWin = 1;
        req.timeSec = 30;
        req.aiLevel = 2;
        req.p2AiMode = 1;
        req.isAttract = 1;
    }

    a->screen = BLSCR_FIGHTING;
    a->curMusic[0] = 0;
    if (a->cb.startFight) a->cb.startFight(a->cb.user, &req);
}

static void prepare_next_mode_fight(BLApp* a) {
    if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_TIMEATTACK || a->mode == BLMODE_SURVIVAL) {
        a->p2Char = a->oppSeq[a->fightIdx % BL_NUM_CHARS];
        a->scenery = a->scnSeq[a->fightIdx % BL_NUM_SCENES];
    }
    pick_loading_tip(a, (a->mode == BLMODE_TRAINING && a->trainLesson >= 0 && a->trainLesson < BL_NUM_TRAININGS)
                            ? KTrainLessons[a->trainLesson].tipKey : 0);
    goto_screen(a, BLSCR_FIGHT_PREVIEW, 0);
}

// ============================================================================
// Update & Match/Training Completion Callbacks
// ============================================================================

void BLApp_Update(BLApp* a, unsigned nowMs) {
    unsigned dt = nowMs - a->nowMs;
    a->nowMs = nowMs;
    unsigned el = nowMs - a->screenT0;

    if (a->screen == BLSCR_LOGO_DLE && el >= 2200u) goto_screen(a, BLSCR_LOGO_IG);
    else if (a->screen == BLSCR_LOGO_IG && el >= 2200u) goto_screen(a, BLSCR_LOGO_BLF);
    else if (a->screen == BLSCR_LOGO_BLF && el >= 2200u) goto_screen(a, BLSCR_LOGO_UNIV);
    else if (a->screen == BLSCR_LOGO_UNIV && el >= 2200u) goto_screen(a, BLSCR_TITLE);
    else if (a->screen == BLSCR_TITLE && el >= 15000u) {
        // Exact CBruceLeeAttractMode: idle 15s on Title launches AI-vs-AI 30s random demo
        a->mode = BLMODE_ATTRACT;
        a->p1Char = (int)(lcg_next(&a->rng) % (unsigned)BL_NUM_CHARS);
        a->p2Char = (int)(lcg_next(&a->rng) % (unsigned)BL_NUM_CHARS);
        if (a->p2Char == a->p1Char) a->p2Char = (a->p1Char + 1) % BL_NUM_CHARS;
        a->scenery = (int)(lcg_next(&a->rng) % (unsigned)BL_NUM_SCENES);
        launch_match_now(a);
    } else if (a->screen == BLSCR_FIGHT_PREVIEW) {
        if (a->vsStage == 4 || (a->vsStage == 2 && (nowMs - a->vsSlideT0) >= 1800u) ||
            (a->vsStage == 0 && el >= 2200u)) {
            launch_match_now(a);
        }
    } else if (a->screen == BLSCR_CREDITS_ROLL) {
        a->scrollY += (int)(dt * 32u / 1000u);
    }
}

void BLApp_OnPauseRequest(BLApp* a) {
    if (a->screen == BLSCR_FIGHTING) {
        a->fromPause = 1;
        play_sfx(a, SFX_MOVE);
        goto_screen(a, BLSCR_PAUSE, 0);
    }
}

void BLApp_OnTrainingLessonFinished(BLApp* a) {
    if (!a) return;
    play_sfx(a, SFX_BONUS);
    goto_screen(a, BLSCR_TRAINING_MENU, a->trainLesson);
}

void BLApp_OnMatchFinished(BLApp* a, const BLFightResult* res) {
    if (!res) return;
    if (a->mode == BLMODE_ATTRACT) {
        a->mode = BLMODE_NONE;
        goto_screen(a, BLSCR_TITLE, 0);
        return;
    }
    a->lastRes = *res;
    a->prof.totalFights++;
    if (res->playerWon) {
        a->prof.totalWins++;
        a->prof.curWinStreak++;
        if (a->prof.curWinStreak > a->prof.maxWinStreak) a->prof.maxWinStreak = a->prof.curWinStreak;
    } else {
        a->prof.totalLosses++;
        a->prof.curWinStreak = 0;
    }
    a->prof.totalPerfects += res->perfects;
    a->prof.totalGreats   += res->greats;
    a->prof.totalDraws    += res->draws;
    a->prof.totalCounters += res->counters;
    a->prof.totalSpecials += res->specialMoves;
    a->prof.totalEndMoves += res->endingMoves;
    a->prof.totalGrabs    += res->grabs;
    a->prof.totalAttacks  += res->attacks;
    a->prof.totalBlocks   += res->blocks;
    a->prof.totalStuns    += res->stuns;

    if (a->mode == BLMODE_ARCADE) {
        if (res->playerWon) {
            int diff = a->prof.arcadeDiff;
            int base = 100 + 25 * diff;
            int sc = base + res->healthRemaining * (1 + diff)
                   + (res->counters + res->specialMoves) * 10
                   + res->endingMoves * 15 + res->perfects * 20;
            a->lastBaseScore = base;
            a->lastFightScore = sc;
            a->modeScore += sc;
            a->fightIdx++;
            if (a->modeScore > a->prof.topArcadeScore) {
                a->prof.topArcadeScore = a->modeScore;
                a->newRecord = 1;
            }
            // Exact CBruceLeeArcadeMode::ArcadeFinished (L170415): 8 stages (stage 1..8 -> > 8), strict difficulty achievement (L170649-170705)
            if (a->fightIdx >= 8) {
                if (diff == 0) reach_achv(a, "achv_arcade_easy");
                else if (diff == 1) reach_achv(a, "achv_arcade_medium");
                else if (diff == 2) reach_achv(a, "achv_arcade_hard");
            }
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_FIGHT_STATS, 0);
        } else {
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_RETRY_ASK, 0);
        }
    } else if (a->mode == BLMODE_VERSUS) {
        int diff = a->prof.versusDiff;
        int base = 100 + 25 * diff;
        int sc = res->playerWon ? (base + res->healthRemaining * (1 + diff)
               + (res->counters + res->specialMoves) * 10
               + res->endingMoves * 15 + res->perfects * 20) : 0;
        if (res->playerWon) a->prof.totalVersusWins++;
        a->lastBaseScore = base;
        a->lastFightScore = sc;
        a->modeScore = sc;
        a->newRecord = 0;
        if (sc > a->prof.topVersusScore) {
            a->prof.topVersusScore = sc;
            a->newRecord = 1;
        }
        check_stat_achievements(a);
        save_prof(a);
        goto_screen_or_popups(a, BLSCR_MODE_RESULTS, 0);
    } else if (a->mode == BLMODE_SURVIVAL) {
        if (res->playerWon) {
            a->fightIdx++;
            // Exact CBruceLeeSurvivalMode::FightWon @ 0x205fbc: +25 Easy, +20 Medium, +15 Hard
            int rec = res->healthRemaining + 25 - 5 * a->prof.survivalDiff;
            a->survivalHp = rec > 100 ? 100 : (rec < 1 ? 1 : rec);
            if (a->fightIdx > a->prof.topSurvivalWins) {
                a->prof.topSurvivalWins = a->fightIdx;
                a->newRecord = 1;
            }
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_FIGHT_STATS, 0);
        } else {
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_MODE_RESULTS, 0);
        }
    } else if (a->mode == BLMODE_TIMEATTACK) {
        if (res->playerWon) {
            a->fightIdx++;
            a->totalTimeMs += res->matchMillis;
            // Exact CBruceLeeTimeAttackMode::TimeAttackFinished (L183728): 8 stages + exact ms thresholds (< 390/330/270/210s)
            if (a->fightIdx >= 8) {
                if (a->prof.bestTimeAttackMs == 0 || a->totalTimeMs < a->prof.bestTimeAttackMs) {
                    a->prof.bestTimeAttackMs = a->totalTimeMs;
                    a->newRecord = 1;
                }
                if (a->totalTimeMs < 390000) reach_achv(a, "achv_time_attack_beginner");
                if (a->totalTimeMs < 330000) reach_achv(a, "achv_time_attack_easy");
                if (a->totalTimeMs < 270000) reach_achv(a, "achv_time_attack_medium");
                if (a->totalTimeMs < 210000) reach_achv(a, "achv_time_attack_hard");
            }
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_FIGHT_STATS, 0);
        } else {
            // Exact CBruceLeeTimeAttackMode::FightLost: losing time still adds to total clock!
            a->totalTimeMs += res->matchMillis;
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_RETRY_ASK, 0);
        }
    } else if (a->mode == BLMODE_STORY) {
        BLStorySlot* sl = active_slot(a);
        const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
        const BLStoryEvent& ev = KStoryEvents[ch.evStart + (sl->curEvent >= 0 ? sl->curEvent : 0)];
        const BLStorySub& sub = KStorySubs[ev.subStart + sl->curSub];

        if (res->playerWon) {
            // Exact CBruceLeeStoryMode::FightBaseScore & FightWon (0x1f465c) using slot.difficulty (0..2)
            int d = (int)sl->difficulty;
            int base = 100 + 25 * d;
            int xp = 0;
            if (sub.type == BSUB_ARCADE) {
                base = 75 + 25 * d;
                xp = base + res->healthRemaining * (1 + d)
                   + (res->counters + res->specialMoves) * 10
                   + res->endingMoves * 15 + res->perfects * 20;
            } else if (sub.type == BSUB_VS) {
                base = 100 + 25 * d;
                xp = base + res->healthRemaining * (1 + d)
                   + (res->counters + res->specialMoves) * 10
                   + res->endingMoves * 15 + res->perfects * 20;
            } else if (sub.type == BSUB_SURVIVAL) {
                base = 125 + 15 * d;
                xp = base + res->healthRemaining * (1 + d);
                int rec = res->healthRemaining + sub.hpParam;
                a->survivalHp = rec > 100 ? 100 : (rec < 1 ? 1 : rec);
            } else if (sub.type == BSUB_TIMEATTACK) {
                base = 100 + 25 * d;
                sl->eventTimeMs += res->matchMillis;
                int rem = (int)sub.timeSec - (sl->eventTimeMs / 1000);
                if (rem < 0) rem = 0;
                a->lastTimeLeftSec = rem;
                xp = base + (d + 2) * rem;
            }
            a->lastBaseScore = base;
            a->lastFightScore = xp;
            sl->eventAccScore += xp;
            sl->exp += xp;
            story_update_level_and_exp_unlocks(a, sl);
            check_stat_achievements(a);
            save_prof(a);
            goto_screen(a, BLSCR_FIGHT_STATS, 0);
        } else if (sub.winOnLose) {
            // s_master_2 / s_master_3: losing advances the story plot directly
            sl->curSub++;
            sl->curSubFight = 0;
            check_stat_achievements(a);
            save_prof(a);
            story_play_subevent(a);
        } else {
            check_stat_achievements(a);
            save_prof(a);
            goto_screen_or_popups(a, BLSCR_RETRY_ASK, 0);
        }
    } else {
        save_prof(a);
        goto_screen(a, BLSCR_TRAINING_MENU, a->trainLesson);
    }
}

// ============================================================================
// Input Handling
// ============================================================================

static void adjust_combat_setting(BLApp* a, int row, int dir) {
    if (a->mode == BLMODE_ARCADE) {
        if (row == 0) a->prof.arcadeRounds = (a->prof.arcadeRounds + dir + 4) & 3;
        else if (row == 1) a->prof.arcadeTime = (a->prof.arcadeTime + dir + 4) & 3;
        else if (row == 2) a->prof.arcadeDiff = (a->prof.arcadeDiff + dir + 3) % 3;
    } else if (a->mode == BLMODE_VERSUS) {
        if (row == 0) a->prof.versusRounds = (a->prof.versusRounds + dir + 4) & 3;
        else if (row == 1) a->prof.versusTime = (a->prof.versusTime + dir + 4) & 3;
        else if (row == 2) a->prof.versusDiff = (a->prof.versusDiff + dir + 3) % 3;
    } else if (a->mode == BLMODE_SURVIVAL) {
        if (row == 0) a->prof.survivalTime = (a->prof.survivalTime + dir + 4) & 3;
        else if (row == 1) a->prof.survivalDiff = (a->prof.survivalDiff + dir + 3) % 3;
    } else if (a->mode == BLMODE_TIMEATTACK) {
        if (row == 0) a->prof.timeAttackDiff = (a->prof.timeAttackDiff + dir + 3) % 3;
    } else if (a->mode == BLMODE_TRAINING) {
        if (row == 0) a->trainAiMode = (a->trainAiMode + dir + 4) & 3;
    }
    play_sfx(a, SFX_MOVE);
    save_prof(a);
}

static int combat_settings_rows(BLGameMode m) {
    if (m == BLMODE_ARCADE || m == BLMODE_VERSUS) return 3;
    if (m == BLMODE_SURVIVAL) return 2;
    return 1;
}

int BLApp_OnRawKey(BLApp* a, int keyCode) {
    if (!a || a->screen != BLSCR_SETTINGS_CONTROLS || !a->waitingKey) return 0;
    if (keyCode == BLKC_NONE) return 0;
    if (a->sel >= 0 && a->sel < BLACT_COUNT) {
        int oldKey = a->prof.keyMap[a->sel];
        for (int i = 0; i < BLACT_COUNT; ++i) {
            if (i != a->sel && a->prof.keyMap[i] == keyCode) {
                a->prof.keyMap[i] = oldKey;
            }
        }
        a->prof.keyMap[a->sel] = keyCode;
        save_prof(a);
        play_sfx(a, SFX_PLAY);
    }
    a->waitingKey = 0;
    return 1;
}

// Spatial 4-way D-pad navigation for CStoryModeMap (includes virtual Bruce portrait node at evCount)
static void story_map_navigate(BLApp* a, int dxDir, int dyDir) {
    const BLStorySlot* s = active_slot_c(a);
    const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
    int profNode = ch.evCount;
    int cx = 435, cy = 265;
    if (a->storyMapSel >= 0 && a->storyMapSel < ch.evCount) {
        cx = KStoryEvents[ch.evStart + a->storyMapSel].mapX;
        cy = KStoryEvents[ch.evStart + a->storyMapSel].mapY;
    }

    int best = -1;
    int bestD2 = 230400; // original CStoryModeMap threshold (480*480)
    // Pass 0: strict direction cone; Pass 1: half-plane fallback
    for (int pass = 0; pass < 2 && best < 0; ++pass) {
        for (int i = 0; i <= ch.evCount; ++i) {
            if (i == a->storyMapSel) continue;
            int nx, ny;
            if (i == profNode) {
                nx = 435; ny = 265;
            } else {
                if (!story_is_event_available(s, s->chapter, i)) continue;
                nx = KStoryEvents[ch.evStart + i].mapX;
                ny = KStoryEvents[ch.evStart + i].mapY;
            }
            int dx = nx - cx, dy = ny - cy;
            if (dxDir < 0 && dx >= 0) continue;
            if (dxDir > 0 && dx <= 0) continue;
            if (dyDir < 0 && dy >= 0) continue;
            if (dyDir > 0 && dy <= 0) continue;
            if (pass == 0) {
                int ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
                if (dxDir != 0 && ay > ax * 2) continue;
                if (dyDir != 0 && ax > ay * 2) continue;
            }
            int d2 = dx * dx + dy * dy;
            if (d2 < bestD2) { bestD2 = d2; best = i; }
        }
    }
    if (best >= 0) {
        a->storyMapSel = best;
        play_sfx(a, SFX_MOVE);
    }
}

static void story_try_new_slot(BLApp* a) {
    int slot = a->storySlotCursor;
    if (slot < 0 || slot > 2) slot = 0;
    if (a->prof.storySlots[slot].used) {
        a->storyPendingSlot = slot;
        play_sfx(a, SFX_MOVE);
        goto_screen(a, BLSCR_STORY_OVERWRITE, 0);
    } else {
        play_sfx(a, SFX_PLAY);
        story_start_new(a, slot);
    }
}

void BLApp_OnKey(BLApp* a, BLNavKey key) {
    if (key == BLKEY_NONE) return;
    switch (a->screen) {
        case BLSCR_LOGO_DLE:  goto_screen(a, BLSCR_LOGO_IG); return;
        case BLSCR_LOGO_IG:   goto_screen(a, BLSCR_LOGO_BLF); return;
        case BLSCR_LOGO_BLF:  goto_screen(a, BLSCR_LOGO_UNIV); return;
        case BLSCR_LOGO_UNIV: goto_screen(a, BLSCR_TITLE); return;

        case BLSCR_TITLE:
            play_sfx(a, SFX_PLAY);
            goto_screen(a, BLSCR_MAINMENU, 0);
            return;

        case BLSCR_MAINMENU: {
            if (key == BLKEY_UP)   { a->sel = (a->sel + 5) % 6; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % 6; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_QUIT_CONFIRM, 0); }
            else if (key == BLKEY_OK) {
                a->fromPause = 0;
                a->fromStoryProfile = 0;
                a->fromStyleEditor = 0;
                switch (a->sel) {
                    case 0: play_sfx(a, SFX_PLAY); goto_screen(a, BLSCR_PLAYMENU, 0); break;
                    case 1: play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_PLAYER_PROFILE, 0); break;
                    case 2: play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_SETTINGS, 0); break;
                    case 3: play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_CREDITS_SELECT, 0); break;
                    case 4: play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_ABOUT, 0); break;
                    case 5: play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_QUIT_CONFIRM, 0); break;
                }
            }
            return;
        }

        case BLSCR_PLAYMENU: {
            if (key == BLKEY_UP)   { a->sel = (a->sel + 5) % 6; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % 6; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MAINMENU, 0); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_PLAY);
                a->fromStoryProfile = 0;
                a->fromStyleEditor = 0;
                switch (a->sel) {
                    case 0:
                        a->mode = BLMODE_STORY;
                        if (story_any_slot_used(a)) {
                            goto_screen(a, BLSCR_STORY_CONTINUE, 1);
                        } else {
                            a->storySlotCursor = 0;
                            a->storyNewFocus = 0;
                            goto_screen(a, BLSCR_STORY_NEW_SELECT, 0);
                        }
                        break;
                    case 1: a->mode = BLMODE_ARCADE; a->fightIdx = 0; a->modeScore = 0; goto_screen(a, BLSCR_MODE_CONFIG, 0); break;
                    case 2: a->mode = BLMODE_TIMEATTACK; a->fightIdx = 0; a->totalTimeMs = 0; goto_screen(a, BLSCR_MODE_CONFIG, 0); break;
                    case 3: a->mode = BLMODE_VERSUS; goto_screen(a, BLSCR_MODE_CONFIG, 0); break;
                    case 4: a->mode = BLMODE_SURVIVAL; a->fightIdx = 0; a->survivalHp = 100; goto_screen(a, BLSCR_MODE_CONFIG, 0); break;
                    case 5: a->mode = BLMODE_TRAINING; goto_screen(a, BLSCR_TRAINING_ROOT, 0); break;
                }
            }
            return;
        }

        // ---- Story Slot & Difficulty Screens ----
        case BLSCR_STORY_CONTINUE: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_PLAYMENU, 0); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                if (a->sel == 0) {
                    a->storySlotCursor = a->prof.activeSlot;
                    a->storyNewFocus = 0;
                    goto_screen(a, BLSCR_STORY_NEW_SELECT, 0);
                } else {
                    int bestSlot = a->prof.activeSlot;
                    if (!a->prof.storySlots[bestSlot].used) {
                        for (int i = 0; i < 3; ++i) if (a->prof.storySlots[i].used) { bestSlot = i; break; }
                    }
                    a->storySlotCursor = bestSlot;
                    goto_screen(a, BLSCR_STORY_LOAD_SELECT, 0);
                }
            }
            return;
        }

        case BLSCR_STORY_NEW_SELECT: {
            if (key == BLKEY_UP) {
                if (a->storyNewFocus > 0) { a->storyNewFocus--; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_DOWN) {
                if (a->storyNewFocus < 2) { a->storyNewFocus++; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_LEFT) {
                if (a->storyNewFocus == 0) a->storySlotCursor = (a->storySlotCursor + 2) % 3;
                else if (a->storyNewFocus == 1) a->prof.newStoryDiff = (a->prof.newStoryDiff + 2) % 3;
                play_sfx(a, SFX_MOVE);
            } else if (key == BLKEY_RIGHT) {
                if (a->storyNewFocus == 0) a->storySlotCursor = (a->storySlotCursor + 1) % 3;
                else if (a->storyNewFocus == 1) a->prof.newStoryDiff = (a->prof.newStoryDiff + 1) % 3;
                play_sfx(a, SFX_MOVE);
            } else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                if (story_any_slot_used(a)) goto_screen(a, BLSCR_STORY_CONTINUE, 0);
                else goto_screen(a, BLSCR_PLAYMENU, 0);
            } else if (key == BLKEY_OK) {
                story_try_new_slot(a);
            }
            return;
        }

        case BLSCR_STORY_LOAD_SELECT: {
            if (key == BLKEY_LEFT) { a->storySlotCursor = (a->storySlotCursor + 2) % 3; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_RIGHT) { a->storySlotCursor = (a->storySlotCursor + 1) % 3; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_STORY_CONTINUE, 1); }
            else if (key == BLKEY_OK) {
                if (a->prof.storySlots[a->storySlotCursor].used) {
                    play_sfx(a, SFX_PLAY);
                    story_continue_slot(a, a->storySlotCursor);
                } else {
                    play_sfx(a, SFX_BACK);
                    goto_screen(a, BLSCR_STORY_SLOT_EMPTY, 0);
                }
            }
            return;
        }

        case BLSCR_STORY_SLOT_EMPTY: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_STORY_LOAD_SELECT, 0);
            }
            return;
        }

        case BLSCR_STORY_OVERWRITE: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_STORY_NEW_SELECT, 0); }
            else if (key == BLKEY_OK) {
                if (a->sel == 1) {
                    play_sfx(a, SFX_PLAY);
                    story_start_new(a, a->storyPendingSlot);
                } else {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_STORY_NEW_SELECT, 0);
                }
            }
            return;
        }

        case BLSCR_STORY_MAP: {
            if (key == BLKEY_LEFT)       story_map_navigate(a, -1, 0);
            else if (key == BLKEY_RIGHT) story_map_navigate(a, +1, 0);
            else if (key == BLKEY_UP)    story_map_navigate(a, 0, -1);
            else if (key == BLKEY_DOWN)  story_map_navigate(a, 0, +1);
            else if (key == BLKEY_BACK) {
                save_prof(a);
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_PLAYMENU, 0);
            } else if (key == BLKEY_OK) {
                BLStorySlot* s = active_slot(a);
                const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
                if (a->storyMapSel == ch.evCount) {
                    play_sfx(a, SFX_MOVE);
                    a->fromStoryProfile = 1;
                    goto_screen(a, BLSCR_STORY_PROFILE, 0);
                } else if (story_is_event_available(s, s->chapter, a->storyMapSel)) {
                    s->curEvent = (short)a->storyMapSel;
                    play_sfx(a, SFX_PLAY);
                    goto_screen(a, BLSCR_STORY_EVENT_DETAILS, 0);
                }
            }
            return;
        }

        case BLSCR_STORY_EVENT_DETAILS: {
            if (key == BLKEY_BACK) {
                active_slot(a)->curEvent = -1;
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_STORY_MAP, 0);
            } else if (key == BLKEY_OK) {
                BLStorySlot* s = active_slot(a);
                s->curSub = 0;
                s->curSubFight = 0;
                s->eventAccScore = 0;
                s->eventTimeMs = 0;
                a->survivalHp = 100;
                play_sfx(a, SFX_PLAY);
                save_prof(a);
                story_play_subevent(a);
            }
            return;
        }

        case BLSCR_STORY_PROFILE: {
            // storyplayerprofile.ui: [Style Editor, Achievements, Statistics, Art, Fighters]
            const int nOpt = 5;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                a->fromStoryProfile = 0;
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_STORY_MAP, 0);
            } else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                a->fromStoryProfile = 1;
                if (a->sel == 0) goto_screen(a, BLSCR_STYLE_EDITOR, 0);
                else if (a->sel == 1) goto_screen(a, BLSCR_ACHIEVEMENTS, 0);
                else if (a->sel == 2) goto_screen(a, BLSCR_STATS, 0);
                else if (a->sel == 3) goto_screen(a, BLSCR_ART_GALLERY, 0);
                else goto_screen(a, BLSCR_FIGHTER_GALLERY_SELECT, 0);
            }
            return;
        }

        case BLSCR_STORY_PICTURE: {
            BLStorySlot* s = active_slot(a);
            const BLStoryChapter& ch = KStoryChapters[s->chapter % BL_STORY_NCHAPTERS];
            const BLStoryEvent& ev = KStoryEvents[ch.evStart + (s->curEvent >= 0 ? s->curEvent : 0)];
            const BLStorySub& sub = KStorySubs[ev.subStart + s->curSub];
            bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            int totalPages = paginate_text_slice(a, tr(a, sub.textKey), 0, 440, isP ? 100 : 62, BLTXT_CENTER, BLTXT_SHADOW, true, 0, 0, 0);

            if (key == BLKEY_LEFT) {
                if (a->pageIdx > 0) { a->pageIdx--; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_OK || key == BLKEY_RIGHT) {
                if (a->pageIdx + 1 < totalPages) {
                    a->pageIdx++;
                    play_sfx(a, SFX_MOVE);
                } else {
                    play_sfx(a, SFX_PAGEFLIP);
                    s->curSub++;
                    save_prof(a);
                    story_play_subevent(a);
                }
            } else if (key == BLKEY_BACK) {
                // game.states: storypicture rsk -> nextstorysubevent
                play_sfx(a, SFX_PAGEFLIP);
                s->curSub++;
                save_prof(a);
                story_play_subevent(a);
            }
            return;
        }

        case BLSCR_STORY_SUMMARY: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_PLAY);
                BLStorySlot* sl = active_slot(a);
                sl->eventAccScore = 0;
                sl->eventTimeMs = 0;
                save_prof(a);
                drain_popups_or_goto(a, BLSCR_STORY_MAP, 0, 1);
            }
            return;
        }

        case BLSCR_LEVEL_UP: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_MOVE);
                drain_popups_or_goto(a, a->afterPopupScreen, a->afterPopupSel, a->afterPopupResumeStory);
            }
            return;
        }

        // ---- Practice & Style (trainingmenu.ui -> selecttraining.ui / styleeditor.ui) ----
        case BLSCR_TRAINING_ROOT: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_PLAYMENU, 5); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_PLAY);
                if (a->sel == 0) goto_screen(a, BLSCR_TRAINING_MENU, 0);
                else goto_screen(a, BLSCR_STYLE_EDITOR, 0);
            }
            return;
        }

        case BLSCR_TRAINING_MENU: {
            // Exact selecttraining.ui: 7 options [Free Training, Movements, Attacks, Defense, Grabs, Special Moves, End Moves]
            const int nOpt = BL_NUM_TRAININGS;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_TRAINING_ROOT, 0); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_PLAY);
                a->fromStyleEditor = 0;
                if (a->sel == 0) {
                    a->trainLesson = 0;
                    goto_screen(a, BLSCR_MODE_CONFIG, 0);
                } else {
                    a->trainLesson = a->sel;
                    goto_screen(a, BLSCR_TRAINING_INTRO, 0);
                }
            }
            return;
        }

        case BLSCR_TRAINING_INTRO: {
            const BLTrainLesson& l = KTrainLessons[a->trainLesson % BL_NUM_TRAININGS];
            int totalPages = paginate_text_slice(a, tr(a, l.explKey), 0, 432, 174, BLTXT_LEFT, BLTXT_SHADOW, false, 0, 0, 0);
            if (key == BLKEY_LEFT || key == BLKEY_UP) {
                if (a->pageIdx > 0) { a->pageIdx--; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_RIGHT || key == BLKEY_DOWN) {
                if (a->pageIdx + 1 < totalPages) { a->pageIdx++; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_TRAINING_MENU, a->trainLesson);
            } else if (key == BLKEY_OK) {
                if (a->pageIdx + 1 < totalPages) {
                    a->pageIdx++; play_sfx(a, SFX_MOVE);
                } else {
                    play_sfx(a, SFX_PLAY);
                    launch_match_now(a);
                }
            }
            return;
        }

        case BLSCR_STYLE_EDITOR: {
            // styleeditor.ui: [Special, Grabs, End Moves, Reset Style, Try, Help] (no Try in storystyleeditor.ui!)
            int nOpt = a->fromStoryProfile ? 5 : 6;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                if (a->fromStoryProfile) goto_screen(a, BLSCR_STORY_PROFILE, 0);
                else if (a->fromPause) { a->fromPause = 0; goto_screen(a, BLSCR_TRAINING_ROOT, 1); }
                else goto_screen(a, BLSCR_TRAINING_ROOT, 1);
            } else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                if (a->sel == 0) { a->styleCat = 0; goto_screen(a, BLSCR_STYLE_SUBCAT, 0); }
                else if (a->sel == 1) { a->styleCat = 1; goto_screen(a, BLSCR_STYLE_SUBCAT, 0); }
                else if (a->sel == 2) { a->styleCat = 2; a->styleSlot = 6; goto_screen(a, BLSCR_STYLE_PICK, a->prof.stylePick[6]); }
                else if (a->sel == 3) { goto_screen(a, BLSCR_CONFIRM_RESET_STYLE, 0); }
                else if (!a->fromStoryProfile && a->sel == 4) {
                    // StartTrainingFromStyleEditor (0x1976b8)
                    a->mode = BLMODE_TRAINING;
                    a->fromStyleEditor = 1;
                    a->trainLesson = 0;
                    if (a->p1Char < 0 || a->p1Char > 3 || !BLApp_IsFighterUnlocked(a, a->p1Char)) a->p1Char = 2;
                    a->p2Char = 4;
                    a->scenery = 0;
                    a->trainAiMode = 0;
                    pick_loading_tip(a, "loading1");
                    goto_screen(a, BLSCR_FIGHT_PREVIEW, 0);
                } else {
                    goto_screen(a, BLSCR_STYLE_HELP, 0);
                }
            }
            return;
        }

        case BLSCR_STYLE_HELP: {
            bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            int totalPages = paginate_text_slice(a, tr(a, "style_editor_help"), 0, isP ? 404 : 340, isP ? 186 : 140, BLTXT_CENTER, BLTXT_SHADOW, true, 0, 0, 0);
            if (key == BLKEY_LEFT && a->pageIdx > 0) { a->pageIdx--; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_OK || key == BLKEY_RIGHT) {
                if (a->pageIdx + 1 < totalPages) { a->pageIdx++; play_sfx(a, SFX_MOVE); }
                else { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_STYLE_EDITOR, a->fromStoryProfile ? 4 : 5); }
            } else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_STYLE_EDITOR, a->fromStoryProfile ? 4 : 5);
            }
            return;
        }

        case BLSCR_STYLE_SUBCAT: {
            int nOpt = (a->styleCat == 0) ? 4 : 2;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_STYLE_EDITOR, a->styleCat); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                a->styleSlot = (a->styleCat == 0) ? a->sel : (4 + a->sel);
                goto_screen(a, BLSCR_STYLE_PICK, a->prof.stylePick[a->styleSlot]);
            }
            return;
        }

        case BLSCR_STYLE_PICK: {
            int cnt = KStyleSlotCount[a->styleSlot];
            int base = KStyleSlotStart[a->styleSlot];
            if (key == BLKEY_UP || key == BLKEY_DOWN) {
                // Toggle styleeditorselectfighterhidden (full unobstructed 3D Bruce Lee move preview)
                a->stylePreviewFull ^= 1;
                play_sfx(a, SFX_MOVE);
            } else if (key == BLKEY_LEFT)  { a->sel = (a->sel + cnt - 1) % cnt; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % cnt; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_BACK) {
                if (a->stylePreviewFull) { a->stylePreviewFull = 0; play_sfx(a, SFX_MOVE); return; }
                play_sfx(a, SFX_BACK);
                if (a->styleCat == 2) goto_screen(a, BLSCR_STYLE_EDITOR, 2);
                else goto_screen(a, BLSCR_STYLE_SUBCAT, a->styleCat == 0 ? a->styleSlot : (a->styleSlot - 4));
            } else if (key == BLKEY_OK) {
                if (a->stylePreviewFull) { a->stylePreviewFull = 0; play_sfx(a, SFX_MOVE); return; }
                if (BLApp_IsStyleMoveUnlocked(a, base + a->sel)) {
                    a->prof.stylePick[a->styleSlot] = a->sel;
                    save_prof(a);
                    play_sfx(a, SFX_PLAY);
                } else {
                    play_sfx(a, SFX_BACK);
                }
            }
            return;
        }

        case BLSCR_CONFIRM_RESET_STYLE: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_STYLE_EDITOR, 3); }
            else if (key == BLKEY_OK) {
                if (a->sel == 1) {
                    for (int i = 0; i < 7; ++i) a->prof.stylePick[i] = 0;
                    save_prof(a);
                    play_sfx(a, SFX_PLAY);
                } else {
                    play_sfx(a, SFX_MOVE);
                }
                goto_screen(a, BLSCR_STYLE_EDITOR, 3);
            }
            return;
        }

        // ---- Mode Config & Fighter/Stage Selection (with authentic CUnlocker locks) ----
        case BLSCR_MODE_CONFIG: {
            int nOpt = (a->mode == BLMODE_VERSUS || a->mode == BLMODE_TRAINING) ? 5 : 3;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                if (a->mode == BLMODE_TRAINING) goto_screen(a, BLSCR_TRAINING_MENU, 0);
                else goto_screen(a, BLSCR_PLAYMENU, 0);
            } else if (key == BLKEY_OK) {
                if (a->sel == 0) {
                    a->fightIdx = 0; a->modeScore = 0; a->survivalHp = 100; a->totalTimeMs = 0; a->newRecord = 0;
                    shuffle_sequences(a);
                    prepare_next_mode_fight(a);
                } else if (a->sel == 1) {
                    play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_SELECT_FIGHTER, a->p1Char);
                } else if (nOpt == 5 && a->sel == 2) {
                    play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_SELECT_OPPONENT, a->p2Char);
                } else if (nOpt == 5 && a->sel == 3) {
                    play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_SELECT_SCENERY, a->scenery);
                } else {
                    play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_COMBAT_SETTINGS, 0);
                }
            }
            return;
        }

        case BLSCR_SELECT_FIGHTER: {
            if (key == BLKEY_LEFT)  { a->sel = (a->sel + BL_NUM_CHARS - 1) % BL_NUM_CHARS; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % BL_NUM_CHARS; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MODE_CONFIG, 1); }
            else if (key == BLKEY_OK) {
                if (BLApp_IsFighterUnlocked(a, a->sel)) {
                    a->p1Char = a->sel;
                    play_sfx(a, SFX_PLAY);
                    goto_screen(a, BLSCR_MODE_CONFIG, 0);
                } else {
                    play_sfx(a, SFX_BACK);
                }
            }
            return;
        }

        case BLSCR_SELECT_OPPONENT: {
            if (key == BLKEY_LEFT)  { a->sel = (a->sel + BL_NUM_CHARS - 1) % BL_NUM_CHARS; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % BL_NUM_CHARS; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MODE_CONFIG, 2); }
            else if (key == BLKEY_OK) {
                if (BLApp_IsFighterUnlocked(a, a->sel)) {
                    a->p2Char = a->sel;
                    play_sfx(a, SFX_PLAY);
                    goto_screen(a, BLSCR_MODE_CONFIG, 0);
                } else {
                    play_sfx(a, SFX_BACK);
                }
            }
            return;
        }

        case BLSCR_SELECT_SCENERY: {
            if (key == BLKEY_LEFT)  { a->sel = (a->sel + BL_NUM_SCENES - 1) % BL_NUM_SCENES; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % BL_NUM_SCENES; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MODE_CONFIG, 3); }
            else if (key == BLKEY_OK) {
                if (BLApp_IsSceneryUnlocked(a, a->sel)) {
                    a->scenery = a->sel;
                    play_sfx(a, SFX_PLAY);
                    goto_screen(a, BLSCR_MODE_CONFIG, 0);
                } else {
                    play_sfx(a, SFX_BACK);
                }
            }
            return;
        }

        case BLSCR_COMBAT_SETTINGS: {
            int rows = combat_settings_rows(a->mode);
            if (key == BLKEY_UP)   { a->sel = (a->sel + rows - 1) % rows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % rows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_LEFT) adjust_combat_setting(a, a->sel, -1);
            else if (key == BLKEY_RIGHT) adjust_combat_setting(a, a->sel, +1);
            else if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_MODE_CONFIG, 0);
            }
            return;
        }

        case BLSCR_FIGHT_PREVIEW:
            if (key == BLKEY_OK) {
                if (a->vsStage == 1) a->vsStage = 3; // finish presenting 1 full portrait frame before blocking on 3D load
                else if (a->vsStage != 3) launch_match_now(a);
            }
            return;

        // ---- Mode-Specific Pause Menu & Command List ----
        case BLSCR_PAUSE: {
            const char* labels[8]; int actions[8];
            int nOpt = build_pause_menu(a, labels, actions);
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK || key == BLKEY_PAUSE) {
                play_sfx(a, SFX_MOVE);
                a->screen = BLSCR_FIGHTING;
                if (a->cb.resumeFight) a->cb.resumeFight(a->cb.user);
            } else if (key == BLKEY_OK) {
                int act = actions[a->sel % nOpt];
                if (act == PA_RESUME) {
                    play_sfx(a, SFX_MOVE);
                    a->screen = BLSCR_FIGHTING;
                    if (a->cb.resumeFight) a->cb.resumeFight(a->cb.user);
                } else if (act == PA_TRAIN_SEL) {
                    play_sfx(a, SFX_BACK);
                    a->fromPause = 0;
                    if (a->cb.abortFight) a->cb.abortFight(a->cb.user);
                    goto_screen(a, BLSCR_TRAINING_MENU, a->trainLesson);
                } else if (act == PA_STYLE) {
                    play_sfx(a, SFX_MOVE);
                    a->fromPause = 0;
                    if (a->cb.abortFight) a->cb.abortFight(a->cb.user);
                    goto_screen(a, BLSCR_STYLE_EDITOR, 0);
                } else if (act == PA_CMD) {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_COMMAND_LIST, 0);
                } else if (act == PA_SETTINGS) {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_SETTINGS, 0);
                } else if (act == PA_DEV) {
                    play_sfx(a, SFX_MOVE);
                    a->screen = BLSCR_FIGHTING;
                    if (a->cb.resumeFight) a->cb.resumeFight(a->cb.user);
                    if (a->cb.openDevMenu) a->cb.openDevMenu(a->cb.user);
                } else if (act == PA_MAP) {
                    play_sfx(a, SFX_BACK);
                    a->confirmBackToMap = 1;
                    goto_screen(a, BLSCR_CONFIRM_MAINMENU, 0);
                } else if (act == PA_MAIN) {
                    play_sfx(a, SFX_BACK);
                    a->confirmBackToMap = 0;
                    goto_screen(a, BLSCR_CONFIRM_MAINMENU, 0);
                }
            }
            return;
        }

        case BLSCR_COMMAND_LIST: {
            int vis[48];
            int nVis = build_command_rows(a, vis);
            if (key == BLKEY_UP)   { if (a->scrollY > 0) { a->scrollY--; play_sfx(a, SFX_MOVE); } }
            else if (key == BLKEY_DOWN) { if (a->scrollY + 6 < nVis) { a->scrollY++; play_sfx(a, SFX_MOVE); } }
            else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_PAUSE, 0);
            }
            return;
        }

        case BLSCR_CONFIRM_MAINMENU: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_PAUSE, 0); }
            else if (key == BLKEY_OK) {
                if (a->sel == 1) {
                    play_sfx(a, SFX_BACK);
                    a->fromPause = 0;
                    if (a->cb.abortFight) a->cb.abortFight(a->cb.user);
                    if (a->mode == BLMODE_STORY && a->confirmBackToMap) {
                        BLStorySlot* s = active_slot(a);
                        s->curEvent = -1; s->curSub = 0; s->curSubFight = 0;
                        save_prof(a);
                        story_launch_state(a);
                    } else {
                        goto_screen(a, BLSCR_MAINMENU, 0);
                    }
                } else {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_PAUSE, 0);
                }
            }
            return;
        }

        // ---- Popups, Fight Stats, Results, Retry ----
        case BLSCR_UNLOCK_POPUP: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                if (a->unlQHead != a->unlQTail) a->unlQHead = (a->unlQHead + 1) & 31;
                play_sfx(a, SFX_MOVE);
                drain_popups_or_goto(a, a->afterPopupScreen, a->afterPopupSel, a->afterPopupResumeStory);
            }
            return;
        }

        case BLSCR_ACHV_POPUP: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                if (a->achvQHead != a->achvQTail) a->achvQHead = (a->achvQHead + 1) & 31;
                play_sfx(a, SFX_MOVE);
                drain_popups_or_goto(a, a->afterPopupScreen, a->afterPopupSel, a->afterPopupResumeStory);
            }
            return;
        }

        case BLSCR_FIGHT_STATS: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_PLAY);
                if (a->mode == BLMODE_STORY) {
                    BLStorySlot* sl = active_slot(a);
                    const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
                    const BLStoryEvent& ev = KStoryEvents[ch.evStart + (sl->curEvent >= 0 ? sl->curEvent : 0)];
                    const BLStorySub& sub = KStorySubs[ev.subStart + sl->curSub];
                    sl->curSubFight++;
                    int maxF = sub.maxFights > 0 ? sub.maxFights : (sub.nOpp > 0 ? sub.nOpp : 1);
                    if (sl->curSubFight < maxF && sl->curSubFight < (int)sub.nOpp) {
                        save_prof(a);
                        story_play_subevent(a);
                    } else {
                        sl->curSub++;
                        sl->curSubFight = 0;
                        // Exact CBruceLeeStoryMode::HasStoryModeSubEventScoreSummary / StoryEventCompletionBonus (0x1f4700):
                        // triggered by subevent type (Arcade/Survival/TimeAttack), including main-story Survival fights (Ch3 E07 / Ch5 E07)!
                        if (sub.type == BSUB_ARCADE || sub.type == BSUB_SURVIVAL || sub.type == BSUB_TIMEATTACK) {
                            int bonus = (sub.type == BSUB_ARCADE ? 250 : (sub.type == BSUB_SURVIVAL ? 150 : 125)) + 25 * (int)sl->difficulty;
                            a->lastCompletionBonus = bonus;
                            sl->exp += bonus;
                            story_update_level_and_exp_unlocks(a, sl);
                            save_prof(a);
                            goto_screen(a, BLSCR_STORY_SUMMARY, 0);
                        } else {
                            save_prof(a);
                            drain_popups_or_goto(a, BLSCR_STORY_MAP, 0, 1);
                        }
                    }
                } else if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_TIMEATTACK) {
                    if (a->fightIdx >= 8) goto_screen(a, BLSCR_MODE_RESULTS, 0);
                    else prepare_next_mode_fight(a);
                } else if (a->mode == BLMODE_SURVIVAL) {
                    prepare_next_mode_fight(a);
                } else {
                    goto_screen(a, BLSCR_MAINMENU, 0);
                }
            }
            return;
        }

        case BLSCR_MODE_RESULTS: {
            if (key == BLKEY_OK || key == BLKEY_BACK) {
                play_sfx(a, SFX_MOVE);
                if (a->mode == BLMODE_VERSUS) goto_screen(a, BLSCR_RETRY_ASK, 0);
                else goto_screen(a, BLSCR_MAINMENU, 0);
            }
            return;
        }

        case BLSCR_RETRY_ASK: {
            int nOpt = (a->mode == BLMODE_VERSUS) ? 3 : 2;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nOpt - 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nOpt; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                if (a->mode == BLMODE_STORY) {
                    BLStorySlot* s = active_slot(a);
                    s->curEvent = -1; s->curSub = 0; s->curSubFight = 0;
                    story_launch_state(a);
                } else goto_screen(a, BLSCR_MAINMENU, 0);
            } else if (key == BLKEY_OK) {
                if (a->sel == 0) {
                    play_sfx(a, SFX_PLAY);
                    if (a->mode == BLMODE_STORY) {
                        BLStorySlot* s = active_slot(a);
                        s->curSubFight = 0;
                        s->eventTimeMs = 0;
                        a->survivalHp = 100;
                        story_play_subevent(a);
                    } else {
                        goto_screen(a, BLSCR_FIGHT_PREVIEW, 0);
                    }
                } else if (a->mode == BLMODE_VERSUS && a->sel == 1) {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_MODE_CONFIG, 0);
                } else {
                    play_sfx(a, SFX_BACK);
                    if (a->mode == BLMODE_STORY) {
                        BLStorySlot* s = active_slot(a);
                        s->curEvent = -1; s->curSub = 0; s->curSubFight = 0;
                        story_launch_state(a);
                    } else if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_TIMEATTACK) {
                        goto_screen(a, BLSCR_MODE_RESULTS, 0);
                    } else {
                        goto_screen(a, BLSCR_MAINMENU, 0);
                    }
                }
            }
            return;
        }

        // ---- Settings (Audio, Languages EN/VI/ID, Remappable Controls, 6-Level Graphics) ----
        case BLSCR_SETTINGS: {
            if (key == BLKEY_UP)   { a->sel = (a->sel + 3) % 4; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % 4; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                if (a->fromPause) goto_screen(a, BLSCR_PAUSE, 0);
                else goto_screen(a, BLSCR_MAINMENU, 2);
            } else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                if (a->sel == 0) goto_screen(a, BLSCR_SETTINGS_AUDIO, 0);
                else if (a->sel == 1) goto_screen(a, BLSCR_SETTINGS_LANG, a->prof.language);
                else if (a->sel == 2) goto_screen(a, BLSCR_SETTINGS_CONTROLS, 0);
                else {
                    int lv = (int)a->prof.gfxPreset;
                    if (lv < 1 || lv > 8) lv = 1;
                    goto_screen(a, BLSCR_SETTINGS_GRAPHICS, 8 - lv); // rows 0..7 = L8..L1, rows 8..10 = Shadows/CPS/SceneAnim
                }
            }
            return;
        }

        case BLSCR_SETTINGS_GRAPHICS: {
            const int nRows = 11; // 8 graphics presets (rows 0..7) + 3 independent effects (Shadows=8, CPS=9, SceneAnim=10)
            if (key == BLKEY_UP)   { a->sel = (a->sel + nRows - 1) % nRows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nRows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_SETTINGS, 3);
            } else if ((key == BLKEY_LEFT || key == BLKEY_RIGHT || key == BLKEY_OK) && a->sel >= 8) {
                if (a->sel == 8) {
                    a->prof.shadowOpt = (unsigned char)((a->prof.shadowOpt == 2) ? 1 : 2);
                    if (a->cb.setShadows) a->cb.setShadows(a->cb.user, (int)a->prof.shadowOpt);
                } else if (a->sel == 9) {
                    a->prof.cpsOpt = (unsigned char)((a->prof.cpsOpt == 2) ? 1 : 2);
                    if (a->cb.setCps) a->cb.setCps(a->cb.user, (int)a->prof.cpsOpt);
                } else if (a->sel == 10) {
                    a->prof.sceneAnimOpt = (unsigned char)((a->prof.sceneAnimOpt == 2) ? 1 : 2);
                    if (a->cb.setSceneAnim) a->cb.setSceneAnim(a->cb.user, (int)a->prof.sceneAnimOpt);
                }
                save_prof(a);
                play_sfx(a, SFX_MOVE);
            } else if (key == BLKEY_OK) {
                int lv = 8 - a->sel;
                if (lv < 1) lv = 1;
                if (lv > 8) lv = 8;
                a->prof.gfxPreset = (unsigned char)lv;
                if (a->cb.setGraphics) a->cb.setGraphics(a->cb.user, lv);
                save_prof(a);
                play_sfx(a, SFX_PLAY);
            }
            return;
        }

        case BLSCR_SETTINGS_AUDIO: {
            if (key == BLKEY_UP || key == BLKEY_DOWN) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_LEFT) {
                if (a->sel == 0 && a->prof.musicVol > 0) a->prof.musicVol--;
                else if (a->sel == 1 && a->prof.soundVol > 0) a->prof.soundVol--;
                apply_audio(a); play_sfx(a, SFX_MOVE); save_prof(a);
            } else if (key == BLKEY_RIGHT) {
                if (a->sel == 0 && a->prof.musicVol < 10) a->prof.musicVol++;
                else if (a->sel == 1 && a->prof.soundVol < 10) a->prof.soundVol++;
                apply_audio(a); play_sfx(a, SFX_MOVE); save_prof(a);
            } else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                save_prof(a);
                goto_screen(a, BLSCR_SETTINGS, 0);
            }
            return;
        }

        case BLSCR_SETTINGS_LANG: {
            if (key == BLKEY_UP)   { a->sel = (a->sel + BLLANG_COUNT - 1) % BLLANG_COUNT; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % BLLANG_COUNT; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_SETTINGS, 1);
            } else if (key == BLKEY_OK) {
                a->prof.language = a->sel;
                if (a->cb.setLanguage) a->cb.setLanguage(a->cb.user, a->prof.language);
                save_prof(a);
                play_sfx(a, SFX_PLAY);
                goto_screen(a, BLSCR_SETTINGS, 1);
            }
            return;
        }

        case BLSCR_SETTINGS_CONTROLS: {
            if (a->waitingKey) {
                if (key == BLKEY_BACK) { a->waitingKey = 0; play_sfx(a, SFX_BACK); }
                return;
            }
            const int nRows = BLACT_COUNT + 1;
            if (key == BLKEY_UP)   { a->sel = (a->sel + nRows - 1) % nRows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nRows; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                save_prof(a);
                goto_screen(a, BLSCR_SETTINGS, 2);
            } else if (key == BLKEY_OK) {
                if (a->sel < BLACT_COUNT) {
                    a->waitingKey = 1;
                    play_sfx(a, SFX_MOVE);
                } else {
                    BLApp_DefaultKeyMap(a->prof.keyMap);
                    save_prof(a);
                    play_sfx(a, SFX_PLAY);
                }
            }
            return;
        }

        // ---- Player Profile, Achievements, Stats, Art Gallery, Fighter Gallery ----
        case BLSCR_PLAYER_PROFILE: {
            if (key == BLKEY_UP)   { a->sel = (a->sel + 3) % 4; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN) { a->sel = (a->sel + 1) % 4; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MAINMENU, 1); }
            else if (key == BLKEY_OK) {
                play_sfx(a, SFX_MOVE);
                if (a->sel == 0) goto_screen(a, BLSCR_ACHIEVEMENTS, 0);
                else if (a->sel == 1) goto_screen(a, BLSCR_STATS, 0);
                else if (a->sel == 2) goto_screen(a, BLSCR_ART_GALLERY, 0);
                else goto_screen(a, BLSCR_FIGHTER_GALLERY_SELECT, 0);
            }
            return;
        }

        case BLSCR_ACHIEVEMENTS: {
            const int nPages = (BL_NUM_ACHVS + 3) / 4;
            if (key == BLKEY_LEFT || key == BLKEY_UP)   { a->sel = (a->sel + nPages - 1) % nPages; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_RIGHT || key == BLKEY_DOWN) { a->sel = (a->sel + 1) % nPages; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, a->fromStoryProfile ? BLSCR_STORY_PROFILE : BLSCR_PLAYER_PROFILE, a->fromStoryProfile ? 1 : 0);
            }
            return;
        }

        case BLSCR_STATS: {
            if (key == BLKEY_LEFT)  { a->sel = (a->sel + 2) % 3; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % 3; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, a->fromStoryProfile ? BLSCR_STORY_PROFILE : BLSCR_PLAYER_PROFILE, a->fromStoryProfile ? 2 : 1);
            }
            return;
        }

        case BLSCR_ART_GALLERY: {
            // CUnlocker::SetArtPicturesToSlider (0x17f130): slider contains unlocked artworks
            int nUnl = 0;
            for (int i = 0; i < BL_NUM_ARTS; ++i) if (BLApp_IsArtUnlocked(a, i)) nUnl++;
            if (nUnl <= 0) nUnl = 1;
            if (key == BLKEY_LEFT)  { a->sel = (a->sel + nUnl - 1) % nUnl; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % nUnl; play_sfx(a, SFX_PAGEFLIP); }
            else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, a->fromStoryProfile ? BLSCR_STORY_PROFILE : BLSCR_PLAYER_PROFILE, a->fromStoryProfile ? 3 : 2);
            }
            return;
        }

        case BLSCR_FIGHTER_GALLERY_SELECT: {
            // 5x2 grid on landscape (fightergalleryselect.ui); symmetrical 2x5 grid on portrait
            const bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            if (key == BLKEY_LEFT)       { a->sel = (a->sel + BL_NUM_PROFILES - 1) % BL_NUM_PROFILES; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_RIGHT) { a->sel = (a->sel + 1) % BL_NUM_PROFILES; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_UP)    { a->sel = (a->sel + BL_NUM_PROFILES - (isP ? 2 : 5)) % BL_NUM_PROFILES; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_DOWN)  { a->sel = (a->sel + (isP ? 2 : 5)) % BL_NUM_PROFILES; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, a->fromStoryProfile ? BLSCR_STORY_PROFILE : BLSCR_PLAYER_PROFILE, a->fromStoryProfile ? 4 : 3);
            } else if (key == BLKEY_OK) {
                if (BLApp_IsProfileUnlocked(a, a->sel)) {
                    play_sfx(a, SFX_PLAY);
                    goto_screen(a, BLSCR_FIGHTER_GALLERY, a->sel);
                } else {
                    play_sfx(a, SFX_BACK);
                }
            }
            return;
        }

        case BLSCR_FIGHTER_GALLERY: {
            const BLUniqueProfile& up = KUniqueProfiles[a->sel % BL_NUM_PROFILES];
            bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            int totalPages = paginate_text_slice(a, tr(a, up.profileTextKey), 0, isP ? 440 : 230, isP ? 136 : 200, BLTXT_LEFT, BLTXT_SHADOW, false, 0, 0, 0);
            if (key == BLKEY_UP || key == BLKEY_LEFT) {
                if (a->pageIdx > 0) { a->pageIdx--; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_DOWN || key == BLKEY_RIGHT || key == BLKEY_OK) {
                if (a->pageIdx + 1 < totalPages) { a->pageIdx++; play_sfx(a, SFX_MOVE); }
                else if (key == BLKEY_OK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_FIGHTER_GALLERY_SELECT, a->sel); }
            } else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_FIGHTER_GALLERY_SELECT, a->sel);
            }
            return;
        }

        // ---- Credits, About, Quit ----
        case BLSCR_CREDITS_SELECT: {
            if (key == BLKEY_LEFT || key == BLKEY_RIGHT || key == BLKEY_UP || key == BLKEY_DOWN) {
                a->sel ^= 1; play_sfx(a, SFX_MOVE);
            } else if (key == BLKEY_BACK) { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MAINMENU, 3); }
            else if (key == BLKEY_OK) {
                a->creditsIdx = a->sel;
                play_sfx(a, SFX_MOVE);
                play_music(a, "tournament_night_bl");
                goto_screen(a, BLSCR_CREDITS_ROLL, 0);
            }
            return;
        }

        case BLSCR_CREDITS_ROLL: {
            if (key == BLKEY_UP) {
                a->scrollY -= 36; if (a->scrollY < 0) a->scrollY = 0;
            } else if (key == BLKEY_DOWN) {
                a->scrollY += 36;
            } else if (key == BLKEY_BACK || key == BLKEY_OK) {
                play_sfx(a, SFX_BACK);
                if (a->mode == BLMODE_STORY && a->afterPopupResumeStory) {
                    a->afterPopupResumeStory = 0;
                    story_launch_state(a);
                } else {
                    play_music(a, "main_theme_bl");
                    goto_screen(a, BLSCR_CREDITS_SELECT, a->creditsIdx);
                }
            }
            return;
        }

        case BLSCR_ABOUT: {
            bool isP = (a->cv && a->cv->dispW < a->cv->dispH);
            int totalPages = paginate_text_slice(a, tr(a, "disclaimer"), 0, isP ? 432 : 420, isP ? 194 : 170, BLTXT_CENTER, BLTXT_SHADOW, false, 0, 0, 0);
            if (key == BLKEY_UP || key == BLKEY_LEFT) {
                if (a->pageIdx > 0) { a->pageIdx--; play_sfx(a, SFX_MOVE); }
            } else if (key == BLKEY_DOWN || key == BLKEY_RIGHT || key == BLKEY_OK) {
                if (a->pageIdx + 1 < totalPages) { a->pageIdx++; play_sfx(a, SFX_MOVE); }
                else { play_sfx(a, SFX_BACK); goto_screen(a, BLSCR_MAINMENU, 4); }
            } else if (key == BLKEY_BACK) {
                play_sfx(a, SFX_BACK);
                goto_screen(a, BLSCR_MAINMENU, 4);
            }
            return;
        }

        case BLSCR_QUIT_CONFIRM: {
            if (key == BLKEY_UP || key == BLKEY_DOWN || key == BLKEY_LEFT || key == BLKEY_RIGHT) { a->sel ^= 1; play_sfx(a, SFX_MOVE); }
            else if (key == BLKEY_BACK) { play_sfx(a, SFX_MOVE); goto_screen(a, BLSCR_MAINMENU, 5); }
            else if (key == BLKEY_OK) {
                if (a->sel == 1) {
                    save_prof(a);
                    if (a->cb.quitApp) a->cb.quitApp(a->cb.user);
                } else {
                    play_sfx(a, SFX_MOVE);
                    goto_screen(a, BLSCR_MAINMENU, 5);
                }
            }
            return;
        }

        default: break;
    }
}

// ============================================================================
// Screen Renderers
// ============================================================================

static void render_logo(BLApp* a, const char* texName) {
    BLC_DrawRect(a->cv, 0, 0, 480, 320, 0, 0, 0, 255);
    draw_picture(a, texName, 0, 0, 480, 320, true, 0, 0, 0, 0, 255);
}

static void render_story_map_layer(BLApp* a, bool showLabelsAndHints) {
    const BLStorySlot* sl = active_slot_c(a);
    const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
    const bool isPort = (a->cv && a->cv->dispW < a->cv->dispH);

    static const char* const KIconOff[5] = {
        "bl_storymap_story_off", "bl_storymap_versus_off", "bl_storymap_tournament_off",
        "bl_storymap_survival_off", "bl_storymap_timeattack_off"
    };
    static const char* const KIconOn[5] = {
        "bl_storymap_story_on", "bl_storymap_versus_on", "bl_storymap_tournament_on",
        "bl_storymap_survival_on", "bl_storymap_timeattack_on"
    };

    if (isPort) {
        // Exact full-screen Hong Kong Story Map matching 320x240 layout: full-bleed map, crisp 1:1 round event pins,
        // chapter title top-left, Level/XP + square Bruce portrait + underlined event title bottom-right!
        draw_picture(a, "bl_gui_backgrond_map", 0.0f, 0.0f, 480.0f, 320.0f, false, 0, 0, 480, 320, 255);

        for (int pass = 0; pass < 2; ++pass) {
            for (int i = 0; i < ch.evCount; ++i) {
                if (!story_is_event_available(sl, sl->chapter, i)) continue;
                bool isSel = (i == a->storyMapSel);
                if ((pass == 0 && isSel) || (pass == 1 && !isSel)) continue;
                const BLStoryEvent& ev = KStoryEvents[ch.evStart + i];
                int et = ev.type < 5 ? ev.type : 1;
                const char* ico = isSel ? KIconOn[et] : KIconOff[et];
                float dispSz = isSel ? 38.0f : 28.0f;
                float sw = dispSz / a->cv->scaleX;
                float sh = dispSz / a->cv->scaleY;
                float mx = (float)ev.mapX;
                float my = (float)ev.mapY;
                draw_picture(a, ico, mx - sw * 0.5f, my - sh * 0.5f, sw, sh, true, 0, 0, 0, 0, isSel ? 255 : 200);
            }
        }
        if (!showLabelsAndHints) return;

        draw_bllabel_fx(a, 0, 5, 440, 40, tr(a, ch.titleKey), 1, BLTXT_LEFT, 16.0f, true, BLTXT_SHADOW, 255, 255, 255, 255);

        if (a->storyMapSel == ch.evCount) {
            draw_bllabel_fx(a, 16, 272, 362, 36, tr(a, "player_profile"), 1, BLTXT_RIGHT, 12.0f, true, BLTXT_SHADOW, 255, 255, 0, 255);
        } else if (a->storyMapSel >= 0 && a->storyMapSel < ch.evCount) {
            const BLStoryEvent& curEv = KStoryEvents[ch.evStart + a->storyMapSel];
            draw_bllabel_fx(a, 16, 272, 362, 36, tr(a, curEv.titleKey), 1, BLTXT_RIGHT, 12.0f, true, BLTXT_SHADOW, 255, 255, 0, 255);
        }

        // Level & XP directly above square Bruce Face profile button bottom-right (exact storymap.ui layout!)
        char lbuf[32], ebuf[32];
        fmt_d(lbuf, (int)sizeof(lbuf), tr(a, "level_x"), (int)sl->level);
        put_s(put_i(ebuf, sl->exp), " XP");
        draw_label(a, 344, 218, 130, 18, lbuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
        draw_label(a, 344, 236, 130, 18, ebuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
        draw_picture(a, "bl_brucelee_kimono_icon", 386, 260, 84, 42, true, 0, 0, 70, 70, 255);
        if (a->storyMapSel == ch.evCount) {
            draw_border_rect(a, 384, 259, 88, 44, 255, 255, 0, 255);
        } else {
            draw_border_rect(a, 386, 260, 84, 42, 255, 255, 0, 140);
        }
        draw_back_hint(a);
        return;
    }

    // Authentic Hong Kong map background: bl_gui_backgrond_map (CStoryModeMap @ 0x179218)
    draw_picture(a, "bl_gui_backgrond_map", 0, 0, 480, 320, false, 0, 0, 480, 320, 255);

    // Draw unselected available events first, then selected event on top
    for (int pass = 0; pass < 2; ++pass) {
        for (int i = 0; i < ch.evCount; ++i) {
            if (!story_is_event_available(sl, sl->chapter, i)) continue;
            bool isSel = (i == a->storyMapSel);
            if ((pass == 0 && isSel) || (pass == 1 && !isSel)) continue;
            const BLStoryEvent& ev = KStoryEvents[ch.evStart + i];
            int et = ev.type < 5 ? ev.type : 1;
            const char* ico = isSel ? KIconOn[et] : KIconOff[et];
            float sz = isSel ? 64.0f : 48.0f; // 1.0x vs 0.75x (CStoryModeMap::Render)
            int alpha = isSel ? 255 : 192;
            draw_picture(a, ico, (float)ev.mapX - sz * 0.5f, (float)ev.mapY - sz * 0.5f, sz, sz, false, 0, 0, 0, 0, alpha);
        }
    }

    if (!showLabelsAndHints) return;

    draw_bllabel_fx(a, 0, 5, 440, 40, tr(a, ch.titleKey), 1, BLTXT_LEFT, 36.0f, true, BLTXT_SHADOW, 255, 255, 255, 255);

    // Bottom-right selected event title (or Player Profile if Bruce portrait focused)
    if (a->storyMapSel == ch.evCount) {
        draw_bllabel_fx(a, 60, 272, 332, 40, tr(a, "player_profile"), 1, BLTXT_RIGHT, 12.0f, true, BLTXT_SHADOW, 255, 255, 0, 255);
    } else if (a->storyMapSel >= 0 && a->storyMapSel < ch.evCount) {
        const BLStoryEvent& curEv = KStoryEvents[ch.evStart + a->storyMapSel];
        draw_bllabel_fx(a, 60, 272, 332, 40, tr(a, curEv.titleKey), 1, BLTXT_RIGHT, 12.0f, true, BLTXT_SHADOW, 255, 255, 0, 255);
    }

    // Level & Experience readout + Bruce Face profile button (storymap.ui)
    char lbuf[32], ebuf[32];
    fmt_d(lbuf, (int)sizeof(lbuf), tr(a, "level_x"), (int)sl->level);
    put_s(put_i(ebuf, sl->exp), " XP");
    draw_label(a, 386, 186, 92, 20, lbuf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
    draw_label(a, 386, 206, 92, 20, ebuf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
    draw_picture(a, "bl_brucelee_kimono_icon", 400, 230, 70, 70, false, 0, 0, 70, 70, 255);
    if (a->storyMapSel == ch.evCount) {
        draw_border_rect(a, 398, 228, 74, 74, 255, 255, 0, 255);
    } else {
        draw_border_rect(a, 400, 230, 70, 70, 255, 255, 0, 140);
    }
    draw_back_hint(a);
}

static void draw_ngocsang_dragon_title(BLCanvas* cv) {
    if (!cv || !cv->fb) return;
    const int sw = BL_NGOCSANG_W, sh = BL_NGOCSANG_H;
    const int isPort = (cv->dispW < cv->dispH);
    const int dx0 = isPort ? 6 : 8;
    const int dy0 = isPort ? 5 : 4;
    const int stride = cv->dispW;
    const BLCRect& cl = cv->clip[cv->depth];

    // Pass 1: crisp 1px dark ink drop shadow at (+1, +1)
    for (int y = 0; y < sh; ++y) {
        int dy = dy0 + y + 1;
        if (dy < cl.y0 || dy >= cl.y1) continue;
        unsigned* drow = cv->fb + dy * stride;
        const unsigned char* srow = KNgocSangAlpha4 + y * (sw >> 1);
        for (int x = 0; x < sw; ++x) {
            unsigned nib = (x & 1) ? (srow[x >> 1] & 0x0Fu) : ((unsigned)srow[x >> 1] >> 4);
            if (!nib) continue;
            int dx = dx0 + x + 1;
            if (dx < cl.x0 || dx >= cl.x1) continue;
            unsigned invA = 256u - (nib * 15u); // crisp dark ink shadow
            unsigned d = drow[dx];
            unsigned rb = (((d & 0x00FF00FFu) * invA) >> 8) & 0x00FF00FFu;
            unsigned g_ = (((d & 0x0000FF00u) * invA) >> 8) & 0x0000FF00u;
            drow[dx] = 0xFF000000u | rb | g_;
        }
    }
    // Pass 2: authentic BRUCE LEE distressed-block white lettering (NO underline)
    for (int y = 0; y < sh; ++y) {
        int dy = dy0 + y;
        if (dy < cl.y0 || dy >= cl.y1) continue;
        unsigned* drow = cv->fb + dy * stride;
        const unsigned char* srow = KNgocSangAlpha4 + y * (sw >> 1);
        for (int x = 0; x < sw; ++x) {
            unsigned nib = (x & 1) ? (srow[x >> 1] & 0x0Fu) : ((unsigned)srow[x >> 1] >> 4);
            if (!nib) continue;
            int dx = dx0 + x;
            if (dx < cl.x0 || dx >= cl.x1) continue;
            if (nib >= 15u) {
                drow[dx] = 0xFFFFFFFFu;
            } else {
                unsigned fa = nib * 17u + (nib >> 3); // 0..256
                unsigned ia = 256u - fa;
                unsigned d = drow[dx];
                unsigned rb = (((0x00FF00FFu * fa) + (d & 0x00FF00FFu) * ia) >> 8) & 0x00FF00FFu;
                unsigned g_ = (((0x0000FF00u * fa) + (d & 0x0000FF00u) * ia) >> 8) & 0x0000FF00u;
                drow[dx] = 0xFF000000u | rb | g_;
            }
        }
    }
}

void BLApp_Render(BLApp* a) {
    if (!a || !a->cv || !a->tex) return;
    BLCanvas* cv = a->cv;

    switch (a->screen) {
        case BLSCR_LOGO_DLE:  render_logo(a, "dle"); return;
        case BLSCR_LOGO_IG:   render_logo(a, "indiagames"); return;
        case BLSCR_LOGO_BLF:  render_logo(a, "brucelee-foundation_logo"); return;
        case BLSCR_LOGO_UNIV: render_logo(a, "universal"); return;

        case BLSCR_TITLE: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 88);
            int blink = ((a->nowMs / 450u) & 1u) ? 255 : 140;
            if (cv->dispW < cv->dispH) {
                draw_picture(a, "bl_gui_logo_big", 16, 46, 448, 176, true, 0, 65, 341, 191, 255);
                draw_label(a, 16, 252, 448, 40, tr(a, "touch_screen"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, blink);
            } else {
                draw_picture(a, "bl_gui_logo_big", 0, 12, 480, 244, true, 0, 65, 341, 191, 255);
                draw_label(a, 0, 270, 480, 40, tr(a, "touch_screen"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, blink);
            }
            return;
        }

        case BLSCR_MAINMENU: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const char* opts[6] = { tr(a,"play"), tr(a,"player_profile"), tr(a,"settings"), tr(a,"credits"), tr(a,"about"), tr(a,"quit") };
            if (cv->dispW < cv->dispH) {
                // Exact 320x240 visual composition on 240x320: NGOC SANG top-left, Dragon logo bottom-left,
                // right-aligned menu with underlines flush to right screen edge over the iconic black ink brushstroke!
                draw_ngocsang_dragon_title(cv);
                draw_picture(a, "bl_gui_logo_little", 10, 226, 304, 86, true, 0, 0, 0, 0, 255);
                draw_blmenu(a, 16, 46, 464, 178, opts, 6, a->sel, 2, 20.0f, true, true);
            } else {
                // Replace MAIN MENU title with authentic BRUCE LEE distressed-block "NGỌC SANG" (no underline)
                draw_ngocsang_dragon_title(cv);
                float lx = 25, ly = 180, lw = 256, lh = 128;
                ui_widget_rect(a, "mainmenu", "logo", &lx, &ly, &lw, &lh);
                draw_picture(a, "bl_gui_logo_little", lx, ly, lw, lh, true, 0, 0, 0, 0, 255);

                float mx = 130, my = 50, mw = 350, mh = 220;
                ui_widget_rect(a, "mainmenu", "menu", &mx, &my, &mw, &mh);
                draw_blmenu(a, mx, my, mw, mh, opts, 6, a->sel, 2, 24.0f, true, true);
            }
            return;
        }

        case BLSCR_PLAYMENU: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const char* opts[6] = { tr(a,"story_mode"), tr(a,"arcade"), tr(a,"time_attack"), tr(a,"versus"), tr(a,"survival"), tr(a,"practice_style") };
            if (cv->dispW < cv->dispH) {
                draw_bllabel(a, 0, 5, 380, 40, tr(a, "play_menu"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                draw_blmenu(a, 16, 52, 464, 224, opts, 6, a->sel, 2, 20.0f, true, true);
            } else {
                float tx = 0, ty = 5, tw = 200, th = 40;
                ui_widget_rect(a, "playmenu", "title", &tx, &ty, &tw, &th);
                draw_bllabel(a, tx, ty, tw, th, tr(a, "play_menu"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);

                float mx = 80, my = 50, mw = 400, mh = 250;
                ui_widget_rect(a, "playmenu", "playmenu", &mx, &my, &mw, &mh);
                draw_blmenu(a, mx, my, mw, mh, opts, 6, a->sel, 2, 24.0f, true, true);
            }
            draw_back_hint(a);
            return;
        }

        // ---- Authentic Story Mode Screens ----
        case BLSCR_STORY_CONTINUE: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const char* opts[2] = { tr(a, "new_story"), tr(a, "continue_story") };
            if (cv->dispW < cv->dispH) {
                draw_bllabel(a, 0, 5, 380, 40, tr(a, "story_mode"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                draw_blmenu(a, 16, 110, 464, 130, opts, 2, a->sel, 2, 24.0f, true, true);
            } else {
                draw_bllabel(a, 0, 5, 260, 40, tr(a, "story_mode"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                draw_blmenu(a, 80, 110, 400, 140, opts, 2, a->sel, 2, 48.0f, true, true);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_STORY_NEW_SELECT: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const bool isP = (cv->dispW < cv->dispH);
            draw_picture(a, "bl_textbox_tga7", 0, 30, 480, 290, false, 0, 0, 480, 290, 215);
            draw_bllabel(a, 0, 4, isP ? 360.0f : 240.0f, 36, tr(a, "new_story"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            draw_bllabel(a, 16, 36, 456, 24, tr(a, "select_save_slot"), 0, BLTXT_RIGHT, isP ? 14.0f : 30.0f, true,
                         255, 255, a->storyNewFocus == 0 ? 0 : 255, 255);
            draw_story_slots(a, isP ? 12.0f : 36.0f, 66.0f, isP ? 456.0f : 408.0f, 112.0f, a->storySlotCursor, a->storyNewFocus == 0);

            draw_bllabel(a, 16, 184, 456, 24, tr(a, "difficulty_level"), 0, BLTXT_RIGHT, isP ? 14.0f : 30.0f, true,
                         255, 255, a->storyNewFocus == 1 ? 0 : 255, 255);
            static const char* const KDiffK[3] = { "easy", "medium", "hard" };
            for (int i = 0; i < 3; ++i) {
                float bx = isP ? (12.0f + (float)i * 154.0f) : (36.0f + (float)i * 138.0f);
                float bw = isP ? 148.0f : 132.0f;
                bool isSel = (i == a->prof.newStoryDiff);
                draw_picture(a, isSel ? "bl_gui_dificultbutton_on" : "bl_gui_dificultbutton_off",
                             bx, 212.0f, bw, 36.0f, false, 0, 0, 0, 0, a->storyNewFocus == 1 ? 255 : 170);
                if (isSel && a->storyNewFocus == 1) draw_border_rect(a, bx, 212.0f, bw, 36.0f, 255, 255, 0, 255);
                draw_label(a, bx, 214.0f, bw, 32.0f, tr(a, KDiffK[i]), 0, BLTXT_CENTER, 1, BLTXT_NONE, true, 15, 15, 15, 255);
            }
            const char* fightOpt[1] = { tr(a, "fighti") };
            draw_blmenu(a, isP ? 120.0f : 210.0f, isP ? 258.0f : 266.0f, isP ? 360.0f : 270.0f, 46.0f, fightOpt, 1, 0, 2, 24.0f, true, a->storyNewFocus == 2);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STORY_LOAD_SELECT: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const bool isP = (cv->dispW < cv->dispH);
            draw_picture(a, "bl_textbox_tga7", 0, 30, 480, 290, false, 0, 0, 480, 290, 215);
            draw_bllabel(a, 0, 4, isP ? 380.0f : 280.0f, 36, tr(a, "continue_story"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            draw_bllabel(a, 16, 62, 456, 24, tr(a, "select_load_slot"), 0, BLTXT_RIGHT, isP ? 14.0f : 30.0f, true, 255, 255, 0, 255);
            draw_story_slots(a, isP ? 12.0f : 36.0f, 96.0f, isP ? 456.0f : 408.0f, 126.0f, a->storySlotCursor, true);
            const char* fightOpt[1] = { tr(a, "fighti") };
            draw_blmenu(a, isP ? 120.0f : 210.0f, isP ? 254.0f : 262.0f, isP ? 360.0f : 270.0f, 46.0f, fightOpt, 1, 0, 2, 24.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STORY_SLOT_EMPTY: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 200);
            const bool isP = (cv->dispW < cv->dispH);
            draw_label(a, isP ? 24.0f : 40.0f, 96, isP ? 432.0f : 400.0f, 64, tr(a, "slot_is_empty"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 198, isP ? 400.0f : 350.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        case BLSCR_STORY_OVERWRITE: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 200);
            const bool isP = (cv->dispW < cv->dispH);
            draw_label(a, isP ? 24.0f : 36.0f, 82, isP ? 432.0f : 408.0f, 78, tr(a, "overwrite_slot"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            const char* opts[2] = { tr(a, "no"), tr(a, "yes") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 178, isP ? 400.0f : 350.0f, 96, opts, 2, a->sel, 2, isP ? 110.0f : 140.0f, true, true);
            return;
        }

        case BLSCR_STORY_MAP: {
            render_story_map_layer(a, true);
            return;
        }

        case BLSCR_STORY_EVENT_DETAILS: {
            render_story_map_layer(a, false);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 120);
            const BLStorySlot* sl = active_slot_c(a);
            const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
            int ei = (sl->curEvent >= 0 && sl->curEvent < ch.evCount) ? sl->curEvent : 0;
            const BLStoryEvent& ev = KStoryEvents[ch.evStart + ei];
            int scnIdx = 2, oppIdx = 4;
            story_event_preview_info(ev, &scnIdx, &oppIdx);

            // Exact 5 event details cards (story/versus/arcade/survival/timeattack eventdetails.ui)
            const bool isP = (cv->dispW < cv->dispH);
            float boxX = isP ? 24.0f : 80.0f;
            float boxW = isP ? 432.0f : 320.0f;
            float boxY = (ev.type == 3) ? 60.0f : 20.0f;
            float boxH = (ev.type == 3) ? 160.0f : 230.0f;
            BLC_DrawRect(cv, boxX, boxY, boxW, boxH, 0, 0, 0, 205);
            draw_border_rect(a, boxX, boxY, boxW, boxH, 255, 255, 255, 230);

            if (ev.type == 0) {
                draw_label(a, boxX + 16, 28, boxW - 32, 52, tr(a, ev.titleKey), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                draw_label(a, boxX + 10, 86, boxW - 20, 22, tr(a, KSceneMeta[scnIdx].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                if (isP) {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 108, 118, 264, 92, true, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 108, 118, 264, 92, 255, 255, 0, 255);
                } else {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 157, 114, 165, 114, false, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 157, 114, 165, 114, 255, 255, 0, 255);
                }
            } else if (ev.type == 1) {
                draw_label(a, boxX + 16, 34, boxW - 32, 26, tr(a, "versus"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                draw_label(a, boxX + 10, 74, boxW - 20, 26, tr(a, "been_challenged"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                draw_label(a, boxX + 10, 108, boxW - 20, 26, tr(a, KCharMeta[oppIdx].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                if (isP) {
                    draw_picture(a, KCharMeta[oppIdx].iconTex, 150, 146, 180, 70, true, 0, 0, 91, 70, 255);
                    draw_border_rect(a, 150, 146, 180, 70, 255, 255, 0, 255);
                } else {
                    draw_picture(a, KCharMeta[oppIdx].iconTex, 194, 148, 91, 70, false, 0, 0, 91, 70, 255);
                    draw_border_rect(a, 194, 148, 91, 70, 255, 255, 0, 255);
                }
            } else if (ev.type == 2) {
                draw_label(a, boxX + 16, 26, boxW - 32, 24, tr(a, "tournament"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                draw_label(a, boxX + 10, 56, boxW - 20, 22, tr(a, "new_tournament"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                draw_label(a, boxX + 10, 82, boxW - 20, 24, tr(a, KSceneMeta[scnIdx].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                if (isP) {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 108, 118, 264, 92, true, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 108, 118, 264, 92, 255, 255, 0, 255);
                } else {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 157, 114, 165, 114, false, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 157, 114, 165, 114, 255, 255, 0, 255);
                }
            } else if (ev.type == 3) {
                draw_label(a, boxX + 16, 74, boxW - 32, 26, tr(a, "survival"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                draw_label(a, boxX + 18, 118, boxW - 36, 74, tr(a, "surrounded_enemies"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            } else {
                draw_label(a, boxX + 16, 26, boxW - 32, 24, tr(a, "time_attack"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                draw_label(a, boxX + 10, 52, boxW - 20, 34, tr(a, "new_time_attack"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                draw_label(a, boxX + 10, 88, boxW - 20, 24, tr(a, KSceneMeta[scnIdx].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                if (isP) {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 108, 118, 264, 92, true, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 108, 118, 264, 92, 255, 255, 0, 255);
                } else {
                    draw_picture(a, KSceneMeta[scnIdx].iconTex, 157, 116, 165, 114, false, 0, 0, 165, 114, 255);
                    draw_border_rect(a, 157, 116, 165, 114, 255, 255, 0, 255);
                }
            }

            // FIGHT! button
            float fx = isP ? 140.0f : 170.0f, fw = isP ? 200.0f : 140.0f;
            BLC_DrawRect(cv, fx, 260, fw, 38, 20, 20, 20, 225);
            draw_border_rect(a, fx, 260, fw, 38, 255, 255, 0, 255);
            draw_label(a, fx, 262, fw, 34, tr(a, "fighti"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STORY_PROFILE: {
            const bool isP = (cv->dispW < cv->dispH);
            draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 95);
            draw_bllabel(a, 0, 5, isP ? 380.0f : 300.0f, 40, tr(a, "player_profile"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* opts[5] = {
                tr(a, "style_editor"), tr(a, "achievements"), tr(a, "statistics"), tr(a, "art"), tr(a, "fighters")
            };
            draw_blmenu(a, isP ? 16.0f : 80.0f, isP ? 54.0f : 62.0f, isP ? 464.0f : 400.0f, 220, opts, 5, a->sel, 2, isP ? 20.0f : 28.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STORY_PICTURE: {
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 255);
            const BLStorySlot* sl = active_slot_c(a);
            const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
            const BLStoryEvent& ev = KStoryEvents[ch.evStart + (sl->curEvent >= 0 ? sl->curEvent : 0)];
            const BLStorySub& sub = KStorySubs[ev.subStart + sl->curSub];
            const bool isP = (cv->dispW < cv->dispH);

            unsigned el = a->nowMs - a->screenT0;
            float t = (el >= 750u) ? 1.0f : ((float)el / 750.0f);
            int lStart = sub.timeSec;
            int lCnt = sub.hpParam;
            // Full-screen layered comic rendering on both 320x240 and 240x320 (zero black bars, zero box frame,
            // preserving exact 320x240 natural aspect per layer so characters stand tall behind the bottom dialogue strip!)
            if (lStart >= 0 && lCnt > 0 && lStart + lCnt <= BL_STORY_NLAYERS) {
                for (int i = 0; i < lCnt; ++i) {
                    const BLStoryLayer& ly = KStoryLayers[lStart + i];
                    if (!ly.pic || !ly.pic[0]) continue;
                    float lx  = ((1.0f - t) * (float)ly.x0 + t * (float)ly.x1) * 0.001f;
                    float lyy = ((1.0f - t) * (float)ly.y0 + t * (float)ly.y1) * 0.001f;
                    float lsc = ((1.0f - t) * (float)ly.s0 + t * (float)ly.s1) * 0.001f;
                    int la = (int)((1.0f - t) * (float)ly.a0 + t * (float)ly.a1 + 0.5f);
                    int lc = (int)((1.0f - t) * (float)ly.c0 + t * (float)ly.c1 + 0.5f);
                    if (la <= 0) continue;
                    if (la > 255) la = 255;
                    if (lc < 0) lc = 0; else if (lc > 255) lc = 255;
                    float dw, dh, px, py;
                    if (isP) {
                        if (ly.slot == 0) {
                            // Full-height 320px painted scene background keeping natural ~1.78:1 proportion (zero stretch, zero bars!)
                            dh = 512.0f * lsc * 0.64f;
                            if (dh < 320.0f) dh = 320.0f;
                            dw = dh * 3.555f; // dw*0.5 == dh*1.778 matching 320x240's 1024*0.667 / (512*0.75)
                            px = lx * 480.0f - dw * 0.5f;
                            py = lyy * 320.0f - dh * 0.5f;
                            if (px > 0.0f) px = 0.0f;
                            if (px + dw < 480.0f) px = 480.0f - dw;
                            if (py > 0.0f) py = 0.0f;
                            if (py + dh < 320.0f) py = 320.0f - dh;
                        } else {
                            // Large undistorted character cutout (~0.90 aspect matching 320x240's 0.889) anchored behind dialogue bar
                            dh = 230.0f * lsc;
                            dw = 414.0f * lsc; // dispW = 207*lsc, dispH = 230*lsc
                            px = lx * 480.0f - dw * 0.5f;
                            py = lyy * 320.0f - dh * 0.5f;
                        }
                    } else if (ly.slot == 0) {
                        dw = 1024.0f * lsc * 0.7f;
                        dh =  512.0f * lsc * 0.7f;
                        px = lx * 480.0f - 512.0f * lsc * 0.7f;
                        py = lyy * 320.0f - 256.0f * lsc * 0.7f;
                    } else {
                        dw = 512.0f * lsc * 0.6f;
                        dh = 512.0f * lsc * 0.6f;
                        px = lx * 480.0f - 256.0f * lsc * 0.6f;
                        py = lyy * 320.0f - 256.0f * lsc * 0.6f;
                    }
                    BLGuiImg img;
                    if (BLGT_Get(a->tex, ly.pic, &img)) {
                        BLC_DrawSprite(cv, &img, px, py, dw, dh, 0, 0, img.w, img.h, lc, lc, lc, la, true);
                    }
                }
            }
            draw_picture(a, "bl_vignetteeffect", 0, 0, 480, 320, false, 0, 0, 480, 320, 255);
            if (isP) {
                BLC_DrawRect(cv, 0, 230, 480, 90, 0, 0, 0, 125);
                draw_picture(a, "bl_textbox_tga7", 0, 230, 480, 90, false, 0, 0, 480, 90, 185);
                draw_paged_textbox(a, 18, 240, 444, 72, tr(a, sub.textKey), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   a->pageIdx, 255, 255, 255, 255);
            } else {
                draw_picture(a, "bl_textbox_tga7", 0, 230, 480, 90, false, 0, 0, 480, 90, 238);
                draw_paged_textbox(a, 20, 246, 440, 62, tr(a, sub.textKey), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   a->pageIdx, 255, 255, 255, 255);
            }
            return;
        }

        case BLSCR_STORY_SUMMARY: {
            // Exact eventsummary.ui layout (semi-transparent over live 0.5x 3D BM_REPLAY when active)
            if (!a->hasLive3dBg) BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, a->hasLive3dBg ? 120 : 155);
            const bool isP = (cv->dispW < cv->dispH);
            const BLStorySlot* sl = active_slot_c(a);
            const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
            int ei = (sl->curEvent >= 0 && sl->curEvent < ch.evCount) ? sl->curEvent : 0;
            const BLStoryEvent& ev = KStoryEvents[ch.evStart + ei];
            char hdr[96], num[64];
            fmt_s(hdr, (int)sizeof(hdr), tr(a, "event_completed"), tr(a, ev.titleKey));
            draw_bllabel(a, 0, 42, 480, 34, hdr, isP ? 0 : 1, BLTXT_LEFT, isP ? 14.0f : 48.0f, true, 255, 255, 0, 255);

            draw_label(a, isP ? 14.0f : 40.0f, 114, isP ? 286.0f : 240.0f, 24, tr(a, "event_score"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            put_i(num, sl->eventAccScore);
            draw_label(a, isP ? 314.0f : 300.0f, 114, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);

            draw_label(a, isP ? 14.0f : 40.0f, 142, isP ? 286.0f : 240.0f, 24, tr(a, "completion_bonus"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            put_i(num, a->lastCompletionBonus);
            draw_label(a, isP ? 314.0f : 300.0f, 142, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);

            fmt_d(hdr, (int)sizeof(hdr), tr(a, "final_experience"), sl->eventAccScore + a->lastCompletionBonus);
            draw_bllabel(a, 0, 196, 480, 34, hdr, isP ? 0 : 1, BLTXT_LEFT, isP ? 14.0f : 72.0f, true, 255, 255, 0, 255);

            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 80.0f, 256, isP ? 400.0f : 400.0f, 48, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        case BLSCR_LEVEL_UP: {
            // Exact levelup.ui layout
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 70, 480, 170, 0, 0, 0, 215);
            BLC_DrawRect(cv, 0, 70, 480, 2, 255, 255, 0, 255);
            BLC_DrawRect(cv, 0, 240, 480, 2, 255, 255, 0, 255);
            draw_label(a, 24, 82, 432, 32, tr(a, "you_reached_level"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            char lb[32]; fmt_d(lb, (int)sizeof(lb), tr(a, "level_x"), (int)active_slot_c(a)->level);
            draw_label(a, 24, 134, 432, 64, lb, 2, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 258, isP ? 400.0f : 350.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        // ---- Practice & Style + Style Editor ----
        case BLSCR_TRAINING_ROOT: {
            const bool isP = (cv->dispW < cv->dispH);
            draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 80);
            draw_bllabel(a, 0, 5, isP ? 420.0f : 340.0f, 40, tr(a, "practice_style"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* opts[2] = { tr(a, "training"), tr(a, "style_editor") };
            draw_blmenu(a, isP ? 16.0f : 80.0f, isP ? 108.0f : 114.0f, isP ? 464.0f : 400.0f, 132, opts, 2, a->sel, 2, isP ? 22.0f : 48.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_TRAINING_MENU: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 400.0f : 340.0f, 40, tr(a, "training"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* opts[BL_NUM_TRAININGS];
            for (int i = 0; i < BL_NUM_TRAININGS; ++i) opts[i] = tr(a, KTrainLessons[i].titleKey);
            draw_blmenu(a, isP ? 16.0f : 80.0f, 46, isP ? 464.0f : 400.0f, isP ? 232.0f : 252.0f, opts, BL_NUM_TRAININGS, a->sel, 1, isP ? 20.0f : 24.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_TRAINING_INTRO: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 170);
            const BLTrainLesson& l = KTrainLessons[a->trainLesson % BL_NUM_TRAININGS];
            draw_bllabel(a, 0, 5, isP ? 440.0f : 360.0f, 40, tr(a, l.titleKey), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 0, 255);
            draw_picture(a, "bl_textbox_tga7", 0, 50, 480, 198, false, 0, 0, 0, 0, 230);
            draw_paged_textbox(a, 24, 62, 432, 174, tr(a, l.explKey), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false,
                               a->pageIdx, 255, 255, 255, 255);
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 140.0f, 256, isP ? 400.0f : 340.0f, 48, cont, 1, 0, 2, 24.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STYLE_EDITOR: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) {
                draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
                BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 90);
            } else {
                BLC_DrawRect(cv, isP ? 0.0f : 200.0f, isP ? 46.0f : 0.0f, isP ? 480.0f : 280.0f, isP ? 228.0f : 320.0f, 0, 0, 0, 88);
            }
            draw_bllabel(a, 0, 5, isP ? 380.0f : 320.0f, 40, tr(a, "style_editor"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            if (a->fromStoryProfile) {
                const char* opts[5] = {
                    tr(a, "special_moves"), tr(a, "grabs"), tr(a, "end_moves"), tr(a, "reset_style"), tr(a, "help_btn")
                };
                draw_blmenu(a, isP ? 16.0f : 180.0f, 56, isP ? 464.0f : 300.0f, 215, opts, 5, a->sel, 2, 20.0f, true, true);
            } else {
                const char* opts[6] = {
                    tr(a, "special_moves"), tr(a, "grabs"), tr(a, "end_moves"), tr(a, "reset_style"), tr(a, "try_style"), tr(a, "help_btn")
                };
                draw_blmenu(a, isP ? 16.0f : 180.0f, 50, isP ? 464.0f : 300.0f, 228, opts, 6, a->sel, 1, 20.0f, true, true);
            }
            if (isP) draw_picture(a, "bl_gui_helpbutton", 416, 286, 60, 30, true, 8, 8, 48, 48, 220);
            else     draw_picture(a, "bl_gui_helpbutton", 428, 270, 48, 48, false, 8, 8, 48, 48, 220);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STYLE_HELP: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
            if (isP) {
                BLC_DrawRect(cv, 20, 48, 440, 216, 0, 0, 0, 215);
                draw_border_rect(a, 20, 48, 440, 216, 255, 255, 255, 235);
                draw_paged_textbox(a, 38, 62, 404, 186, tr(a, "style_editor_help"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   a->pageIdx, 255, 255, 255, 255);
            } else {
                BLC_DrawRect(cv, 40, 64, 400, 184, 0, 0, 0, 215);
                draw_border_rect(a, 40, 64, 400, 184, 255, 255, 255, 235);
                draw_paged_textbox(a, 70, 84, 340, 140, tr(a, "style_editor_help"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   a->pageIdx, 255, 255, 255, 255);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_STYLE_SUBCAT: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) {
                draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
                BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 110);
            } else {
                BLC_DrawRect(cv, isP ? 0.0f : 200.0f, isP ? 56.0f : 0.0f, isP ? 480.0f : 280.0f, isP ? 204.0f : 320.0f, 0, 0, 0, 90);
            }
            draw_bllabel(a, 0, 5, isP ? 400.0f : 340.0f, 40, tr(a, a->styleCat == 0 ? "special_moves" : "grabs"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            if (a->styleCat == 0) {
                const char* opts[4] = { tr(a,"high_punch"), tr(a,"low_punch"), tr(a,"high_kick"), tr(a,"low_kick") };
                draw_blmenu(a, isP ? 16.0f : 180.0f, 74, isP ? 464.0f : 300.0f, 180, opts, 4, a->sel, 2, 20.0f, true, true);
            } else {
                const char* opts[2] = { tr(a,"grab_a"), tr(a,"grab_b") };
                draw_blmenu(a, isP ? 16.0f : 180.0f, 106, isP ? 464.0f : 300.0f, 120, opts, 2, a->sel, 2, 20.0f, true, true);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_STYLE_PICK: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) {
                draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
                BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 125);
            }
            int base = KStyleSlotStart[a->styleSlot];
            int cnt  = KStyleSlotCount[a->styleSlot];
            const BLStyleMove& mv = KStyleMoves[base + a->sel];
            int unlocked = BLApp_IsStyleMoveUnlocked(a, base + a->sel);
            int equipped = (a->prof.stylePick[a->styleSlot] == a->sel);

            draw_bllabel(a, 0, 5, isP ? 440.0f : 360.0f, 40, tr(a, KStyleSlotTitle[a->styleSlot]), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            if (a->stylePreviewFull) {
                BLC_DrawRect(cv, isP ? 76.0f : 198.0f, 286, isP ? 390.0f : 272.0f, 28, 0, 0, 0, 165);
                draw_label(a, isP ? 80.0f : 202.0f, 288, isP ? 382.0f : 264.0f, 24, unlocked ? tr(a, mv.nameKey) : "???", 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                draw_back_hint(a);
                return;
            }
            const char* icons[12];
            unsigned char unlMask[12];
            for (int i = 0; i < cnt && i < 12; ++i) {
                icons[i] = KCharMeta[KStyleMoves[base + i].fighterIdx].iconTex;
                unlMask[i] = (unsigned char)(BLApp_IsStyleMoveUnlocked(a, base + i) ? 1 : 0);
            }
            if (isP) {
                if (!a->hasLive3dBg) {
                    draw_picture(a, KCharMeta[mv.fighterIdx].vsLeftTex, 80, 32, 320, 110, true, 0, 0, 0, 0, unlocked ? 245 : 90);
                }
                BLC_DrawRect(cv, 14, 142, 452, 66, 0, 0, 0, 175);
                draw_border_rect(a, 14, 142, 452, 66, 255, 255, 255, 130);
                draw_label(a, 20, 145, 440, 22, unlocked ? tr(a, mv.nameKey) : "???", 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           unlocked ? 255 : 170, unlocked ? 255 : 170, equipped ? 0 : 255, 255);
                if (unlocked && (mv.seqIcons[0] || mv.chiBars > 0)) {
                    BLApp_DrawKeySeq(cv, &a->prof, mv.seqIcons, 0, mv.chiBars, 0, 20, 168, 440, 22, BLTXT_CENTER);
                }
                if (equipped) {
                    draw_label(a, 20, 190, 440, 16, tr(a, "equipped"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 120, 255, 120, 255);
                } else if (!unlocked) {
                    draw_label(a, 20, 190, 440, 16, tr(a, "locked_item"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 100, 100, 255);
                } else if (a->hasLive3dBg) {
                    const char* hideHint = (a->prof.language == BLLANG_VI)
                        ? "L\xC3\x8AN/XU\xE1\xBB\x90NG: \xE1\xBA\xA8N GIAO DI\xE1\xBB\x86N"
                        : (a->prof.language == BLLANG_ID ? "ATAS/BWH: SEMBUNYIKAN" : "UP/DN: HIDE UI");
                    draw_label(a, 20, 190, 440, 16, hideHint, 0, BLTXT_CENTER, 1, BLTXT_NONE, false, 200, 225, 255, 205);
                }
                draw_picture(a, "bl_textbox_tga7", 0, 210, 480, 110, false, 0, 0, 480, 134, 210);
                draw_dock(a, 14, 216, 452, 62, icons, unlMask, "bl_fighterlocked_icon", cnt, a->sel, 118.0f, 52.0f, 10.0f, 91, 70);
                draw_back_hint(a);
                return;
            }
            if (!a->hasLive3dBg) {
                draw_picture(a, KCharMeta[mv.fighterIdx].vsLeftTex, 18, 22, 196, 162, true, 0, 0, 0, 0, unlocked ? 245 : 90);
                draw_picture(a, "bl_textbox_tga7", 0, 140, 480, 180, false, 0, 0, 480, 180, 230);
            } else {
                // Keep left half open for live 3D Bruce Lee performing the move!
                BLC_DrawRect(cv, 212, 40, 262, 130, 0, 0, 0, 145);
                draw_border_rect(a, 212, 40, 262, 130, 255, 255, 255, 115);
                draw_picture(a, "bl_textbox_tga7", 0, 186, 480, 134, false, 0, 0, 480, 134, 205);
            }

            // Right-upper move name + DYNAMIC remapped keycaps + Chi cost (styleselectfighter.ui + InputSequenceString)
            draw_label(a, 216, 46, 254, 34, unlocked ? tr(a, mv.nameKey) : "???", 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                       unlocked ? 255 : 170, unlocked ? 255 : 170, equipped ? 0 : 255, 255);
            if (unlocked && (mv.seqIcons[0] || mv.chiBars > 0)) {
                BLApp_DrawKeySeq(cv, &a->prof, mv.seqIcons, 0, mv.chiBars, 0, 218, 84, 250, 32, BLTXT_CENTER);
            }
            if (equipped) {
                draw_label(a, 216, 122, 254, 22, tr(a, "equipped"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 120, 255, 120, 255);
            } else if (!unlocked) {
                draw_label(a, 216, 122, 254, 22, tr(a, "locked_item"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 100, 100, 255);
            }
            if (a->hasLive3dBg) {
                const char* hideHint = (a->prof.language == BLLANG_VI)
                    ? "L\xC3\x8AN/XU\xE1\xBB\x90NG: \xE1\xBA\xA8N GIAO DI\xE1\xBB\x86N"
                    : (a->prof.language == BLLANG_ID ? "ATAS/BWH: SEMBUNYIKAN" : "UP/DN: HIDE UI");
                draw_label(a, 216, 146, 254, 18, hideHint, 0, BLTXT_CENTER, 1, BLTXT_NONE, false, 200, 225, 255, 205);
            }

            draw_dock(a, 24, 194, 432, 82, icons, unlMask, "bl_fighterlocked_icon", cnt, a->sel, 84.0f, 64.0f, 8.0f, 91, 70);
            draw_back_hint(a);
            return;
        }

        case BLSCR_CONFIRM_RESET_STYLE: {
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 200);
            draw_label(a, isP ? 24.0f : 30.0f, 74, isP ? 432.0f : 420.0f, 76, tr(a, "reset_style_confirm"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            const char* opts[2] = { tr(a, "no"), tr(a, "yes") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 180, isP ? 400.0f : 350.0f, 100, opts, 2, a->sel, 2, isP ? 110.0f : 140.0f, true, true);
            return;
        }

        // ---- Mode Config, Fighter/Stage Docks (with Locks), Combat Settings, Fight Preview ----
        case BLSCR_MODE_CONFIG: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            const char* titleKey = "arcade";
            if (a->mode == BLMODE_VERSUS) titleKey = "versus";
            else if (a->mode == BLMODE_SURVIVAL) titleKey = "survival";
            else if (a->mode == BLMODE_TIMEATTACK) titleKey = "time_attack";
            else if (a->mode == BLMODE_TRAINING) titleKey = "free_training";
            draw_bllabel(a, 0, 5, isP ? 400.0f : 280.0f, 40, tr(a, titleKey), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);

            if (isP) {
                // Clean open parchment layout matching 320x240: fighter thumbnails above + flush-right menu over the ink stripe
                if (a->mode == BLMODE_VERSUS || a->mode == BLMODE_TRAINING) {
                    draw_picture(a, KCharMeta[a->p1Char].iconTex, 38, 42, 130, 48, true, 0, 0, 91, 70, 255);
                    draw_label(a, 8, 91, 190, 18, tr(a, KCharMeta[a->p1Char].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                    draw_label(a, 204, 54, 72, 24, "VS", 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 210, 60, 255);
                    draw_picture(a, KCharMeta[a->p2Char].iconTex, 312, 42, 130, 48, true, 0, 0, 91, 70, 255);
                    draw_label(a, 282, 91, 190, 18, tr(a, KCharMeta[a->p2Char].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                    const char* opts[5] = {
                        tr(a, "fighti"), tr(a, "select_fighter"), tr(a, "opponent_cpu"),
                        tr(a, "select_scenery"), tr(a, "combat_settings")
                    };
                    draw_blmenu(a, 16, 114, 464, 162, opts, 5, a->sel, 1, 20.0f, true, true);
                } else {
                    draw_picture(a, KCharMeta[a->p1Char].iconTex, 175, 42, 130, 48, true, 0, 0, 91, 70, 255);
                    draw_label(a, 60, 91, 360, 18, tr(a, KCharMeta[a->p1Char].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                    const char* opts[3] = { tr(a, "fighti"), tr(a, "select_fighter"), tr(a, "combat_settings") };
                    draw_blmenu(a, 16, 128, 464, 136, opts, 3, a->sel, 2, 20.0f, true, true);
                }
                draw_back_hint(a);
                return;
            }

            draw_picture(a, KCharMeta[a->p1Char].iconTex, 14, 56, 91, 70, true, 0, 0, 91, 70, 255);
            draw_label(a, 2, 128, 116, 22, tr(a, KCharMeta[a->p1Char].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            if (a->mode == BLMODE_VERSUS || a->mode == BLMODE_TRAINING) {
                draw_picture(a, KCharMeta[a->p2Char].iconTex, 14, 158, 91, 70, true, 0, 0, 91, 70, 255);
                draw_label(a, 2, 230, 116, 22, tr(a, KCharMeta[a->p2Char].trName), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            }

            if (a->mode == BLMODE_VERSUS || a->mode == BLMODE_TRAINING) {
                const char* opts[5] = {
                    tr(a, "fighti"), tr(a, "select_fighter"), tr(a, "opponent_cpu"),
                    tr(a, "select_scenery"), tr(a, "combat_settings")
                };
                draw_blmenu(a, 120, 48, 360, 230, opts, 5, a->sel, 2, 20.0f, true, true);
            } else {
                const char* opts[3] = { tr(a, "fighti"), tr(a, "select_fighter"), tr(a, "combat_settings") };
                draw_blmenu(a, 120, 72, 360, 180, opts, 3, a->sel, 2, 24.0f, true, true);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_SELECT_FIGHTER:
        case BLSCR_SELECT_OPPONENT: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            int cur = a->sel % BL_NUM_CHARS;
            int unl = BLApp_IsFighterUnlocked(a, cur);
            draw_bllabel(a, 0, 5, isP ? 420.0f : 320.0f, 40,
                         a->screen == BLSCR_SELECT_FIGHTER ? tr(a, "select_fighter") : tr(a, "opponent_cpu"),
                         0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* icons[BL_NUM_CHARS];
            unsigned char unlMask[BL_NUM_CHARS];
            for (int i = 0; i < BL_NUM_CHARS; ++i) {
                icons[i] = KCharMeta[i].iconTex;
                unlMask[i] = (unsigned char)(BLApp_IsFighterUnlocked(a, i) ? 1 : 0);
            }
            if (isP) {
                // Large full-torso portrait anchored cleanly behind bottom dock panel (zero floating cut-off waist, matches 320x240!)
                draw_picture(a, KCharMeta[cur].vsLeftTex, 64, 18, 352, 176, true, 0, 0, 0, 0, unl ? 250 : 75);
                draw_picture(a, "bl_textbox_tga7", 0, 160, 480, 160, false, 0, 0, 480, 180, 225);
                draw_label(a, 24, 168, 432, 26, unl ? tr(a, KCharMeta[cur].trName) : tr(a, "locked_item"),
                           1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, unl ? 255 : 100, unl ? 0 : 100, 255);
                draw_dock(a, 12, 200, 456, 74, icons, unlMask, "bl_fighterlocked_icon", BL_NUM_CHARS, cur, 132.0f, 58.0f, 10.0f, 91, 70);
            } else {
                draw_picture(a, KCharMeta[cur].vsLeftTex, 140, 24, 200, 160, true, 0, 0, 0, 0, unl ? 245 : 70);
                draw_picture(a, "bl_textbox_tga7", 0, 140, 480, 180, false, 0, 0, 480, 180, 225);
                draw_label(a, 60, 148, 360, 26, unl ? tr(a, KCharMeta[cur].trName) : tr(a, "locked_item"),
                           1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, unl ? 255 : 100, unl ? 0 : 100, 255);
                draw_dock(a, 24, 184, 432, 82, icons, unlMask, "bl_fighterlocked_icon", BL_NUM_CHARS, cur, 91.0f, 70.0f, 8.0f, 91, 70);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_SELECT_SCENERY: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            int cur = a->sel % BL_NUM_SCENES;
            int unl = BLApp_IsSceneryUnlocked(a, cur);
            draw_bllabel(a, 0, 5, isP ? 420.0f : 320.0f, 40, tr(a, "select_scenery"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* icons[BL_NUM_SCENES];
            unsigned char unlMask[BL_NUM_SCENES];
            for (int i = 0; i < BL_NUM_SCENES; ++i) {
                icons[i] = KSceneMeta[i].iconTex;
                unlMask[i] = (unsigned char)(BLApp_IsSceneryUnlocked(a, i) ? 1 : 0);
            }
            if (isP) {
                draw_picture(a, "bl_textbox_tga7", 0, 62, 480, 258, false, 0, 0, 480, 215, 225);
                draw_label(a, 24, 78, 432, 28, unl ? tr(a, KSceneMeta[cur].trName) : tr(a, "locked_item"),
                           1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, unl ? 255 : 100, unl ? 0 : 100, 255);
                draw_dock(a, 8, 120, 464, 114, icons, unlMask, "bl_scenelocked_icon", BL_NUM_SCENES, cur, 216.0f, 80.0f, 16.0f, 165, 114);
            } else {
                draw_picture(a, "bl_textbox_tga7", 0, 105, 480, 215, false, 0, 0, 480, 215, 225);
                draw_label(a, 60, 118, 360, 26, unl ? tr(a, KSceneMeta[cur].trName) : tr(a, "locked_item"),
                           1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, unl ? 255 : 100, unl ? 0 : 100, 255);
                draw_dock(a, 10, 150, 460, 118, icons, unlMask, "bl_scenelocked_icon", BL_NUM_SCENES, cur, 150.0f, 104.0f, 14.0f, 165, 114);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_COMBAT_SETTINGS: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 420.0f : 320.0f, 40, tr(a, "combat_settings"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            draw_picture(a, "bl_textbox_tga7", 0, isP ? 42.0f : 80.0f, 480, isP ? 278.0f : 240.0f, false, 0, 0, 480, 240, 220);

            static const char* const KRndOff[4] = { "bl_gui_1_off", "bl_gui_3_off", "bl_gui_5_off", "bl_gui_7_off" };
            static const char* const KRndOn[4]  = { "bl_gui_1_on",  "bl_gui_3_on",  "bl_gui_5_on",  "bl_gui_7_on" };
            static const char* const KTimOff[4] = { "bl_gui_30_off", "bl_gui_60_off", "bl_gui_90_off", "bl_gui_inf_off" };
            static const char* const KTimOn[4]  = { "bl_gui_30_on",  "bl_gui_60_on",  "bl_gui_90_on",  "bl_gui_inf_on" };
            const char* diffLbl[3] = { tr(a, "easy"), tr(a, "medium"), tr(a, "hard") };

            if (isP) {
                if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_VERSUS) {
                    int rnd = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeRounds : a->prof.versusRounds;
                    int tm  = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeTime : a->prof.versusTime;
                    int df  = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeDiff : a->prof.versusDiff;
                    draw_bllabel(a, 0, 52, 420, 24, tr(a, "round_number"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, a->sel==0?0:255, 255);
                    for (int i = 0; i < 4; ++i)
                        draw_picture(a, i == rnd ? KRndOn[i] : KRndOff[i], 38.0f + i * 106.0f, 80.0f, 84.0f, 42.0f, true, 0, 0, 0, 0, 255);
                    draw_bllabel(a, 0, 130, 420, 24, tr(a, "round_time"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, a->sel==1?0:255, 255);
                    for (int i = 0; i < 4; ++i)
                        draw_picture(a, i == tm ? KTimOn[i] : KTimOff[i], 38.0f + i * 106.0f, 158.0f, 84.0f, 42.0f, true, 0, 0, 0, 0, 255);
                    draw_bllabel(a, 0, 208, 420, 24, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, a->sel==2?0:255, 255);
                    for (int i = 0; i < 3; ++i) {
                        int s = (i == df);
                        draw_label(a, 12.0f + i * 152.0f, 238.0f, 152.0f, 32.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   255, 255, s ? 0 : 255, s ? 255 : 150);
                    }
                } else if (a->mode == BLMODE_SURVIVAL) {
                    int tm = a->prof.survivalTime, df = a->prof.survivalDiff;
                    draw_bllabel(a, 0, 84, 420, 24, tr(a, "round_time"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, a->sel==0?0:255, 255);
                    for (int i = 0; i < 4; ++i)
                        draw_picture(a, i == tm ? KTimOn[i] : KTimOff[i], 38.0f + i * 106.0f, 114.0f, 84.0f, 42.0f, true, 0, 0, 0, 0, 255);
                    draw_bllabel(a, 0, 174, 420, 24, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, a->sel==1?0:255, 255);
                    for (int i = 0; i < 3; ++i) {
                        int s = (i == df);
                        draw_label(a, 12.0f + i * 152.0f, 206.0f, 152.0f, 32.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   255, 255, s ? 0 : 255, s ? 255 : 150);
                    }
                } else if (a->mode == BLMODE_TIMEATTACK) {
                    int df = a->prof.timeAttackDiff;
                    draw_bllabel(a, 0, 124, 420, 24, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, 0, 255);
                    for (int i = 0; i < 3; ++i) {
                        int s = (i == df);
                        draw_label(a, 12.0f + i * 152.0f, 160.0f, 152.0f, 32.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   255, 255, s ? 0 : 255, s ? 255 : 150);
                    }
                } else if (a->mode == BLMODE_TRAINING) {
                    static const char* const KTrainKeys[4] = { "train_stand", "train_attack", "train_stun", "train_fight" };
                    draw_bllabel(a, 0, 112, 420, 24, tr(a, "opponent_cpu"), 0, BLTXT_LEFT, 14.0f, true, 255, 255, 0, 255);
                    for (int i = 0; i < 4; ++i) {
                        int s = (i == a->trainAiMode);
                        float bx = (i & 1) ? 244.0f : 16.0f;
                        float by = (i < 2) ? 148.0f : 190.0f;
                        draw_label(a, bx, by, 220.0f, 32.0f, tr(a, KTrainKeys[i]), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                                   255, 255, s ? 0 : 255, s ? 255 : 150);
                    }
                }
                draw_back_hint(a);
                return;
            }

            if (a->mode == BLMODE_ARCADE || a->mode == BLMODE_VERSUS) {
                int rnd = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeRounds : a->prof.versusRounds;
                int tm  = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeTime : a->prof.versusTime;
                int df  = (a->mode == BLMODE_ARCADE) ? a->prof.arcadeDiff : a->prof.versusDiff;
                draw_bllabel(a, 0, 108, 190, 26, tr(a, "round_number"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, a->sel==0?0:255, 255);
                for (int i = 0; i < 4; ++i)
                    draw_picture(a, i == rnd ? KRndOn[i] : KRndOff[i], 200.0f + i * 62.0f, 92.0f, 56.0f, 56.0f, true, 0, 0, 0, 0, 255);
                draw_bllabel(a, 0, 166, 190, 26, tr(a, "round_time"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, a->sel==1?0:255, 255);
                for (int i = 0; i < 4; ++i)
                    draw_picture(a, i == tm ? KTimOn[i] : KTimOff[i], 200.0f + i * 62.0f, 150.0f, 56.0f, 56.0f, true, 0, 0, 0, 0, 255);
                draw_bllabel(a, 0, 224, 300, 26, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, a->sel==2?0:255, 255);
                for (int i = 0; i < 3; ++i) {
                    int s = (i == df);
                    draw_label(a, 60.0f + i * 120.0f, 252.0f, 120.0f, 34.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                               255, 255, s ? 0 : 255, s ? 255 : 150);
                }
            } else if (a->mode == BLMODE_SURVIVAL) {
                int tm = a->prof.survivalTime, df = a->prof.survivalDiff;
                draw_bllabel(a, 0, 130, 190, 26, tr(a, "round_time"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, a->sel==0?0:255, 255);
                for (int i = 0; i < 4; ++i)
                    draw_picture(a, i == tm ? KTimOn[i] : KTimOff[i], 200.0f + i * 62.0f, 114.0f, 56.0f, 56.0f, true, 0, 0, 0, 0, 255);
                draw_bllabel(a, 0, 198, 300, 26, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, a->sel==1?0:255, 255);
                for (int i = 0; i < 3; ++i) {
                    int s = (i == df);
                    draw_label(a, 60.0f + i * 120.0f, 232.0f, 120.0f, 34.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                               255, 255, s ? 0 : 255, s ? 255 : 150);
                }
            } else if (a->mode == BLMODE_TIMEATTACK) {
                int df = a->prof.timeAttackDiff;
                draw_bllabel(a, 0, 150, 300, 26, tr(a, "difficulty_level"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 0, 255);
                for (int i = 0; i < 3; ++i) {
                    int s = (i == df);
                    draw_label(a, 60.0f + i * 120.0f, 190.0f, 120.0f, 34.0f, diffLbl[i], 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                               255, 255, s ? 0 : 255, s ? 255 : 150);
                }
            } else if (a->mode == BLMODE_TRAINING) {
                static const char* const KTrainKeys[4] = { "train_stand", "train_attack", "train_stun", "train_fight" };
                draw_bllabel(a, 0, 150, 300, 26, tr(a, "opponent_cpu"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 0, 255);
                for (int i = 0; i < 4; ++i) {
                    int s = (i == a->trainAiMode);
                    draw_label(a, 24.0f + i * 108.0f, 190.0f, 108.0f, 34.0f, tr(a, KTrainKeys[i]), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                               255, 255, s ? 0 : 255, s ? 255 : 150);
                }
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_FIGHT_PREVIEW: {
            float k = 1.0f;
            if (a->vsStage == 0) {
                // Anchor slide clock on first render (after microSD decode) & show portraits entering immediately
                a->vsStage = 1;
                a->vsSlideT0 = a->nowMs;
                k = 0.35f;
            } else if (a->vsStage == 1) {
                unsigned el = a->nowMs - a->vsSlideT0;
                if (el >= 260u) {
                    k = 1.0f;
                    a->vsStage = 2; // at least one complete full-portrait frame rendered!
                } else {
                    float p = (float)el / 260.0f;
                    k = 0.35f + 0.65f * (1.0f - (1.0f - p) * (1.0f - p));
                }
            } else if (a->vsStage == 3) {
                k = 1.0f;
                a->vsStage = 4; // launch match on next Update after this complete frame is presented
            }

            draw_bg_cover(a, "bl_versusscreen_background", 0, 0, 480, 320);
            if (cv->dispW < cv->dispH) {
                // Exact 320x240 VS composition on 240x320: full-width ink splash + large square full-torso fighters anchored
                // behind the dark translucent bottom tip bar (ZERO floating cut-off busts!) + bold names over lower bodies!
                draw_picture(a, "bl_versusscreen_stains_left",  -280.0f + 280.0f * k, 32, 280, 192, false, 0, 0, 0, 0, 255);
                draw_picture(a, "bl_versusscreen_stains_right",  480.0f - 280.0f * k, 32, 280, 192, false, 0, 0, 0, 0, 255);
                draw_picture(a, KCharMeta[a->p1Char].vsLeftTex,  -524.0f + 420.0f * k, 38, 432, 216, true, 0, 0, 0, 0, 255);
                draw_picture(a, KCharMeta[a->p2Char].vsRightTex,  572.0f - 420.0f * k, 38, 432, 216, true, 0, 0, 0, 0, 255);
                draw_picture(a, "bl_versusscreen_vstext", 148, 78, 184, 92, true, 0, 0, 0, 0, (int)(255.0f * k));
                const char* n1 = tr(a, KCharMeta[a->p1Char].trName);
                const char* n2 = tr(a, KCharMeta[a->p2Char].trName);
                int f1 = 2, f2 = 2, tw1 = 0, th1 = 0, tw2 = 0, th2 = 0;
                BLC_MeasureTextCached(cv, 2, n1, 480, 48, BLTXT_LEFT, BLTXT_SHADOW, 0, &tw1, &th1);
                if (tw1 > 224) f1 = 1;
                BLC_MeasureTextCached(cv, 2, n2, 480, 48, BLTXT_LEFT, BLTXT_SHADOW, 0, &tw2, &th2);
                if (tw2 > 224) f2 = 1;
                draw_label(a, -240.0f + 244.0f * k, 184, 232, 46, n1, f1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                draw_label(a,  476.0f - 232.0f * k, 184, 232, 46, n2, f2, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                BLC_DrawRect(cv, 0, 238, 480, 82, 0, 0, 0, 125);
                draw_picture(a, "bl_textbox_tga7", 0, 238, 480, 82, false, 0, 0, 480, 82, 165);
                const char* tip = a->loadingTipKey[0] ? tr(a, a->loadingTipKey) : tr(a, KSceneMeta[a->scenery].trName);
                draw_label(a, 14, 244, 400, 70, tip, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_picture(a, "bl_gui_loading_ying_yang", 418, 282, 52, 26, true, 0, 0, 0, 0, 240);
                return;
            }
            draw_picture(a, "bl_versusscreen_stains_left",  -256.0f + 256.0f * k, 32, 256, 256, false, 0, 0, 0, 0, 255);
            draw_picture(a, "bl_versusscreen_stains_right",  480.0f - 256.0f * k, 32, 256, 256, false, 0, 0, 0, 0, 255);
            draw_picture(a, KCharMeta[a->p1Char].vsLeftTex,  -500.0f + 420.0f * k, 0, 384, 384, true, 0, 0, 0, 0, 255);
            draw_picture(a, KCharMeta[a->p2Char].vsRightTex,  596.0f - 420.0f * k, 0, 384, 384, true, 0, 0, 0, 0, 255);
            draw_picture(a, "bl_versusscreen_vstext", 176, 66, 128, 128, false, 0, 0, 0, 0, (int)(255.0f * k));
            draw_label(a, -256.0f + 256.0f * k, 174, 200, 56, tr(a, KCharMeta[a->p1Char].trName), 2, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            draw_label(a,  480.0f - 200.0f * k, 174, 200, 56, tr(a, KCharMeta[a->p2Char].trName), 2, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
            // loadingtip.ui bottom advice box + stage name
            draw_picture(a, "bl_textbox_tga7", 0, 238, 480, 82, false, 0, 0, 480, 82, 235);
            const char* tip = a->loadingTipKey[0] ? tr(a, a->loadingTipKey) : tr(a, KSceneMeta[a->scenery].trName);
            draw_label(a, 18, 244, 412, 70, tip, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            draw_picture(a, "bl_gui_loading_ying_yang", 436, 272, 36, 36, true, 0, 0, 0, 0, 240);
            return;
        }

        // ---- Pause & Per-Fighter Command List ----
        case BLSCR_PAUSE: {
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, isP ? 185 : 175);
            const char* opts[8]; int actions[8];
            int nOpt = build_pause_menu(a, opts, actions);
            if (isP) {
                draw_bllabel(a, 0, 5, 360, 40, tr(a, "pause"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                draw_blmenu(a, 16, 54, 464, 246, opts, nOpt, a->sel, nOpt > 5 ? 1 : 2, 20.0f, true, true);
            } else {
                draw_bllabel(a, 0, 5, 240, 40, tr(a, "pause"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                draw_blmenu(a, 40, 54, 440, 246, opts, nOpt, a->sel, nOpt > 5 ? 1 : 2, 48.0f, true, true);
            }
            return;
        }

        case BLSCR_COMMAND_LIST: {
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 220);
            draw_bllabel(a, 0, 5, isP ? 460.0f : 240.0f, 36, tr(a, "command_list"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            int p1 = (a->p1Char >= 0 && a->p1Char < BL_NUM_CHARS) ? a->p1Char : 2;
            int vis[48];
            int nVis = build_command_rows(a, vis);
            {
                char hdr[96]; char* o = hdr;
                o = put_s(o, tr(a, KCharMeta[p1].trName));
                o = put_s(o, " (");
                o = put_i(o, a->scrollY + 1);
                o = put_s(o, "-");
                int endRow = a->scrollY + 6; if (endRow > nVis) endRow = nVis;
                o = put_i(o, endRow);
                o = put_s(o, "/");
                o = put_i(o, nVis);
                put_s(o, ")");
                if (isP) draw_label(a, 14, 24, 452, 16, hdr, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                else     draw_label(a, 232, 8, 236, 24, hdr, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            }

            for (int row = 0; row < 6 && a->scrollY + row < nVis; ++row) {
                const BLCmdEntry& ce = KCmdList[vis[a->scrollY + row]];
                float ry = (isP ? 42.0f : 44.0f) + (float)row * 38.0f;
                if (isP) {
                    // Stacked 2-line portrait row: full-width move title + note on top, full-width keycap sequence below!
                    draw_label(a, 14, ry, ce.helpKey[0] ? 196.0f : 452.0f, 16, tr(a, ce.titleKey), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                    if (ce.helpKey[0]) {
                        draw_label(a, 212, ry, 254, 16, tr(a, ce.helpKey), 0, BLTXT_RIGHT, 1, BLTXT_NONE, false, 185, 225, 255, 220);
                    }
                    BLApp_DrawKeySeq(cv, &a->prof, ce.inputs, ce.hasHold, ce.chiBars, tr(a, "hold"),
                                     14.0f, ry + 16.0f, 452.0f, 20.0f, BLTXT_LEFT);
                    BLC_DrawRect(cv, 14, ry + 36.5f, 452, 1, 255, 255, 255, 65);
                } else {
                    draw_label(a, 14, ry + 1.0f, 198, 20, tr(a, ce.titleKey), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                    if (ce.helpKey[0]) {
                        draw_label(a, 14, ry + 20.0f, 198, 16, tr(a, ce.helpKey), 0, BLTXT_LEFT, 1, BLTXT_NONE, false, 185, 225, 255, 220);
                    }
                    // Dynamic remapped physical keycap pills matching player's Settings -> Controls!
                    BLApp_DrawKeySeq(cv, &a->prof, ce.inputs, ce.hasHold, ce.chiBars, tr(a, "hold"),
                                     214.0f, ry + 2.0f, 254.0f, 32.0f, BLTXT_RIGHT);
                    BLC_DrawRect(cv, 14, ry + 36.0f, 452, 1, 255, 255, 255, 65);
                }
            }
            {
                const int lg = (a->prof.language >= 0 && a->prof.language < BLLANG_COUNT) ? a->prof.language : 0;
                const char* pLbl = (lg == BLLANG_VI) ? " \xC4\x90\xE1\xBA\xA5m:" : (lg == BLLANG_ID ? " Pukul:" : " P:");
                const char* kLbl = (lg == BLLANG_VI) ? " \xC4\x90\xC3\xA1:"    : (lg == BLLANG_ID ? " Tdg:" : " K:");
                char kb[128]; char* o = kb;
                o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_UP]));   o = put_s(o, "/");
                o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_DOWN])); o = put_s(o, "/");
                o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_LEFT])); o = put_s(o, "/");
                o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_RIGHT]));
                o = put_s(o, pLbl); o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_PUNCH]));
                o = put_s(o, kLbl); put_s(o, key_pill_label(a->prof.keyMap[BLACT_KICK]));
                draw_label(a, isP ? 72.0f : 54.0f, isP ? 286.0f : 286.0f, isP ? 398.0f : 412.0f, 24, kb, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 0, 235);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_CONFIRM_MAINMENU: {
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 200);
            const char* qkey = (a->mode == BLMODE_STORY && a->confirmBackToMap) ? "back_to_map_confirm" : "back_to_mainmenu_confirm";
            draw_label(a, isP ? 24.0f : 40.0f, 80, isP ? 432.0f : 400.0f, 68, tr(a, qkey), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            const char* opts[2] = { tr(a, "no"), tr(a, "yes") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 180, isP ? 400.0f : 350.0f, 100, opts, 2, a->sel, 2, isP ? 110.0f : 140.0f, true, true);
            return;
        }

        // ---- Achievement & Unified Unlock Popups ----
        case BLSCR_ACHV_POPUP: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 70, 480, 170, 0, 0, 0, 215);
            BLC_DrawRect(cv, 0, 70, 480, 2, 255, 255, 0, 255);
            BLC_DrawRect(cv, 0, 240, 480, 2, 255, 255, 0, 255);
            draw_label(a, 24, 80, 432, 30, tr(a, "got_an_achievement"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            int idx = (a->achvQHead != a->achvQTail) ? a->achvQueue[a->achvQHead] : 0;
            if (idx >= 0 && idx < BL_NUM_ACHVS) {
                draw_picture(a, KAchvs[idx].onTex, isP ? 180.0f : 208.0f, 122, isP ? 120.0f : 64.0f, 60, true, 0, 0, 0, 0, 255);
                draw_label(a, 16, 192, 448, 42, tr(a, KAchvs[idx].descKey), isP ? 0 : 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            }
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 258, isP ? 400.0f : 350.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        case BLSCR_UNLOCK_POPUP: {
            // Exact unlock.ui layout supporting all 5 CUnlocker types!
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 70, 480, 170, 0, 0, 0, 215);
            BLC_DrawRect(cv, 0, 70, 480, 2, 255, 255, 0, 255);
            BLC_DrawRect(cv, 0, 240, 480, 2, 255, 255, 0, 255);
            int uid = (a->unlQHead != a->unlQTail) ? a->unlQueue[a->unlQHead] : 0;
            if (uid >= 0 && uid < BL_MAX_UNLOCK_IDS && KUnlockItems[uid].valid) {
                const BLUnlockItem& u = KUnlockItems[uid];
                static const char* const KTitleK[5] = {
                    "move_unlocked", "art_unlocked", "fighter_unlocked", "scenery_unlocked", "profile_unlocked"
                };
                draw_label(a, 24, 78, 432, 30, tr(a, KTitleK[u.type % 5]), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
                if (u.type == BLUNL_FIGHTER && u.param >= 0 && u.param < BL_NUM_CHARS) {
                    float ix = isP ? 156.0f : 194.0f, iw = isP ? 168.0f : 91.0f, ih = isP ? 66.0f : 70.0f;
                    draw_picture(a, KCharMeta[u.param].iconTex, ix, 118, iw, ih, true, 0, 0, 91, 70, 255);
                    draw_border_rect(a, ix, 118, iw, ih, 255, 255, 0, 255);
                    draw_label(a, 24, 196, 432, 32, tr(a, KCharMeta[u.param].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                } else if (u.type == BLUNL_SCENERY && u.param >= 0 && u.param < BL_NUM_SCENES) {
                    float ix = isP ? 132.0f : 174.0f, iw = isP ? 216.0f : 132.0f, ih = isP ? 76.0f : 86.0f;
                    draw_picture(a, KSceneMeta[u.param].iconTex, ix, 114, iw, ih, isP, 0, 0, 165, 114, 255);
                    draw_border_rect(a, ix, 114, iw, ih, 255, 255, 0, 255);
                    draw_label(a, 24, 200, 432, 32, tr(a, KSceneMeta[u.param].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                } else if (u.type == BLUNL_PROFILE && u.param >= 0 && u.param < BL_NUM_PROFILES) {
                    float ix = isP ? 156.0f : 194.0f, iw = isP ? 168.0f : 91.0f, ih = isP ? 66.0f : 70.0f;
                    draw_picture(a, KUniqueProfiles[u.param].iconTex, ix, 118, iw, ih, true, 0, 0, 91, 70, 255);
                    draw_border_rect(a, ix, 118, iw, ih, 255, 255, 0, 255);
                    draw_label(a, 24, 196, 432, 32, tr(a, KUniqueProfiles[u.param].trName), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                } else if (u.type == BLUNL_ART && u.param >= 0 && u.param < BL_NUM_ARTS) {
                    float ix = isP ? 132.0f : 176.0f, iw = isP ? 216.0f : 128.0f, ih = isP ? 76.0f : 86.0f;
                    draw_picture(a, KArtMeta[u.param].tex, ix, 114, iw, ih, isP, 0, 0, 480, 320, 255);
                    draw_border_rect(a, ix, 114, iw, ih, 255, 255, 0, 255);
                    draw_label(a, 24, 200, 432, 30, tr(a, "art"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                } else if (u.type == BLUNL_STYLE && u.param >= 0 && u.param < BL_STYLE_MOVES) {
                    const BLStyleMove& mv = KStyleMoves[u.param];
                    float ix = isP ? 156.0f : 194.0f, iw = isP ? 168.0f : 91.0f, ih = isP ? 66.0f : 70.0f;
                    draw_picture(a, KCharMeta[mv.fighterIdx].iconTex, ix, 118, iw, ih, true, 0, 0, 91, 70, 255);
                    draw_border_rect(a, ix, 118, iw, ih, 255, 255, 0, 255);
                    draw_label(a, 24, 196, 432, 32, tr(a, mv.nameKey), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 255, 255, 255);
                }
            }
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, isP ? 80.0f : 130.0f, 258, isP ? 400.0f : 350.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        // ---- Fight Stats (arcadereplaystats / survivalreplaystats / timeattackreplaystats) ----
        case BLSCR_FIGHT_STATS: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, a->hasLive3dBg ? 115 : 145);
            draw_bllabel(a, 0, 24, 480, 30, tr(a, "statistics"), 1, BLTXT_LEFT, isP ? 16.0f : 160.0f, true, 255, 255, 0, 255);
            char num[64];

            int storySubType = -1;
            if (a->mode == BLMODE_STORY) {
                const BLStorySlot* sl = active_slot_c(a);
                const BLStoryChapter& ch = KStoryChapters[sl->chapter % BL_STORY_NCHAPTERS];
                int ei = (sl->curEvent >= 0 && sl->curEvent < ch.evCount) ? sl->curEvent : 0;
                const BLStoryEvent& ev = KStoryEvents[ch.evStart + ei];
                if (sl->curSub >= 0 && sl->curSub < ev.subCount)
                    storySubType = KStorySubs[ev.subStart + sl->curSub].type;
            }

            const float lX = isP ? 12.0f : 20.0f, lW = isP ? 290.0f : 240.0f, vX = isP ? 314.0f : 280.0f;
            if (a->mode == BLMODE_SURVIVAL) {
                put_i(num, a->fightIdx);
                draw_label(a, lX, 90, lW, 24, tr(a, "your_victories"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, vX, 90, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                put_s(put_i(num, a->survivalHp), " %");
                draw_label(a, lX, 122, lW, 24, tr(a, "health_remaining"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, vX, 122, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            } else if (a->mode == BLMODE_TIMEATTACK) {
                put_s(put_i(num, a->fightIdx), " / 8");
                draw_label(a, lX, 90, lW, 24, tr(a, "wins"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, vX, 90, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                int sec = a->totalTimeMs / 1000, ms = (a->totalTimeMs % 1000) / 10;
                char* o = put_2(num, sec / 60); o = put_s(o, ":"); o = put_2(o, sec % 60); o = put_s(o, "."); put_2(o, ms);
                draw_label(a, lX, 122, lW, 24, tr(a, "your_time"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, vX, 122, 140, 24, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            } else if (storySubType == BSUB_SURVIVAL) {
                // survivalreplaystats.ui
                put_i(num, a->lastBaseScore);
                draw_label(a, lX, 82, isP ? 290.0f : 260.0f, 22, tr(a, "base_score"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 82, 140, 22, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                put_s(put_i(num, a->lastRes.healthRemaining), " %");
                draw_label(a, lX, 112, isP ? 290.0f : 260.0f, 22, tr(a, "health_remaining"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 112, 140, 22, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                put_i(num, a->lastFightScore);
                draw_label(a, lX, 202, isP ? 290.0f : 260.0f, 24, tr(a, "total_score"), 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 202, 140, 24, num, 1, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            } else if (storySubType == BSUB_TIMEATTACK) {
                // timeattackreplaystats.ui
                put_i(num, a->lastBaseScore);
                draw_label(a, lX, 82, isP ? 290.0f : 260.0f, 22, tr(a, "base_score"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 82, 140, 22, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                put_i(num, a->lastTimeLeftSec);
                draw_label(a, lX, 112, isP ? 290.0f : 260.0f, 22, tr(a, "time_left"), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 112, 140, 22, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                put_i(num, a->lastFightScore);
                draw_label(a, lX, 202, isP ? 290.0f : 260.0f, 24, tr(a, "total_score"), 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                draw_label(a, isP ? 314.0f : 300.0f, 202, 140, 24, num, 1, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            } else {
                // arcadereplaystats.ui (Arcade & Story vsbattle/arcade)
                const char* keys[6] = { "base_score", "health_remaining", "counters", "special_moves", "end_moves", "perfects" };
                int vals[6] = { a->lastBaseScore, a->lastRes.healthRemaining, a->lastRes.counters,
                                a->lastRes.specialMoves, a->lastRes.endingMoves, a->lastRes.perfects };
                for (int i = 0; i < 6; ++i) {
                    float ry = 66.0f + (float)i * 22.0f;
                    draw_label(a, isP ? 10.0f : 0.0f, ry, isP ? 292.0f : 280.0f, 20, tr(a, keys[i]), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                    if (i == 1) put_s(put_i(num, vals[i]), " %"); else put_i(num, vals[i]);
                    draw_label(a, isP ? 314.0f : 300.0f, ry, 140, 20, num, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                }
                draw_label(a, isP ? 10.0f : 0.0f, 208, isP ? 292.0f : 280.0f, 24, tr(a, "total_score"), 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                put_i(num, a->mode == BLMODE_STORY ? a->lastFightScore : a->modeScore);
                draw_label(a, isP ? 314.0f : 300.0f, 208, 140, 24, num, 1, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            }
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, 80.0f, 254, 400.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        case BLSCR_MODE_RESULTS: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, a->hasLive3dBg ? 115 : 140);
            const char* tk = a->mode == BLMODE_VERSUS ? "versus" : (a->mode == BLMODE_SURVIVAL ? "survival" : (a->mode == BLMODE_TIMEATTACK ? "time_attack" : "arcade"));
            const char* topK = a->mode == BLMODE_SURVIVAL ? "top_victories" : (a->mode == BLMODE_TIMEATTACK ? "top_time" : "top_score");
            const char* curK = a->mode == BLMODE_SURVIVAL ? "your_victories" : (a->mode == BLMODE_TIMEATTACK ? "your_time" : "your_score");
            draw_bllabel(a, 0, 28, 480, 32, tr(a, tk), 1, BLTXT_LEFT, isP ? 16.0f : 180.0f, true, 255, 255, 0, 255);
            char topS[64], curS[64];
            if (a->mode == BLMODE_SURVIVAL) {
                put_i(topS, a->prof.topSurvivalWins); put_i(curS, a->fightIdx);
            } else if (a->mode == BLMODE_TIMEATTACK) {
                int s1 = a->prof.bestTimeAttackMs / 1000, s2 = a->totalTimeMs / 1000;
                put_2(put_s(put_2(topS, s1 / 60), ":"), s1 % 60);
                put_2(put_s(put_2(curS, s2 / 60), ":"), s2 % 60);
            } else if (a->mode == BLMODE_VERSUS) {
                put_i(topS, a->prof.topVersusScore); put_i(curS, a->modeScore);
            } else {
                put_i(topS, a->prof.topArcadeScore); put_i(curS, a->modeScore);
            }
            draw_label(a, isP ? 12.0f : 20.0f, 82, isP ? 278.0f : 220.0f, 34, tr(a, topK), isP ? 0 : 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            draw_label(a, isP ? 304.0f : 260.0f, 82, 160, 34, topS, 1, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            draw_label(a, isP ? 12.0f : 20.0f, 128, isP ? 278.0f : 220.0f, 34, tr(a, curK), isP ? 0 : 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            draw_label(a, isP ? 304.0f : 260.0f, 128, 160, 34, curS, 1, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            if (a->newRecord) {
                // Exact arcaderesults / versusresults / survivalresults / timeattackresults.ui 'new_record' banner
                int blink = ((a->nowMs / 350u) & 1u) ? 255 : 175;
                draw_label(a, 24, 178, 432, 40, tr(a, "new_record"), 2, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, 235, 0, blink);
            }
            const char* cont[1] = { tr(a, "continue") };
            draw_blmenu(a, 80.0f, 248, 400.0f, 50, cont, 1, 0, 2, isP ? 80.0f : 100.0f, true, true);
            return;
        }

        case BLSCR_RETRY_ASK: {
            const bool isP = (cv->dispW < cv->dispH);
            if (!a->hasLive3dBg) BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, a->hasLive3dBg ? 115 : 140);
            if (a->mode == BLMODE_VERSUS) {
                draw_bllabel(a, 0, 5, isP ? 360.0f : 240.0f, 40, tr(a, "versus"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
                const char* opts[3] = { tr(a, "retry_battleq"), tr(a, "combat_settings"), tr(a, "main_menu") };
                draw_blmenu(a, isP ? 16.0f : 80.0f, 100, isP ? 464.0f : 400.0f, 180, opts, 3, a->sel, 2, isP ? 22.0f : 40.0f, true, true);
            } else {
                draw_label(a, isP ? 24.0f : 40.0f, 84, isP ? 432.0f : 400.0f, 52, tr(a, "retry_battleq"), isP ? 1 : 2, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                const char* opts[2] = { tr(a, "yes"), tr(a, "no") };
                draw_blmenu(a, isP ? 80.0f : 130.0f, 170, isP ? 400.0f : 350.0f, 100, opts, 2, a->sel, 2, isP ? 110.0f : 140.0f, true, true);
            }
            return;
        }

        // ---- Settings (Audio, Languages, Controls, 6-Level Graphics) ----
        case BLSCR_SETTINGS: {
            const bool isP = (cv->dispW < cv->dispH);
            if (a->fromPause) BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 205);
            else BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 360.0f : 240.0f, 40, tr(a, "settings"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* gfxLbl = (a->prof.language == BLLANG_VI) ? "ĐỒ HOẠ" :
                                 (a->prof.language == BLLANG_ID) ? "GRAFIS" : "GRAPHICS";
            const char* opts[4] = { tr(a, "audio"), tr(a, "languages"), tr(a, "controls"), gfxLbl };
            draw_blmenu(a, isP ? 16.0f : 80.0f, 72, isP ? 464.0f : 400.0f, 188, opts, 4, a->sel, 2, isP ? 20.0f : 26.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_SETTINGS_GRAPHICS: {
            if (a->fromPause) BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 215);
            else { BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs); BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 180); }
            const int lang = a->prof.language;
            const char* hdr = (lang == BLLANG_VI) ? "\xC4\x90\xE1\xBB\x92 H\xE1\xBB\x8C" "A (8 M\xE1\xBB\xA8" "C + HI\xE1\xBB\x86U \xE1\xBB\xA8NG)" :
                              (lang == BLLANG_ID) ? "GRAFIS (8 TINGKAT + EFEK)" : "GRAPHICS (8 LEVELS + FX)";
            draw_bllabel(a, 0, 3, 390, 34, hdr, 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);

            static const char* const KNamesVI[8] = {
                "8. G\xE1\xBB\x90" "C T\xE1\xBB\x90I \xC4\x90" "A (1024px)",
                "7. SI\xC3\x8AU N\xC3\x89T (512px)",
                "6. CAO (NV M\xC6\xB0\xE1\xBB\xA3t + S\xC3\xA2n N\xC3\xA9t)",
                "5. C\xC3\x82N B\xE1\xBA\xB0NG (320p S\xC3\xA2n T\xC4\xA9nh)",
                "4. TI\xC3\x8AU CHU\xE1\xBA\xA8N (Q0 Full 320p)",
                "3. NHANH E72 (320p N\xC3\xA9t)",
                "2. M\xC6\xAF\xE1\xBB\xA2T E72 (320p Affine)",
                "1. SI\xC3\x8AU M\xC6\xAF\xE1\xBB\xA2T E72 (M\xE1\xBA\xB7" "c \xC4\x91\xE1\xBB\x8Bnh)"
            };
            static const char* const KNamesEN[8] = {
                "8. ULTRA MAX (1024px)",
                "7. VERY HIGH (512px)",
                "6. HIGH (Smooth Char)",
                "5. BALANCED (320p Static BG)",
                "4. STANDARD (Q0 Full 320p)",
                "3. FAST E72 (320p Crisp)",
                "2. SMOOTH E72 (320p Affine)",
                "1. MAX FPS E72 (Default)"
            };
            static const char* const KNamesID[8] = {
                "8. ULTRA MAX (1024px)",
                "7. SANGAT TINGGI (512px)",
                "6. TINGGI (Karakter Halus)",
                "5. SEIMBANG (320p Arena Statis)",
                "4. STANDAR (Q0 Full 320p)",
                "3. CEPAT E72 (320p Tajam)",
                "2. HALUS E72 (320p Affine)",
                "1. MAX FPS E72 (Bawaan)"
            };
            static const char* const KDescVI[11] = {
                "100% g\xE1\xBB\x91" "c 320x240: Bilinear S\xC3\xA2n+NV, Tex 1024px (n\xE1\xBA\xB7ng RAM)",
                "320x240: Bilinear S\xC3\xA2n+NV, Tex 512px (>20MB RAM tr\xE1\xBB\x91ng)",
                "320x240 s\xE1\xBA\xAF" "c n\xC3\xA9t: NV Bilinear \xC4\x91\xE1\xBA\xB9p + S\xC3\xA2n Nearest n\xC3\xA9t",
                "320x240 s\xE1\xBA\xAF" "c n\xC3\xA9t: NV Bilinear + t\xE1\xBB\x91i \xC6\xB0u cache s\xC3\xA2n t\xC4\xA9nh",
                "320x240 s\xE1\xBA\xAF" "c n\xC3\xA9t: Q0 Nearest to\xC3\xA0n b\xE1\xBB\x99 (\xC4\x91\xE1\xBB\xA7 Normal+Spec)",
                "320x240 s\xE1\xBA\xAF" "c n\xC3\xA9t: Q0 NV Normal Diffuse + S\xC3\xA2n t\xE1\xBB\x91i \xC6\xB0u ARMv6",
                "320x240 s\xE1\xBA\xAF" "c n\xC3\xA9t: Q0 NV Normal Diffuse + S\xC3\xA2n Turbo Affine",
                "M\xE1\xBA\xB7" "c \xC4\x91\xE1\xBB\x8Bnh t\xE1\xBB\x91i \xC4\x91" "a FPS E72 v\xE1\xBA\xABn FULL 320x240 S\xE1\xBA\xAE" "C N\xC3\x89T",
                "B\xE1\xBA\xADt/T\xE1\xBA\xAFt b\xC3\xB3ng \xC4\x91\xE1\xBB\x95 d\xC6\xB0\xE1\xBB\x9Bi ch\xC3\xA2n nh\xC3\xA2n v\xE1\xBA\xADt (T\xE1\xBA\xAET t\xC4\x83ng +2-3 FPS)",
                "B\xE1\xBA\xADt/T\xE1\xBA\xAFt v\xE1\xBA\xADt l\xC3\xBD t\xC3\xB3" "c/\xC4\x91" "ai bay (Shen Lo, Chief, Master)",
                "B\xE1\xBA\xADt/T\xE1\xBA\xAFt c\xE1\xBA\xA3nh \xC4\x91\xE1\xBB\x99ng s\xC3\xA2n \xC4\x91\xE1\xBA\xA5u (T\xE1\xBA\xAET \xC4\x91\xE1\xBB\x83 cache s\xC3\xA2n t\xE1\xBB\x91i \xC4\x91" "a)"
            };
            static const char* const KDescEN[11] = {
                "100% original 320x240: Bilinear all, 1024px arena textures",
                "320x240: Bilinear all, 512px arena (>20MB free RAM)",
                "Full 320x240 crisp: Bilinear fighters + crisp Nearest arena",
                "Full 320x240 crisp: Bilinear fighters + static arena cache",
                "Full 320x240 crisp: Q0 Nearest all (full normal+spec)",
                "Full 320x240 crisp: Q0 Normal-Mapped fighters + ARMv6 arena",
                "Full 320x240 crisp: Q0 Normal-Mapped fighters + Turbo Affine",
                "Default Max E72 FPS at FULL CRISP 320x240 (zero blur!)",
                "Toggle floor shadows independently (OFF adds +2-3 FPS)",
                "Toggle CPS hair/belt physics (Shen Lo, Chief V2, Master)",
                "Toggle animated arena props (OFF maximizes static BG cache)"
            };
            static const char* const KDescID[11] = {
                "100% asli 320x240: Bilinear semua, tekstur arena 1024px",
                "320x240: Bilinear semua, arena 512px (>20MB RAM bebas)",
                "320x240 tajam: Karakter Bilinear + Arena Nearest tajam",
                "320x240 tajam: Karakter Bilinear + cache arena statis",
                "320x240 tajam: Q0 Nearest semua (normal+spec penuh)",
                "320x240 tajam: Karakter Q0 Normal-Map + arena ARMv6",
                "320x240 tajam: Karakter Q0 Normal-Map + Turbo Affine",
                "Bawaan Max FPS E72 di 320x240 TAJAM (tanpa blur!)",
                "Aktif/Matikan bayangan lantai (MATI tambah +2-3 FPS)",
                "Aktif/Matikan fisika rambut/sabuk (Shen Lo, Chief, Master)",
                "Aktif/Matikan animasi arena (MATI maksimalkan cache)"
            };
            static const char* const KFxLbl[3][3] = {
                { "FLOOR SHADOWS", "HAIR/BELT PHYSICS (CPS)", "SCENE ANIMATION" },
                { "\xC4\x90\xE1\xBB\x94 B\xC3\x93NG (SHADOWS)", "V\xE1\xBA\xACT L\xC3\x9D T\xC3\x93" "C/\xC4\x90" "AI (CPS)", "C\xE1\xBA\xA2NH \xC4\x90\xE1\xBB\x98NG (SCENE)" },
                { "BAYANGAN (SHADOWS)", "FISIKA RAMBUT (CPS)", "ANIMASI ARENA" }
            };

            const int lg = (lang >= 0 && lang < BLLANG_COUNT) ? lang : 0;
            int activeLv = (int)a->prof.gfxPreset;
            if (activeLv < 1 || activeLv > 8) activeLv = 1;
            int fxOn[3] = {
                (a->prof.shadowOpt == 2) ? 1 : 0,
                (a->prof.cpsOpt == 2) ? 1 : 0,
                (a->prof.sceneAnimOpt == 2) ? 1 : 0
            };

            const int totalRows = 11;
            const int visRows = 9;
            int top = a->sel - (visRows / 2);
            if (top < 0) top = 0;
            if (top > totalRows - visRows) top = totalRows - visRows;

            {
                char scBuf[24];
                char* o = put_i(scBuf, a->sel + 1);
                o = put_s(o, "/");
                put_i(o, totalRows);
                draw_label(a, 396, 6, 72, 22, scBuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);
            }

            const bool isP = (cv->dispW < cv->dispH);
            for (int vi = 0; vi < visRows; ++vi) {
                int r = top + vi;
                float ry = (isP ? 38.0f : 40.0f) + (float)vi * (isP ? 21.0f : 21.5f);
                bool isSel = (a->sel == r);
                if (isSel) BLC_DrawRect(cv, isP ? 10.0f : 14.0f, ry, isP ? 460.0f : 452.0f, 20.0f, 255, 220, 0, 56);
                if (r < 8) {
                    int lv = 8 - r;
                    const char* nm = (lg == BLLANG_VI) ? KNamesVI[r] : (lg == BLLANG_ID ? KNamesID[r] : KNamesEN[r]);
                    draw_label(a, isP ? 14.0f : 22.0f, ry, isP ? 344.0f : 360.0f, 20, nm, 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false,
                               255, 255, isSel ? 0 : 255, 255);
                    if (lv == activeLv) {
                        const char* cur = (lg == BLLANG_VI) ? "[D\xC3\x99NG]" : (lg == BLLANG_ID ? "[AKTIF]" : "[ON]");
                        draw_label(a, isP ? 360.0f : 376.0f, ry, isP ? 106.0f : 84.0f, 20, cur, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true,
                                   110, 255, 110, 255);
                    }
                } else {
                    int fi = r - 8;
                    int on = fxOn[fi];
                    const char* sVal = on
                        ? ((lg == BLLANG_VI) ? "< B\xE1\xBA\xACT >" : (lg == BLLANG_ID ? "< AKTIF >" : "< ON >"))
                        : ((lg == BLLANG_VI) ? "< T\xE1\xBA\xAET >" : (lg == BLLANG_ID ? "< MATI >"  : "< OFF >"));
                    draw_label(a, isP ? 14.0f : 22.0f, ry, isP ? 316.0f : 286.0f, 20, KFxLbl[lg][fi], 0, BLTXT_LEFT, 1, BLTXT_SHADOW, true,
                               180, 235, 255, 255);
                    draw_label(a, isP ? 332.0f : 310.0f, ry, isP ? 134.0f : 150.0f, 20, sVal, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true,
                               on ? 110 : 255, on ? 255 : 140, on ? 110 : 120, 255);
                }
                BLC_DrawRect(cv, isP ? 14.0f : 18.0f, ry + 20.0f, isP ? 452.0f : 444.0f, 1, 255, 255, 255, 36);
            }
            int selIdx = a->sel;
            if (selIdx < 0) selIdx = 0;
            if (selIdx >= totalRows) selIdx = totalRows - 1;
            const float descY = isP ? 232.0f : 238.0f;
            const float descH = isP ? 48.0f : 44.0f;
            BLC_DrawRect(cv, isP ? 10.0f : 14.0f, descY, isP ? 460.0f : 452.0f, descH, 0, 0, 0, 200);
            BLC_DrawRect(cv, isP ? 10.0f : 14.0f, descY, isP ? 460.0f : 452.0f, 2, 255, 220, 0, 220);
            const char* desc = (lg == BLLANG_VI) ? KDescVI[selIdx] : (lg == BLLANG_ID ? KDescID[selIdx] : KDescEN[selIdx]);
            draw_label(a, isP ? 16.0f : 20.0f, descY + 3.0f, isP ? 448.0f : 440.0f, descH - 6.0f, desc, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 235, 245, 255, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_SETTINGS_AUDIO: {
            const bool isP = (cv->dispW < cv->dispH);
            if (a->fromPause) BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 205);
            else BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 360.0f : 240.0f, 40, tr(a, "audio"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            if (isP) {
                draw_picture(a, "bl_textbox_tga7", 0, 68, 480, 252, false, 0, 0, 480, 210, 220);
                draw_label(a, 40, 96, 400, 26, tr(a, "music"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           255, 255, a->sel == 0 ? 0 : 255, 255);
                draw_picture(a, "bl_gui_slider_less", 26, 128, 64, 32, true, 0, 0, 0, 0, 255);
                draw_sliderbar(a, 98, 132, 284, 24, (float)a->prof.musicVol / 10.0f, a->sel == 0);
                draw_picture(a, "bl_gui_slider_more", 390, 128, 64, 32, true, 0, 0, 0, 0, 255);

                draw_label(a, 40, 184, 400, 26, tr(a, "sound"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           255, 255, a->sel == 1 ? 0 : 255, 255);
                draw_picture(a, "bl_gui_slider_less", 26, 216, 64, 32, true, 0, 0, 0, 0, 255);
                draw_sliderbar(a, 98, 220, 284, 24, (float)a->prof.soundVol / 10.0f, a->sel == 1);
                draw_picture(a, "bl_gui_slider_more", 390, 216, 64, 32, true, 0, 0, 0, 0, 255);
            } else {
                draw_picture(a, "bl_textbox_tga7", 0, 110, 480, 210, false, 0, 0, 480, 210, 220);

                draw_label(a, 120, 132, 240, 28, tr(a, "music"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           255, 255, a->sel == 0 ? 0 : 255, 255);
                draw_picture(a, "bl_gui_slider_less", 70, 152, 48, 48, true, 0, 0, 0, 0, 255);
                draw_sliderbar(a, 120, 162, 240, 28, (float)a->prof.musicVol / 10.0f, a->sel == 0);
                draw_picture(a, "bl_gui_slider_more", 362, 152, 48, 48, true, 0, 0, 0, 0, 255);

                draw_label(a, 120, 206, 240, 28, tr(a, "sound"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           255, 255, a->sel == 1 ? 0 : 255, 255);
                draw_picture(a, "bl_gui_slider_less", 70, 226, 48, 48, true, 0, 0, 0, 0, 255);
                draw_sliderbar(a, 120, 236, 240, 28, (float)a->prof.soundVol / 10.0f, a->sel == 1);
                draw_picture(a, "bl_gui_slider_more", 362, 226, 48, 48, true, 0, 0, 0, 0, 255);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_SETTINGS_LANG: {
            const bool isP = (cv->dispW < cv->dispH);
            if (a->fromPause) BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 205);
            else BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 400.0f : 320.0f, 40, tr(a, "languages"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* opts[3] = { tr(a, "lang_english"), tr(a, "lang_vietnamese"), tr(a, "lang_indonesian") };
            draw_blmenu(a, isP ? 16.0f : 60.0f, 86, isP ? 464.0f : 420.0f, 160, opts, 3, a->sel, 2, isP ? 20.0f : 28.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_SETTINGS_CONTROLS: {
            const bool isP = (cv->dispW < cv->dispH);
            if (a->fromPause) BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 215);
            else { BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs); BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 175); }
            draw_bllabel(a, 0, 5, isP ? 400.0f : 320.0f, 36, tr(a, "controls"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);

            const int lg = (a->prof.language >= 0 && a->prof.language < BLLANG_COUNT) ? a->prof.language : 0;
            const char* actLabels[BLACT_COUNT] = {
                tr(a, "ctrl_up"),
                tr(a, "ctrl_down"),
                tr(a, "ctrl_left"),
                tr(a, "ctrl_right"),
                (lg == BLLANG_VI) ? "\xC4\x90\xE1\xBA\xA5m" : (lg == BLLANG_ID ? "Pukul" : "Punch"),
                (lg == BLLANG_VI) ? "\xC4\x90\xC3\xA1"    : (lg == BLLANG_ID ? "Tendang" : "Kick")
            };
            const float rowY0 = isP ? 44.0f : 50.0f;
            const float rowSt = isP ? 26.0f : 28.0f;
            for (int i = 0; i < BLACT_COUNT; ++i) {
                float ry = rowY0 + (float)i * rowSt;
                bool isSel = (a->sel == i);
                if (isSel) BLC_DrawRect(cv, isP ? 14.0f : 18.0f, ry, isP ? 452.0f : 444.0f, 24, 255, 255, 0, 48);
                draw_label(a, isP ? 22.0f : 28.0f, ry, 250, 24, actLabels[i], 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false,
                           255, 255, isSel ? 0 : 255, 255);
                const char* val = (isSel && a->waitingKey) ? tr(a, "ctrl_press_key") : BLApp_KeyName(a->prof.keyMap[i]);
                draw_label(a, 274, ry, isP ? 184.0f : 178.0f, 24, val, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true,
                           255, (isSel && a->waitingKey) ? 100 : 255, isSel ? 0 : 220, 255);
                BLC_DrawRect(cv, isP ? 18.0f : 22.0f, ry + 24.5f, isP ? 444.0f : 436.0f, 1, 255, 255, 255, 50);
            }
            {
                float ry = rowY0 + (float)BLACT_COUNT * rowSt + 4.0f;
                bool isSel = (a->sel == BLACT_COUNT);
                if (isSel) BLC_DrawRect(cv, isP ? 14.0f : 18.0f, ry, isP ? 452.0f : 444.0f, 25, 255, 255, 0, 48);
                draw_label(a, 24, ry, 432, 24, tr(a, "ctrl_reset_default"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, true,
                           255, 255, isSel ? 0 : 255, 255);
            }
            {
                // Explicit 2-button HOLD note showing live mapped keys for Low Attack & Block
                char tip[128]; char* o = tip;
                if (lg == BLLANG_VI) {
                    o = put_s(o, "\xC4\x90\xC3\xB2n th\xE1\xBA\xA5p: Gi\xE1\xBB\xAF ");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_DOWN]));
                    o = put_s(o, "+");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_PUNCH]));
                    o = put_s(o, "/");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_KICK]));
                    o = put_s(o, " | \xC4\x90\xE1\xBB\xA1: Gi\xE1\xBB\xAF ");
                    put_s(o, key_pill_label(a->prof.keyMap[BLACT_LEFT]));
                } else if (lg == BLLANG_ID) {
                    o = put_s(o, "Bawah: Tahan ");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_DOWN]));
                    o = put_s(o, "+");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_PUNCH]));
                    o = put_s(o, "/");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_KICK]));
                    o = put_s(o, " | Tangkis: ");
                    put_s(o, key_pill_label(a->prof.keyMap[BLACT_LEFT]));
                } else {
                    o = put_s(o, "Low: Hold ");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_DOWN]));
                    o = put_s(o, "+");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_PUNCH]));
                    o = put_s(o, "/");
                    o = put_s(o, key_pill_label(a->prof.keyMap[BLACT_KICK]));
                    o = put_s(o, " | Block: Hold ");
                    put_s(o, key_pill_label(a->prof.keyMap[BLACT_LEFT]));
                }
                draw_label(a, 14, isP ? 236.0f : 256.0f, 452, isP ? 36.0f : 22.0f, tip, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 225, 95, 240);
            }
            draw_label(a, isP ? 72.0f : 54.0f, isP ? 280.0f : 286.0f, isP ? 398.0f : 416.0f, 30, tr(a, "ctrl_hint"), 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 220, 220, 220, 230);
            draw_back_hint(a);
            return;
        }

        // ---- Player Profile, Achievements, Stats, Art Gallery, 10-Unique Fighter Gallery ----
        case BLSCR_PLAYER_PROFILE: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            draw_bllabel(a, 0, 5, isP ? 400.0f : 300.0f, 40, tr(a, "player_profile"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            const char* opts[4] = { tr(a, "achievements"), tr(a, "statistics"), tr(a, "art"), tr(a, "fighters") };
            draw_blmenu(a, isP ? 16.0f : 80.0f, 74, isP ? 464.0f : 400.0f, 200, opts, 4, a->sel, 2, isP ? 20.0f : 32.0f, true, true);
            draw_back_hint(a);
            return;
        }

        case BLSCR_ACHIEVEMENTS: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 175);
            int got = 0;
            for (int i = 0; i < BL_NUM_ACHVS; ++i) if (a->prof.achvUnlocked[i]) got++;
            draw_bllabel(a, 0, 5, isP ? 340.0f : 300.0f, 36, tr(a, "achievements"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            char cntBuf[32]; put_i(put_s(put_i(cntBuf, got), " / "), BL_NUM_ACHVS);
            draw_label(a, 340, 8, 126, 26, cntBuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);

            int start = a->sel * 4;
            for (int row = 0; row < 4 && start + row < BL_NUM_ACHVS; ++row) {
                int idx = start + row;
                float ry = 46.0f + (float)row * 56.0f;
                int unl = a->prof.achvUnlocked[idx] != 0;
                if (isP) {
                    draw_picture(a, unl ? KAchvs[idx].onTex : KAchvs[idx].offTex, 14, ry + 6.0f, 72, 36, true, 0, 0, 0, 0, 255);
                    draw_label(a, 94, ry + 2.0f, 372, 46, tr(a, KAchvs[idx].descKey), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false,
                               unl ? 255 : 170, unl ? 255 : 170, unl ? 0 : 170, 255);
                    BLC_DrawRect(cv, 14, ry + 52.0f, 452, 1, 255, 255, 255, 60);
                } else {
                    draw_picture(a, unl ? KAchvs[idx].onTex : KAchvs[idx].offTex, 26, ry, 48, 48, true, 0, 0, 0, 0, 255);
                    draw_label(a, 84, ry + 6.0f, 376, 38, tr(a, KAchvs[idx].descKey), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false,
                               unl ? 255 : 170, unl ? 255 : 170, unl ? 0 : 170, 255);
                    BLC_DrawRect(cv, 26, ry + 52.0f, 434, 1, 255, 255, 255, 60);
                }
            }
            const int nPages = (BL_NUM_ACHVS + 3) / 4;
            char pgBuf[32]; put_i(put_s(put_i(pgBuf, a->sel + 1), " / "), nPages);
            draw_label(a, 180, 284, 120, 28, pgBuf, 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_STATS: {
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 165);
            draw_bllabel(a, 0, 5, isP ? 260.0f : 280.0f, 40, tr(a, "statistics"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            static const char* const KPgTit[3] = { "game_modes", "battles", "moves" };
            draw_label(a, isP ? 236.0f : 260.0f, 8, isP ? 230.0f : 200.0f, 26, tr(a, KPgTit[a->sel % 3]), 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, true, 255, 255, 0, 255);

            char vbuf[64];
            if (a->sel == 0) {
                // Exact stats1.ui: 5 rows (best_story formatted with level_and_xp, best_versus, arcade_top, best_survival, best_timeattack)
                int bestLv = 1;
                for (int s = 0; s < 3; ++s)
                    if (a->prof.storySlots[s].used && (int)a->prof.storySlots[s].level > bestLv) bestLv = (int)a->prof.storySlots[s].level;
                while (bestLv < 50 && a->prof.storyExp >= (int)KStoryXpTable[bestLv]) bestLv++;
                const char* labels[5] = { "best_story", "best_versus", "arcade_top", "best_survival", "best_timeattack" };
                int vals[5] = { a->prof.storyExp, a->prof.topVersusScore, a->prof.topArcadeScore,
                                a->prof.topSurvivalWins, a->prof.bestTimeAttackMs / 1000 };
                for (int i = 0; i < 5; ++i) {
                    float ry = 56.0f + (float)i * 42.0f;
                    draw_label(a, isP ? 14.0f : 24.0f, ry, isP ? 248.0f : 230.0f, 26, tr(a, labels[i]), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                    if (i == 0) fmt_dd(vbuf, (int)sizeof(vbuf), tr(a, "level_and_xp"), bestLv, vals[0]);
                    else if (i == 4) {
                        if (a->prof.bestTimeAttackMs <= 0) put_s(vbuf, "--:--");
                        else put_2(put_s(put_2(vbuf, vals[4] / 60), ":"), vals[4] % 60);
                    } else put_i(vbuf, vals[i]);
                    draw_label(a, isP ? 264.0f : 256.0f, ry, isP ? 202.0f : 200.0f, 26, vbuf, (i == 0 || isP) ? 0 : 1, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                    BLC_DrawRect(cv, isP ? 14.0f : 24.0f, ry + 32.0f, isP ? 452.0f : 432.0f, 1, 255, 255, 255, 80);
                }
            } else if (a->sel == 1) {
                // Exact stats2.ui: ALL 7 original rows (fights, wins, wins_in_a_row, loses, draws, perfects, great)
                const char* labels[7] = { "fights", "wins", "wins_in_a_row", "loses", "draws", "perfects", "great" };
                int vals[7] = { a->prof.totalFights, a->prof.totalWins, a->prof.maxWinStreak,
                                a->prof.totalLosses, a->prof.totalDraws, a->prof.totalPerfects, a->prof.totalGreats };
                for (int i = 0; i < 7; ++i) {
                    float ry = 48.0f + (float)i * 32.0f;
                    draw_label(a, isP ? 16.0f : 28.0f, ry, isP ? 310.0f : 280.0f, 24, tr(a, labels[i]), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                    put_i(vbuf, vals[i]);
                    draw_label(a, isP ? 328.0f : 312.0f, ry, isP ? 136.0f : 140.0f, 24, vbuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                    BLC_DrawRect(cv, isP ? 16.0f : 28.0f, ry + 26.0f, isP ? 448.0f : 424.0f, 1, 255, 255, 255, 70);
                }
            } else {
                // Exact stats3.ui: ALL 7 original rows (attack_avg %, block_avg %, counters, grabs, stuns, special_moves, end_moves)
                // Formula verified from CBeatEmUpStats::QueryTReal @ L98205-98288: attacks*100/(attacks+blocks)
                int abSum = a->prof.totalAttacks + a->prof.totalBlocks;
                int atkPct = abSum > 0 ? (a->prof.totalAttacks * 100) / abSum : 0;
                int blkPct = abSum > 0 ? (a->prof.totalBlocks * 100) / abSum : 0;
                const char* labels[7] = { "attack_avg", "block_avg", "counters", "grabs", "stuns", "special_moves", "end_moves" };
                int vals[7] = { atkPct, blkPct, a->prof.totalCounters, a->prof.totalGrabs,
                                a->prof.totalStuns, a->prof.totalSpecials, a->prof.totalEndMoves };
                for (int i = 0; i < 7; ++i) {
                    float ry = 48.0f + (float)i * 32.0f;
                    draw_label(a, isP ? 16.0f : 28.0f, ry, isP ? 310.0f : 280.0f, 24, tr(a, labels[i]), 0, BLTXT_LEFT, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                    if (i <= 1) put_s(put_i(vbuf, vals[i]), " %"); else put_i(vbuf, vals[i]);
                    draw_label(a, isP ? 328.0f : 312.0f, ry, isP ? 136.0f : 140.0f, 24, vbuf, 0, BLTXT_RIGHT, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
                    BLC_DrawRect(cv, isP ? 16.0f : 28.0f, ry + 26.0f, isP ? 448.0f : 424.0f, 1, 255, 255, 255, 70);
                }
            }
            char pgBuf[16]; put_i(put_s(put_i(pgBuf, a->sel + 1), " / "), 3);
            draw_label(a, 180, 284, 120, 26, pgBuf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_ART_GALLERY: {
            const bool isP = (cv->dispW < cv->dispH);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 255);
            int unlArts[BL_NUM_ARTS], nUnl = 0;
            for (int i = 0; i < BL_NUM_ARTS; ++i) if (BLApp_IsArtUnlocked(a, i)) unlArts[nUnl++] = i;
            if (nUnl > 0) {
                int artIdx = unlArts[a->sel % nUnl];
                draw_picture(a, KArtMeta[artIdx].tex, 0, 0, 480, 320, isP, 0, 0, 480, 320, 255);
                char idxStr[32]; put_i(put_s(put_i(idxStr, (a->sel % nUnl) + 1), " / "), nUnl);
                draw_label(a, 180, 286, 120, 24, idxStr, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_FIGHTER_GALLERY_SELECT: {
            // 5x2 grid on landscape (fightergalleryselect.ui); crisp symmetrical 2x5 portrait grid (true 91:70 aspect!)
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 145);
            draw_bllabel(a, 0, 5, isP ? 380.0f : 300.0f, 36, tr(a, "fighters"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);

            for (int i = 0; i < BL_NUM_PROFILES; ++i) {
                float gx, gy, gw, gh;
                if (isP) {
                    int col = i % 2, row = i / 2;
                    gw = 140.0f; gh = 48.0f; // crisp 91:70 thumbnails evenly balanced across 240px
                    gx = 84.0f + (float)col * 172.0f;
                    gy = 36.0f + (float)row * 47.0f;
                } else {
                    int col = i % 5, row = i / 5;
                    gw = 84.0f; gh = 66.0f;
                    gx = 18.0f + (float)col * 90.0f;
                    gy = 62.0f + (float)row * 92.0f;
                }
                int unl = BLApp_IsProfileUnlocked(a, i);
                bool isSel = (i == a->sel);
                draw_picture(a, unl ? KUniqueProfiles[i].iconTex : "bl_fighterlocked_icon",
                             gx, gy, gw, gh, isP, 0, 0, 91, 70, isSel ? 255 : 195);
                if (isSel) {
                    draw_border_rect(a, gx - 2, gy - (isP ? 1.0f : 2.0f), gw + 4.0f, gh + (isP ? 2.0f : 4.0f),
                                     unl ? 255 : 255, unl ? 255 : 90, unl ? 0 : 90, 255);
                }
            }
            int cur = a->sel % BL_NUM_PROFILES;
            int curUnl = BLApp_IsProfileUnlocked(a, cur);
            draw_label(a, isP ? 70.0f : 60.0f, isP ? 280.0f : 260.0f, isP ? 396.0f : 360.0f, 28,
                       curUnl ? tr(a, KUniqueProfiles[cur].trName) : tr(a, "locked_item"),
                       1, BLTXT_CENTER, 1, BLTXT_SHADOW, true, 255, curUnl ? 255 : 100, curUnl ? 0 : 100, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_FIGHTER_GALLERY: {
            // Exact fightergalleryprofile.ui (landscape); stacked portrait top + full-width bio bottom on portrait!
            const bool isP = (cv->dispW < cv->dispH);
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 155);
            const BLUniqueProfile& up = KUniqueProfiles[a->sel % BL_NUM_PROFILES];
            if (isP) {
                draw_bllabel(a, 0, 6, 464, 32, tr(a, up.trName), 1, BLTXT_LEFT, 14.0f, true, 255, 255, 0, 255);
                BLC_DrawRect(cv, 148, 42, 184, 92, 255, 255, 0, 255);
                BLC_DrawRect(cv, 150, 43, 180, 90, 240, 240, 240, 255);
                draw_picture(a, up.profilePic, 150, 43, 180, 90, true, 0, 0, 0, 0, 255);
                draw_paged_textbox(a, 20, 142, 440, 136, tr(a, up.profileTextKey), 0, BLTXT_LEFT, 0, BLTXT_SHADOW, false,
                                   a->pageIdx, 255, 255, 255, 255);
            } else {
                BLC_DrawRect(cv, 18, 68, 196, 196, 255, 255, 0, 255);
                BLC_DrawRect(cv, 20, 70, 192, 192, 240, 240, 240, 255);
                draw_picture(a, up.profilePic, 20, 70, 192, 192, true, 0, 0, 0, 0, 255);
                draw_bllabel(a, 140, 18, 340, 36, tr(a, up.trName), 1, BLTXT_RIGHT, 18.0f, true, 255, 255, 0, 255);
                draw_paged_textbox(a, 230, 58, 230, 200, tr(a, up.profileTextKey), 0, BLTXT_LEFT, 0, BLTXT_SHADOW, false,
                                   a->pageIdx, 255, 255, 255, 255);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_CREDITS_SELECT: {
            const bool isP = (cv->dispW < cv->dispH);
            draw_bg_cover(a, "bl_versusscreen_background", 0, 0, 480, 320);
            draw_bllabel(a, 0, 5, isP ? 360.0f : 200.0f, 40, tr(a, "credits"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            if (isP) {
                draw_picture(a, "logo_dle_128x128", 40, 108, 180, 90, true, 0, 0, 0, 0, a->sel == 0 ? 255 : 130);
                draw_picture(a, "logo_ig_128x128", 260, 108, 180, 90, true, 0, 0, 0, 0, a->sel == 1 ? 255 : 130);
                if (a->sel == 0) BLC_DrawRect(cv, 40, 204, 180, 3, 255, 255, 0, 255);
                else             BLC_DrawRect(cv, 260, 204, 180, 3, 255, 255, 0, 255);
            } else {
                draw_picture(a, "logo_dle_128x128", 80, 96, 128, 128, true, 0, 0, 0, 0, a->sel == 0 ? 255 : 130);
                draw_picture(a, "logo_ig_128x128", 272, 96, 128, 128, true, 0, 0, 0, 0, a->sel == 1 ? 255 : 130);
                if (a->sel == 0) BLC_DrawRect(cv, 80, 228, 128, 3, 255, 255, 0, 255);
                else             BLC_DrawRect(cv, 272, 228, 128, 3, 255, 255, 0, 255);
            }
            draw_back_hint(a);
            return;
        }

        case BLSCR_CREDITS_ROLL: {
            draw_bg_cover(a, "bl_versusscreen_background", 0, 0, 480, 320);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 150);
            // Exact creditsdle.ui (1..125) & creditsindiagames.ui (1..38) ranges
            const char* prefix = a->creditsIdx == 0 ? "credits_dle_" : "credits_ig_";
            const int lastNum = a->creditsIdx == 0 ? 125 : 38;
            int totalH = 0;
            for (int i = 1; i <= lastNum; ++i) {
                char key[32]; put_3(put_s(key, prefix), i);
                const char* s = BLLang_Get(a->lang, key);
                if (!s) continue;
                float ry = 280.0f + (float)totalH - (float)a->scrollY;
                if (ry > -30.0f && ry < 320.0f) {
                    draw_label(a, 24, ry, 432, 24, s, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                }
                totalH += 24;
            }
            if (a->scrollY > totalH + 340) a->scrollY = 0;
            draw_back_hint(a);
            return;
        }

        case BLSCR_ABOUT: {
            // Exact gui/about.ui: yellow centered version label (y=54) + disclaimer textbox (y=88, h=170)
            const bool isP = (cv->dispW < cv->dispH);
            draw_bg_cover(a, "bl_gui_styleeditor", 0, 0, 480, 320);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 145);
            draw_bllabel(a, 0, 5, isP ? 360.0f : 240.0f, 40, tr(a, "about"), 0, BLTXT_LEFT, 12.0f, true, 255, 255, 255, 255);
            char verBuf[96];
            fmt_s(verBuf, (int)sizeof(verBuf), tr(a, "version"), "v0.52.0");
            draw_label(a, 24, isP ? 46.0f : 52.0f, 432, 28, verBuf, 0, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 0, 255);
            draw_paged_textbox(a, isP ? 24.0f : 30.0f, isP ? 78.0f : 86.0f, isP ? 432.0f : 420.0f, isP ? 194.0f : 170.0f,
                               tr(a, "disclaimer"), 0, BLTXT_CENTER, 0, BLTXT_SHADOW, false,
                               a->pageIdx, 255, 255, 255, 255);
            draw_back_hint(a);
            return;
        }

        case BLSCR_QUIT_CONFIRM: {
            BLMenuBg_Render(&a->bg, cv, a->tex, a->nowMs);
            BLC_DrawRect(cv, 0, 0, 480, 320, 0, 0, 0, 165);
            const char* opts[2] = { tr(a, "no"), tr(a, "yes") };
            if (cv->dispW < cv->dispH) {
                draw_label(a, 24, 72, 432, 76, tr(a, "exit_confirm"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_blmenu(a, 80, 174, 400, 108, opts, 2, a->sel, 2, 110.0f, true, true);
            } else {
                draw_label(a, 40, 80, 400, 48, tr(a, "exit_confirm"), 1, BLTXT_CENTER, 1, BLTXT_SHADOW, false, 255, 255, 255, 255);
                draw_blmenu(a, 130, 180, 350, 100, opts, 2, a->sel, 2, 140.0f, true, true);
            }
            return;
        }

        default: break;
    }
}
