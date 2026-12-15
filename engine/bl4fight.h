/* bl4fight - data-driven fighting core, a faithful re-implementation of the ORIGINAL krm::CFighter state machine
   (libdefault.so: UserControlUpdate / AIUpdate / DummyUpdate / BasicUpdate / FollowLink / TimeWindowCheck / InputSequenceCheck /
    InputStatusCheck / CheckConditions / DamageReceiveCheck / AttackDamage / ModifyHealth / IncreaseRage /
    UpdatePositionWithRootDisplacement (pos + root Z-rot) / FacingUpdate / GetActiveSetAnimation).
   All game data (animations, frame windows, impacts+damage, links with key sequences/conditions) is read from the exported original
   set files (tools/set_export.py -> data/(set).bset); root motion from data/anims.rt + engine/bl4rootrot.h.
   Pure C++98, integer only, no heap, no libc besides memcpy-free code. */
#ifndef BL4FIGHT_H
#define BL4FIGHT_H
#include "bl4.h"
#include "bl4fight_ids.h"
#include "bl4ai_ids.h"

struct BFAnimRec   { char name[32]; char clip[32]; s16 facing[2]; s16 counter[2]; s16 radius10, rage10, compl_, grab10; u16 cats; u8 pose, disable;
                     u16 gStart, nG, iStart, nI, uStart, nU; };                                                                /* 96 bytes */
struct BFGroupRec  { s16 start, end, link; u8 id, pad; };                                                                    /* 8  */
struct BFImpactRec { s16 start, end, damage, radius10; u8 body, dir, height, strength; u8 pad[4]; };                         /* 16 */
struct BFSndRec   { s16 frame, vol256; u16 sid, uniq; };                                                                    /* 8  : sound list entry (sid = global sound id, uniq = string id or 0xFFFF) */
struct BFLinkRec   { s16 from, fromGroup, to, time0, time1, linkFrame, entryFrame, blend; u8 inputReset, nCond, nUniq, pad0;
                     u8 seq[3][7]; u8 stat[3][9]; u8 cond[6]; u16 uniq[3]; };                                                /* 80 */

#define BF_MAXEV 32
#define BF_MAXANIM 256
#define BF_MAXLINK 512
#define BF_MAXREPLAY 96

struct BFReplayRec { s32 pos[2]; s16 yaw, anim; u32 tMs; u8 grabbed, blend, entryFrame, pad; }; /* CFighter replay keyframe (SetAnimation @ 0x1b79a4, incl. blend/entryFrame) */

struct BFSet {
    int nAnim, nLink, nStr;
    const BFAnimRec* anim; const BFGroupRec* grp; const BFImpactRec* imp; const u16* uniq; const BFLinkRec* link; const char* str;   /* str: nStr x 32 bytes */
    const BFSndRec* snd; const u16* sndRange; int nSnd;   /* per-animation sound lists (BSET v2): sndRange[2*anim] = first, [2*anim+1] = count */
    const u16* lstart; const u16* lidx;               /* per-animation link lists (file order), built in work buffer */
    int clip[BF_MAXANIM];                             /* clip index in anims.bla per animation (-1 = unknown) - filled by the app via BF_SetClips */
    const char* vClipName[BF_MAXANIM];                /* optional Animations.versions replacement clip name (NULL = use anim[a].clip) */
};
int  BF_SetWorkBytes(const u8* data, int len);                                  /* size of the work buffer BF_SetLoad needs, <0 = bad data */
int  BF_SetLoad(BFSet* s, const u8* data, int len, void* work, int workLen);    /* 0 = ok. data must be 4-aligned and stay alive */
int  BF_FindAnim(const BFSet* s, const char* name);                             /* -1 = none */
int  BF_FindStr(const BFSet* s, const char* str);

/* Animations.versions (original CAnimationDescr::FindAnmReplacement, resolved when the match is loaded): base clip, my_skeleton, opp_skeleton ("" = absent = matches), replacement clip */
struct BFVersionRow { const char* base; const char* mySkel; const char* oppSkel; const char* clip; };

