// bl4app.h - Complete authentic original GUI screen engine & all game modes for Bruce Lee Dragon Warrior (v0.16.0).
// Data-driven from data/gui.bgui (128 .ui files), data/Lang*.blang (EN/VI/ID), data/guitex.bgt (325 lossless textures),
// inc/bl_meta.h, inc/bl_story.h, inc/bl_extras.h.
// 100% verified against libdefault.so (CBruceLeeStoryMode, CStoryModeMap, CUnlocker, CStyleEditor, CBruceLeeTrainingMode,
// CBruceLeeArcadeMode, CBruceLeeSurvivalMode, CBruceLeeTimeAttackMode, CBruceLeeVersusMode).
// C++98, zero STL, zero libc, zero Symbian dependencies.
#ifndef BL4APP_H
#define BL4APP_H

#include "bl4canvas.h"
#include "bl4guitex.h"
#include "bl4guires.h"
#include "bl4lang.h"
#include "bl4menubg.h"
#include "bl4font.h"

// Logical navigation keys (mapped by Symbian container or PC test)
enum BLNavKey {
    BLKEY_NONE = 0,
    BLKEY_UP,
    BLKEY_DOWN,
    BLKEY_LEFT,
    BLKEY_RIGHT,
    BLKEY_OK,       // Center / OK / Enter / 5 / Left Softkey
    BLKEY_BACK,     // Right Softkey / Backspace / Escape
    BLKEY_PAUSE     // Pause during gameplay
};

// Supported languages (default = English)
enum BLLangId {
    BLLANG_EN = 0,  // English (default)
    BLLANG_VI = 1,  // Vietnamese with full diacritics
    BLLANG_ID = 2,  // Bahasa Indonesia
    BLLANG_COUNT = 3
};

// Remappable combat actions (authentic Android 2-button Profile 0: 4-way movement + Punch + Kick; Hold Down + Punch/Kick = Low Attacks)
enum BLBindAct {
    BLACT_UP = 0,
    BLACT_DOWN = 1,
    BLACT_LEFT = 2,
    BLACT_RIGHT = 3,
    BLACT_PUNCH = 4, // Punch (BP_A, Android vkey 'a', default '5')
    BLACT_KICK = 5,  // Kick  (BP_B, Android vkey 'b', default '*')
    BLACT_COUNT = 6,
    BLACT_STORAGE = 8, // fixed keyMap[] slot count in BLProfile for binary save.bin compatibility
    // Aliases for readability & test compatibility
    BLACT_HP = BLACT_PUNCH,
    BLACT_HK = BLACT_KICK
};

// Portable key codes for BLProfile::keyMap[] (ASCII '0'..'9', '*', '#', 'A'..'Z', plus special keys below)
enum BLKeyCode {
    BLKC_NONE  = 0,
    BLKC_UP    = 200,
    BLKC_DOWN  = 201,
    BLKC_LEFT  = 202,
    BLKC_RIGHT = 203,
    BLKC_OK    = 204,
    BLKC_LSK   = 205,
    BLKC_SPACE = 206
};

// Game modes (original Play Menu order + Attract Mode demo)
enum BLGameMode {
    BLMODE_NONE = 0,
    BLMODE_STORY,
    BLMODE_ARCADE,
    BLMODE_TIMEATTACK,
    BLMODE_VERSUS,
    BLMODE_SURVIVAL,
    BLMODE_TRAINING,
    BLMODE_ATTRACT
};

// Active application screen state (mirrors game.states)
enum BLScreen {
    BLSCR_LOGO_DLE = 0,
    BLSCR_LOGO_IG,
    BLSCR_LOGO_BLF,
    BLSCR_LOGO_UNIV,
    BLSCR_TITLE,
    BLSCR_MAINMENU,
    BLSCR_PLAYMENU,
    BLSCR_MODE_CONFIG,            // arcadeconfig / versusconfig / survivalconfig / timeattackconfig / freetrainingconfig
    BLSCR_SELECT_FIGHTER,         // selectfighter.ui (P1)
    BLSCR_SELECT_OPPONENT,        // selectopponent.ui (P2 in Versus/Training)
    BLSCR_SELECT_SCENERY,         // selectscenery.ui (Versus/Training)
    BLSCR_COMBAT_SETTINGS,        // arcadesettings / versussettings / survivalsettings / timeattacksettings
    BLSCR_FIGHT_PREVIEW,          // fightpreview.ui + loadingtip.ui (VS screen)
    BLSCR_FIGHTING,               // Active 3D gameplay (rendered by bl4 + bl4fight + bl4cps)
    BLSCR_PAUSE,                  // pause.ui / storypause.ui / trainingpause.ui
    BLSCR_COMMAND_LIST,           // commandlist.ui (per-fighter + Style Editor filtered + PUA icons)
    BLSCR_FIGHT_STATS,            // arcadereplaystats.ui / survivalreplaystats.ui / timeattackreplaystats.ui
    BLSCR_MODE_RESULTS,           // arcaderesults / versusresults / survivalresults / timeattackresults
    BLSCR_RETRY_ASK,              // retryask.ui / versusretrymenu.ui
    BLSCR_SETTINGS,               // settings.ui [Audio, Graphics, Languages, Controls]
    BLSCR_SETTINGS_AUDIO,         // settingsaudio.ui
    BLSCR_SETTINGS_GRAPHICS,      // 8 fine-grained graphics quality presets (L1 Max FPS .. L8 Ultra 1024) + Shadows toggle
    BLSCR_SETTINGS_LANG,          // settingslanguage.ui [English, Tiếng Việt, Bahasa Indonesia]
    BLSCR_SETTINGS_CONTROLS,      // settingscontrols.ui (full key remapping + Reset Default)
    BLSCR_PLAYER_PROFILE,         // playerprofile.ui [Achievements, Statistics, Art, Fighters]
    BLSCR_STATS,                  // stats1 / stats2 / stats3 (3 pages)
    BLSCR_FIGHTER_GALLERY_SELECT, // fightergalleryselect.ui (10 unique fighters 5x2 grid)
    BLSCR_FIGHTER_GALLERY,        // fightergalleryprofile.ui
    BLSCR_ACHIEVEMENTS,           // achievementstable.ui (38 achievements, paginated)
    BLSCR_ACHV_POPUP,             // achievementreached.ui
    BLSCR_UNLOCK_POPUP,           // unlock.ui (all 5 CUnlocker item types)
    BLSCR_LEVEL_UP,               // levelup.ui (Story Level Up toast)
    BLSCR_ART_GALLERY,            // artpicture.ui (unlocked artworks slider)
    BLSCR_TRAINING_ROOT,          // trainingmenu.ui [Training, Style Editor]
    BLSCR_TRAINING_MENU,          // selecttraining.ui [Free Training + 6 Guided Lessons]
    BLSCR_TRAINING_INTRO,         // trainingintroduction.ui
    BLSCR_STYLE_EDITOR,           // styleeditor.ui / storystyleeditor.ui
    BLSCR_STYLE_HELP,             // styleeditorhelp.ui
    BLSCR_STYLE_SUBCAT,           // stylespecial.ui / stylegrabs.ui
    BLSCR_STYLE_PICK,             // styleselectfighter.ui (move picker with locked icons & PUA inputs)
    BLSCR_CONFIRM_RESET_STYLE,    // confirmresetstyle.ui
    BLSCR_CREDITS_SELECT,         // creditsselect.ui
    BLSCR_CREDITS_ROLL,           // creditsdle.ui / creditsindiagames.ui
    BLSCR_ABOUT,                  // about.ui
    BLSCR_QUIT_CONFIRM,           // quitconfirm.ui
    BLSCR_CONFIRM_MAINMENU,       // confirmbacktomainmenu.ui / confirmbacktomap.ui
    // ---- Authentic Story Mode screens ----
    BLSCR_STORY_CONTINUE,         // storycontinue.ui [New Story, Continue Story]
    BLSCR_STORY_NEW_SELECT,       // gui/zdk/storynewselect.ui (3 slots + Easy/Medium/Hard + FIGHT!)
    BLSCR_STORY_LOAD_SELECT,      // gui/zdk/storycontinueselect.ui (3 slots + FIGHT!)
    BLSCR_STORY_SLOT_EMPTY,       // slotisempty.ui
    BLSCR_STORY_OVERWRITE,        // confirmoverwriteslot.ui
    BLSCR_STORY_MAP,              // storymap.ui (bl_gui_backgrond_map + 5 icon types + 4-way spatial nav)
    BLSCR_STORY_EVENT_DETAILS,    // story/versus/arcade/survival/timeattack event details dialog
    BLSCR_STORY_PROFILE,          // storyplayerprofile.ui [Style Editor, Achievements, Statistics, Art, Fighters]
    BLSCR_STORY_PICTURE,          // storypicture.ui (4-layer 750ms animated comic panel + pagination)
    BLSCR_STORY_SUMMARY           // eventsummary.ui (Accumulated Score + Completion Bonus = Final XP)
};