struct BFEvent { u8 key, consumed; u32 t; };            /* key: BK_*; |0x80 = release event */
struct BFInput { BFEvent ev[BF_MAXEV]; int nEv; u32 held; };

/* clip info supplied by the app: number of frames and the root-motion track (s32 xyz, cm*4096 per frame; NULL if none) */
struct BFHooks { void* user; void (*clipInfo)(void* user, const BFSet* set, int anim, int* nFrames, const s32** root, int* nRoot);
                 void (*sound)(void* user, int slot, int sid, int vol256); };   /* sound: CFXManager::PlaySound/PlayVoice of an animation sound list entry (may be NULL) */

/* ---- AI: the original decision trees (ai tree files -> .bait, tools/ai_export.py) */
struct BAINode { u8 kind, cond, hasDiff, flags; s32 param; s32 diff[5]; u16 strParam, firstChild, nChild, firstAct; u16 nAct, defChild; s16 setState, name; u8 pad[4]; };   /* 48 */
struct BAITree { int nNodes, nChild, nAct, nStr, root; const BAINode* node; const u16* child; const u16* act; const char* str; };
int BAI_Load(BAITree* t, const u8* data, int len);                                  /* 0 = ok */
struct BFProfile { const char* name; int p16; };                                    /* character ai_profile entry (probability 16.16) */
#define BAI_STR 64                                                                   /* string slot of the .bait string table (longest name = 60 chars) */
struct BFAI { const BAITree* tree; char state[BAI_STR]; char lastAct[BAI_STR]; int level; u32 rng; const BFProfile* prof; int nProf; u32 lastEval; const BAINode* dec; };

struct BFFighter {
    BFSet setCopy;                                    /* private copy of the move set: the clip table differs per fighter (Animations.versions) */
    const BFSet* set;                                 /* own fighting set */
    const BFSet* curSet;                              /* ACTIVE fighting set = grabbed ? opp->set : set (CFighter::GetActiveSetAnimation @ 0x1b00d0) */
    u8 linkOk[BF_MAXLINK]; u8 animOk[BF_MAXANIM]; u8 tag[32];
    u8 oppTag[32]; u8 isCompl[BF_MAXANIM]; const char* const* uStr; int nU;   /* opponent's unique tags in MY set's string ids; animation is some attack's 'complementary'; own unique strings */
    int anim; u32 start; int total, frame, fp16;        /* current animation (index into curSet!), start time (ms), length (frames), current frame / 16.16 */
    int health, rage, mirror;                           /* 0..100 each. mirror: left/right and in/out swap (fighter faces screen-left) */
    s32 pos[2]; int yaw;                                /* cm 16.16 ; yaw in 1/1024 turn, model faces -y at yaw 0 */
    int curImp, nextImp, lastDamaged, hitFlag; u32 lastHitT, hitCombo;
    int pendLink, pendFrame;
    const s32* root; int nRoot; s32 rootPrev[3];
    const s16* rootRot; int nRootRot; int rootRotApplied; int rootBaseYaw; /* CFighter::UpdatePositionWithRootDisplacement (0x1b1934): root Z-rot + animStartRot*facingDelta */
    int oppRelDot;                                      /* CFighter::UpdateOppRelativeOrientation (0x1b10b0) */
    int grabbed;                                        /* CFighter[0x135]: 1 while playing complementary animation from opponent's set */
    u8  oppSkelLarge;                                   /* 1 if opponent skeleton == "large" (for m01_end_attack_01_forbigguy_camera) */
    u32 animSeq, animT0; int blend; int prevAnim, prevFrame, prevFp16; /* animSeq changes on every SetAnimation; blend = frames to cross-fade from prevAnim@prevFp16 */
    int curClip, prevClip; u32 standupReqMs;                    /* exact anims.bla clip index across multi-step/grab transitions + late-fall standup request timestamp */
    s32 animStartPos[2], oppStartPos[2];                /* exact anchor & opponent positions at SetAnimation (eliminates camera root-motion drift!) */
    int lastImpHeight, sameHeightCount, countedImpAnim; /* authentic gid_consecutive_attacks (consecutive attacks of same height) */
    int slot; int sndNext;                              /* sndNext: index of the next sound-list entry of the current animation (this[0x16d]) */
    int counterFlag;                                    /* CFighter[0x176]: set by SetAnimation when the animation is in category 'counter', consumed by the HUD (text 7 / 8) */
    int infHealth, infRage, immortal;                   /* Training mode flags: HP restore on idle (0x1b78a0), infinite Chi/Rage, inmortal_dummy clamp >= 1 HP */
    u16 disabledCats, padCats;                          /* TrainingSetStep disabled_categories bitmask (1 << BC_*) */
    s32 disp16, rad16, dmgMul16;                        /* displacementscale, radiusscale, damage multiplier in 16.16 (default 65536 = 1.0) */
    int statCounters, statSpecials, statEndMoves, statGrabs; /* per-match counts for TFightResults & Achievements */
    int statAttacks, statBlocks, statStuns;                  /* CBeatEmUpStats RegisterLastFightVariables counts */
    int aiOn; BFAI ai;                                  /* aiOn: the fighter is driven by a decision tree instead of keys */
    BFReplayRec rep[BF_MAXREPLAY]; int nRep, repIdx;    /* CFighter recorded fight replay keyframes */
};
/* ---- match / round flow: CBeatEmUpGame::Update + SetState (libdefault.so).  State numbers are the original ones. */
enum { BM_START = 0, BM_INTRO1 = 1, BM_INTRO2 = 2, BM_READY = 3, BM_FIGHT = 4, BM_TIMEUP = 5, BM_REPLAY = 6, BM_P1WIN = 7, BM_P2WIN = 8, BM_TRAIN = 9,
       BM_NONE = 10, BM_DRAW = 11, BM_VICT1 = 12, BM_VICT2 = 13, BM_IDLE = 14, BM_DONE = 15 };