// Host match request passed from BLApp -> CBruceContainer
struct BLMatchReq {
    int p1ListIdx;          // 0..14 (characters.list index)
    int p2ListIdx;          // 0..14
    int sceneryIdx;         // 0..9  (sceneries.list index)
    int roundsToWin;        // 1..4  (GetNumRoundsFromSetting)
    int timeSec;            // 30, 60, 90, 0 (=infinite)
    int aiLevel;            // 0..4  (difficulty)
    int p2AiMode;           // 1=standard, 2=counteria, 3=Default, 4=dummy, 5=train_stand, 6=train_attack, 7=train_stun, 8=standard_mancos
    int p1StartHealth;      // 1..100 (Survival carry-over & Story player_starting_health)
    int isTraining;         // 1 = infinite health regeneration on idle in training
    int isAttract;          // 1 = CBruceLeeAttractMode AI-vs-AI 30s title demo (no HUD/intros, any key exits)
    int winOnLose;          // Story event win_on_lose flag (s_master_2, s_master_3)
    int p1InfRage;          // Story player_infinite_rage (s_master_4)
    int oppInfRage;         // Story opponent_infinite_rage (s_master_4)
    int timeAttackLimitSec; // >0 in Story Time Attack (cumulative time limit across opponents)
    int timeAttackElapsedMs;// ms already spent on earlier opponents in this Time Attack
    int hudStageNum;        // >0 in Arcade / Story Arcade -> bottom "STAGE %d"
    int hudSurvivalWins;    // >=0 in Survival / Story Survival -> bottom "WINS: %d" (-1 = hidden)
    int hudShowTimer;       // 1 in Time Attack / Story Time Attack -> bottom "MM:SS.CC"
    int trainLesson;        // -1 = not guided lesson; 0 = free training; 1..6 = guided lesson index
    int useCustomStyle;     // 1 = override P1 uniques with customUniques[0..7]
    const char* customUniques[8]; // [0]="brucelee", [1..7]=selected special/grab/endmove tags
};

struct BLFightResult {
    int playerWon;
    int healthRemaining; // 0..100
    int counters;
    int specialMoves;
    int endingMoves;
    int grabs;
    int perfects;
    int greats;
    int draws;
    int attacks;
    int blocks;
    int stuns;
    int matchMillis;
};

// Authentic Story Mode save slot (3 slots in CBruceLeeStoryMode)
struct BLStorySlot {
    unsigned char used;
    unsigned char difficulty;    // 0=Easy, 1=Medium, 2=Hard
    unsigned char chapter;       // 0..4 (Chapter 1..5)
    unsigned char finished;      // 1 after Chapter 5 completed
    unsigned char creditsPlayed; // 1 after end-of-story credits rolled
    unsigned char level;         // 1..50
    short curEvent;              // -1 on map, else chapter-local event index (mid-event resume)
    short curSub;                // subevent index inside curEvent
    short curSubFight;           // fight index inside multi-fight subevent
    int exp;
    int eventAccScore;
    int eventTimeMs;
    unsigned int completedMask;  // chapter-local completed event bitmask
    unsigned char queue[16];     // side-event rotation queue (first 2 playable shown on map)
    unsigned char qCount;
    unsigned char pad[3];
};