/* in-game text events (CBeatEmUpGame::LaunchGameTextAnimation ids; picture = gui/images/gametext): 0 READY 1 FIGHT 2 YOU WIN 3 YOU LOSE 4 TIME IS UP 5 DRAW 6 PERFECT 9 GREAT */
enum { BT_READY = 0, BT_FIGHT = 1, BT_WIN = 2, BT_LOSE = 3, BT_TIMEUP = 4, BT_DRAW = 5, BT_PERFECT = 6, BT_GREAT = 9 };
struct BFMatchCfg { int toWin, timeSec; u8 intro1, intro2, victory1, victory2, readyText, resultText, infinite, loseOnTimeUp, isAttract; };   /* TMatchConfig: toWin (+0), timeSec (+0x14), loseOnTimeUp (+0x1d8 -> game+0x7e7), isAttract (CBruceLeeAttractMode 30s timeout) */
struct BFWorld {
    BFFighter f[2]; BFInput in[2]; BFHooks hooks; u32 now; u32 lastNow; int scheme;
    int ko;                                             /* slot of a fighter whose health reached 0 and who finished its defeat anim, -1 none */
    /* match flow (active only after BF_MatchStart) */
    int mActive, mState; u32 mT0;                       /* state, time the state was entered (ms) */
    int mWins[2], mPerfects[2], mGreats[2], mDraws, mRound; BFMatchCfg mCfg; int mHuman; /* round counter (0 = first round: intros), human slot (decides YOU WIN/LOSE text) or -1 */
    int mFightMs; int mTimeLeft; u32 mFightT0;          /* ms of fighting so far, seconds left */
    int mVisible[2];                                    /* SetVisible */
    int txt[4]; u32 txtT[4]; int nTxt;                  /* text events launched since the app last cleared nTxt */
    int fIntro[2][6], nIntro[2], fVic[2][6], nVic[2], fDef[2]; u32 mRng;   /* free animation indices (BF_SetFree) */
    int forceIntro[2], forceOutro[2];                   /* Dev Menu overrides: -1 = AUTO (RNG), else BFSet anim index */
    int devPreview, devPreviewHold, devSavedState; s32 devSavedPos[2][2]; int devSavedYaw[2];
    int mHealth0[2];                                    /* health at the start of the state (HUD) */
    u32 hitTime; int nHits;                              /* time of the last successful hit, number of hits so far (camera shake) */
    int mSkip;                                          /* ConsumeSkipEvent */
    u32 repStartMs, repEndMs, repT0;                    /* BM_REPLAY recording bounds and slow-motion playback epoch */
};