// Persistent player profile & settings (saved to save.bin, magic 'BLP6' = 0x36504C42u)
struct BLProfile {
    unsigned magic;              // 'BLP6' (0x36504C42u); BLApp_Init cleanly migrates 'BLP1'..'BLP5'
    int soundVol;                // 0..10 (default 5)
    int musicVol;                // 0..10 (default 5)
    int arcadeRounds;            // 0..3 -> 1/2/3/4 rounds to win
    int arcadeTime;              // 0..3 -> 30/60/90/0
    int arcadeDiff;              // 0..2 -> Easy/Med/Hard
    int versusRounds;            // 0..3
    int versusTime;              // 0..3
    int versusDiff;              // 0..2
    int survivalTime;            // 0..3
    int survivalDiff;            // 0..2
    int timeAttackDiff;          // 0..2
    // Statistics & high scores
    int topArcadeScore;
    int topVersusScore;
    int topSurvivalWins;
    int bestTimeAttackMs;
    int totalFights;
    int totalWins;
    int totalLosses;
    int totalPerfects;
    int totalCounters;
    // Story summary stats (best XP across slots)
    int storyChapter;
    int storyExp;
    unsigned char storyCompleted[64];
    // Localization, controls, Style Editor, Achievements
    int language;                // BLLangId (default 0 = English)
    int keyMap[BLACT_STORAGE];   // Android 2-btn defaults: '2','8','4','6', '5','*', 0,0 (slots 6..7=0 marks 2-btn layout)
    int stylePick[7];            // selected move index within each of the 7 Style Editor slots
    int totalGrabs;
    int totalGreats;
    int totalSpecials;
    int totalEndMoves;
    int totalVersusWins;
    unsigned char achvUnlocked[40]; // 38 original achievements
    unsigned char unlockDone[44];   // legacy EXP unlock flags (synced with unlockedIds)
    unsigned char unlockAllFlag;    // Dev Menu "Unlock All" flag
    unsigned char gfxPreset;        // 0 = default (1: L1 Max FPS E72), 1..8 = Graphics Level 1..8
    unsigned char hwVol;            // 0 = default (10/10), 1..11 = hardware volume step 0..10 (side rocker)
    unsigned char shadowOpt;        // 0/1 = OFF (default), 2 = ON
    // ---- v0.16.0 ('BLP3') additions ----
    BLStorySlot storySlots[3];
    int activeSlot;              // 0..2
    int newStoryDiff;            // 0..2
    int completedSideEvents;     // total completed Story side events (achv_events_5/10/25)
    unsigned char unlockedIds[120]; // unified 117-ID CUnlocker bitmap (0..116)
    // ---- v0.17.0 ('BLP4') full CBeatEmUpStats additions ----
    int curWinStreak;
    int maxWinStreak;
    int totalDraws;
    int totalAttacks;
    int totalBlocks;
    int totalStuns;
    // ---- v0.49.0 ('BLP5') independent CPS & SceneAnim graphics toggles ----
    unsigned char cpsOpt;        // 0/1 = OFF (default), 2 = ON
    unsigned char sceneAnimOpt;  // 0/1 = OFF (default), 2 = ON
    unsigned char padV49[2];
    // ---- v0.50.0 ('BLP6') persistent Dev Menu Intro & Outro selection per slot & character ----
    unsigned char devIntro[2][15]; // 0 = AUTO (RNG), 1..nIntro = fixed intro for [slot][charIdx]
    unsigned char devOutro[2][15]; // 0 = AUTO (RNG), 1..K_NUM_ALL_OUTROS = fixed outro for [slot][charIdx]
};

struct BLAppCallbacks {
    void* user;
    void (*playMusic)(void* user, const char* trackStem);
    void (*playSfx)(void* user, int sfxIndex);
    void (*setAudio)(void* user, int sfxVol256, int musVol256);
    void (*setLanguage)(void* user, int langId); // reloads .blang and updates app->lang
    void (*setGraphics)(void* user, int preset1to8); // applies 8-tier graphics preset (1..8)
    void (*setShadows)(void* user, int shadowOpt);   // applies independent shadows toggle (1=OFF, 2=ON)
    void (*setCps)(void* user, int cpsOpt);          // applies independent hair/belt CPS toggle (1=OFF, 2=ON)
    void (*setSceneAnim)(void* user, int animOpt);   // applies independent scene animation toggle (1=OFF, 2=ON)
    void (*startFight)(void* user, const BLMatchReq* req);
    void (*resumeFight)(void* user);
    void (*restartFight)(void* user);
    void (*abortFight)(void* user);
    void (*openDevMenu)(void* user);
    void (*saveProfile)(void* user, const BLProfile* prof);
    void (*quitApp)(void* user);
};

struct BLApp {
    BLCanvas*     cv;
    BLGuiTexPack* tex;
    const BLGuiRes*  gui;
    const BLLang*    lang;
    BLAppCallbacks cb;
    BLMenuBg      bg;
    BLProfile     prof;

    BLScreen      screen;
    BLScreen      afterPopupScreen;
    int           afterPopupSel;
    int           afterPopupResumeStory; // 1 = resume story_play_subevent / story_launch_state after popups
    BLGameMode    mode;
    unsigned      screenT0;
    unsigned      nowMs;
    unsigned      rng;

    // Navigation & selection state
    int sel;
    int subSel;
    int scrollY;
    int pageIdx;
    int creditsIdx;
    int fromPause;
    int fromStoryProfile; // 1 when Profile/Style/Stats/Art/Fighters opened from Story Map
    int fromStyleEditor;  // 1 when Training launched via Style Editor -> Try
    int confirmBackToMap; // 1 when BLSCR_CONFIRM_MAINMENU is confirmbacktomap.ui
    int waitingKey;       // 1 while waiting for a raw key press in BLSCR_SETTINGS_CONTROLS

    // Active mode config & progression
    int p1Char;           // 0..14
    int p2Char;           // 0..14
    int scenery;          // 0..9
    int trainAiMode;      // 0=Stand, 1=Attack, 2=Stun, 3=Standard
    int trainLesson;      // 0=Free, 1..6=Guided Lessons
    int oppSeq[15];
    int scnSeq[10];
    int fightIdx;
    int modeScore;
    int lastFightScore;
    int lastBaseScore;
    int lastCompletionBonus;
    int lastTimeLeftSec;
    int survivalHp;
    int totalTimeMs;
    BLFightResult lastRes;
    char loadingTipKey[32];

    // Style Editor navigation
    int styleCat;         // 0=special, 1=grabs, 2=endmove
    int styleSlot;        // 0..6
    int stylePreviewFull; // 1 = styleeditorselectfighterhidden (hide UI to watch 3D Bruce Lee clearly)
    int newRecord;        // 1 = new_record_flag on BLSCR_MODE_RESULTS
    int hasLive3dBg;      // set by host container when live 3D Replay or Style Editor Bruce is rendered into framebuffer

    // Pending unlock / achievement / level-up / story-credits queues
    int achvQueue[32];
    int achvQHead, achvQTail;
    int unlQueue[32];     // stores unified CUnlocker IDs 0..116
    int unlQHead, unlQTail;
    int levelUpPending;
    int storyCreditsPending;

    // Story UI transient state
    int storyMapSel;      // chapter-local event idx, or evCount == Bruce portrait profile button
    int storySlotCursor;  // 0..2 on storynewselect / storycontinueselect
    int storyNewFocus;    // 0=slots, 1=difficulty, 2=FIGHT!
    int storyPendingSlot; // slot awaiting overwrite confirm

    // Fight Preview (VS screen) smooth slide & guaranteed full-portrait frame state
    int vsStage;          // 0=entered, 1=loaded+sliding, 2=full portrait presented, 3=snap full then launch, 4=launch next tick
    unsigned vsSlideT0;   // timestamp captured AFTER first VS texture decode finishes

    char curMusic[64];
};

void BLApp_Init(BLApp* a, BLCanvas* cv, BLGuiTexPack* tex, const BLGuiRes* gui, const BLLang* lang,
                const BLAppCallbacks* cb, const void* savedData, int savedLen, unsigned nowMs);
void BLApp_DefaultProfile(BLProfile* p);
void BLApp_DefaultKeyMap(int keyMap[BLACT_STORAGE]);
const char* BLApp_KeyName(int kc);
void BLApp_Update(BLApp* a, unsigned nowMs);
void BLApp_Render(BLApp* a);
void BLApp_OnKey(BLApp* a, BLNavKey key);
// Returns 1 if BLApp consumed the raw key (used during key rebinding in Settings -> Controls)
int  BLApp_OnRawKey(BLApp* a, int keyCode);
void BLApp_OnPauseRequest(BLApp* a);
void BLApp_OnMatchFinished(BLApp* a, const BLFightResult* res);
void BLApp_OnTrainingLessonFinished(BLApp* a);
void BLApp_UnlockAll(BLApp* a);

// Unified CUnlocker query helpers
int  BLApp_IsFighterUnlocked(const BLApp* a, int charIdx);
int  BLApp_IsSceneryUnlocked(const BLApp* a, int scnIdx);
int  BLApp_IsProfileUnlocked(const BLApp* a, int profIdx);
int  BLApp_IsStyleMoveUnlocked(const BLApp* a, int moveIdx);
int  BLApp_IsArtUnlocked(const BLApp* a, int artIdx);

int  BLApp_RoundsFromSetting(int v);
int  BLApp_TimeFromSetting(int v);

// Dynamic remapped physical keycap renderer (replaces PUA touch icons U+E000..U+E007 with prof->keyMap[], keeps U+E008 blue Chi icon)
void BLApp_DrawKeySeq(BLCanvas* cv, const BLProfile* prof, const char* puaSeq, int hasHold, int chiBars,
                      const char* holdWord, float x, float y, float w, float h, int align);
// Query live 3D background states for host container (Style Editor 3D Bruce preview & post-fight BM_REPLAY)
int  BLApp_GetStylePreviewAnim(const BLApp* a, char* outAnim, int cap);
int  BLApp_WantsReplayBg(const BLApp* a);

#endif