void BF_Init(BFWorld* w, int scheme, const BFHooks* hooks);
void BF_SetFighter(BFWorld* w, int slot, const BFSet* set, const char* const* uniques, int nUniques);
void BF_ApplyVersions(BFWorld* w, const BFVersionRow* tab, int nTab, const char* skel0, const char* skel1, int (*findClip)(void* user, const char* name), void* user);   /* call after both BF_SetFighter */
void BF_Start(BFWorld* w, u32 now, s32 x0, s32 y0, s32 x1, s32 y1);              /* both to 'idle', health 100, rage 0 */
void BF_PhysKey(BFWorld* w, int slot, int phys, int down, u32 now);            /* phys: BP_* below; applies the original key mirroring */
void BF_Update(BFWorld* w, u32 now);                                            /* sub-steps of <=16 ms so frame-exact windows are never skipped */
const BFSet* BF_ActiveSet(const BFFighter* f);                                  /* CFighter::GetActiveSetAnimation (0x1b00d0): opp->set while grabbed, else own set */
int  BF_IsBlocking(const BFFighter* f);
int  BF_AnimIn(const BFFighter* f, int cat);
enum { BP_LEFT = 0, BP_RIGHT, BP_UP, BP_DOWN, BP_A, BP_B, BP_C, BP_D, BP_F };
int  BF_Atan2(s32 y, s32 x);                                                    /* result 1/1024 turn 0..1023 (x,y any scale) */
void BF_ClearInput(BFWorld* w, int slot);
void BF_SoundMask(const BFFighter* f, u8* mask, int nBytes);                   /* sets bit sid for every sound this fighter can play (unique filter applied) */
void BF_SetFree(BFWorld* w, int slot, const char* const* intro, int nIntro, const char* const* victory, int nVictory, const char* defeat);  /* free animations of a character */
void BF_MatchStart(BFWorld* w, u32 now, const BFMatchCfg* cfg, int humanSlot);   /* fresh match: wins 0-0, first round */
int  BF_MatchRoundOver(const BFWorld* w);                                       /* state 'done' (0xf): the caller decides: BF_MatchNextRound or end */
void BF_MatchNextRound(BFWorld* w, u32 now);                                    /* CBeatEmUpGame::RestartValues */
int  BF_MatchWinner(const BFWorld* w);                                          /* -1 none yet, 0/1 slot that reached the target wins, 2 = nobody (draw) */
void BF_SetAI(BFWorld* w, int slot, const BAITree* tree, const BFProfile* prof, int nProf, int level);   /* level 0..4 (difficulty) ; tree==0 -> human */
void BF_ForceAnim(BFWorld* w, int slot, const char* animName, u32 now);                                 /* TrainingSetStep dummy_start_anim */
void BF_PlayIntroNow(BFWorld* w, int slot, int animIdx, u32 now);                                       /* Dev Menu live Intro preview with camera (returns to fight) */
void BF_PlayOutroNow(BFWorld* w, int slot, int animIdx, u32 now);                                       /* Dev Menu live Outro preview with camera (returns to fight) */
void BF_SetDevPreviewHold(BFWorld* w, int hold);                                                        /* 1 = hold preview frame at end while Dev Menu stays open */
void BF_EndDevPreview(BFWorld* w, u32 now);                                                             /* cleanly exit an active Dev Menu preview back to BM_FIGHT */
void BF_StartReplay(BFWorld* w, u32 now);                                                               /* CBeatEmUpGame::SetState(6) - 0.5x slow-motion 3D replay */
void BF_UpdateReplay(BFWorld* w, u32 now);                                                              /* CFighter::SetReplayCurrentTime + BasicUpdate at 0.5x */
#endif
