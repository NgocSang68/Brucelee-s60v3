// BruceContainer.h - v0.18.0: Nokia E72 / S60v3 FP2 complete authentic port of Bruce Lee: Dragon Warrior
// Authentic Story Mode (3 slots, auto-launch prologues, 2-side-event queue, 5 map icon types, 49 unlock subevents),
// Unified 117-ID CUnlocker, Live 3D Style Editor Preview + Dynamic Mapped Keycaps, Post-Fight 0.5x 3D Replay,
// Attract Mode, Guided Training, EN/VI/ID localization, Remappable Controls, Dev Menu + Free Look + bl4 3D + CPS.
#ifndef BRUCECONTAINER_H
#define BRUCECONTAINER_H
#include <coecntrl.h>
#include <e32std.h>
#include <f32file.h>
#include <w32std.h>
#include "bl4.h"
#include "bl4cps.h"
#include "bl4fight.h"
#include "bl4cam.h"
#include "bl4gtext.h"
#include "bl4app.h"

class CIdle;
class CBruceScreen;
class CBruceAudio;

class CBruceContainer : public CCoeControl
    {
public:
    static CBruceContainer* NewL(const TRect& aRect);
    ~CBruceContainer();
    TKeyResponse OfferKeyEventL(const TKeyEvent& aKeyEvent, TEventCode aType);
    void SetPaused(TBool aPaused);
    void AdjustMasterVolume(TInt aDelta);
    void HandleScreenResize(const TRect& aRect);
private:
    void ConfigureScreen(const TRect& aRect);
    void RebuildHudPack();
    void ConstructL(const TRect& aRect);
    void Draw(const TRect& aRect) const;
    static TInt TickCb(TAny* aPtr);
    void TickL();
    void PerformQuitL();

    // Startup, localization & profile persistence
    TInt LoadGuiResources();
    TInt LoadLanguage(TInt aLangId);
    TInt LoadProfileRaw(TUint8* aDst, TInt aMaxLen);
    void SaveProfile(const BLProfile& aProf);

    // Fight asset loading & match lifecycle
    TInt EnsureFightCoreLoaded();
    TInt LoadAnimDir();
    TInt LoadFightTables();
    TInt LoadArena(TInt aIdx);
    TInt LoadFighter(TInt aSlot, TInt aCharIdx);
    void FreeSceneMem();
    void FreeModelMem(TInt aSlot);
    TInt SelectClip(TInt aSlot, TInt aIdx);
    TUint8* GetCachedClip(TInt aIdx, TInt& aErr);
    void FlushAnimCache();
    void SetupFighters();
    void ApplyModes();
    void StartFightMatch(const BLMatchReq& aReq);
    void AbortFightMatch();
    void Render3dFightScene(TInt aDt, TBool aReplayMode);
    TInt EnsureStyle3dLoaded();
    void UnloadStyle3d();
    void RenderStyle3d(const char* aAnimName, TInt aDtMs);
    void ApplyAnimChanges();
    void MakePose(TInt aSlot);
    void UpdateCamera(TInt aDt);
    TBool AnimCamera(TInt aEye[3], TInt aTgt[3], TInt& aFocal);
    void SetupAudio();
    void UpdateTexts();
    void HudReset(TInt aP1Health);
    void HudUpdate(TInt aDtMs);
    void DrawHud(TUint32* aFb);
    void DrawHud16(TUint16* aFb16);
    void DrawModeHudText();
    void DrawTexts(TUint32* aFb);
    void DrawTexts16(TUint16* aFb16);
    void Expand16To32();
    void Present(TUint8* aDst, TInt aMode, TInt aPitch);
    void Present16(TUint8* aDst, TInt aMode, TInt aPitch);

    // Guided Training Lessons
    void ApplyTrainingStep();
    void UpdateTrainingLesson(TInt aDtMs);
    void DrawTrainingBanner();

    // Dev Menu, Free Look & FPS/Stats Info Overlay
    void EnterFightPause();
    void OpenDevMenu();
    void CloseDevMenu();
    void DevAdjust(TInt aItem, TInt aDir);
    void DevKey(TInt aNav);
    TInt DevOutroCount(TInt aSlot) const;
    const char* DevOutroName(TInt aSlot, TInt aIdx) const;
    void SyncDevIntroOutroFromProfile(TInt aSlot);
    void SaveDevIntroOutroToProfile(TInt aSlot);
    void StartDevPreview(TInt aSlot, TInt aKind, TBool aKeepDevOpen);
    void ApplyDevOverrides();
    void SetQuality(TInt aQ);
    void ApplyGraphicsLevel(TInt aLevel, TBool aReloadArena);
    void ApplyShadowsOpt(TInt aShadowOpt);
    void ApplyCpsOpt(TInt aCpsOpt);
    void ApplySceneAnimOpt(TInt aSceneAnimOpt);
    void DrawDevMenu();
    void DrawInfoOverlay();
    void DrawFreeLookHint();
    void DrawVolumeOsd();

    // Hands-free Automatic E72 Real-Hardware Benchmark Suite (writes E:\Data\BruceLee\e72_bench.txt)
    void StartAutoBench();
    void StopAutoBench(TBool aAborted);
    void RunBenchMicro();
    void BeginBenchStep(TInt aStepIdx);
    void FinishBenchStep();
    void DrawBenchOverlay();
    TBool BenchWriteText(const char* aText, TBool aCreateNew);

    // Input (remappable combat keys + E72 QWERTY + D-pad + S60v3 Softkeys)
    TInt MapKeyToFightPhys(TInt aKc) const;
    void GameKey(TInt aPhys, TBool aDown);
    void PulseGameKey(TInt aPhys);
    void ReleaseGameKeys();
    void StartLoop();
    void StopLoop();

    // Callbacks from bl4fight / bl4guitex / bl4app
    void ClipInfo(const BFSet* aSet, TInt aAnim, TInt* aNF, const TInt** aRoot, TInt* aNRoot);
    static int  FindClipCb(void* aUser, const char* aName);
    static void ClipInfoCb(void* aUser, const BFSet* aSet, int aAnim, int* aNF, const s32** aRoot, int* aNRoot);
    static void SoundCb(void* aUser, int aSlot, int aSid, int aVol);
    static void* AppAlloc(void* aUser, unsigned aBytes);
    static void  AppFree(void* aUser, void* aPtr);
    static int   GuiTexRead(void* aUser, unsigned aOff, unsigned char* aDst, unsigned aLen);
    static void  AppPlayMusic(void* aUser, const char* aStem);
    static void  AppPlaySfx(void* aUser, int aSid);
    static void  AppSetAudio(void* aUser, int aSfx256, int aMus256);
    static void  AppSetLanguage(void* aUser, int aLangId);
    static void  AppSetGraphics(void* aUser, int aLevel);
    static void  AppSetShadows(void* aUser, int aShadowOpt);
    static void  AppSetCps(void* aUser, int aCpsOpt);
    static void  AppSetSceneAnim(void* aUser, int aSceneAnimOpt);
    static void  AppStartFight(void* aUser, const BLMatchReq* aReq);
    static void  AppResumeFight(void* aUser);
    static void  AppRestartFight(void* aUser);
    static void  AppAbortFight(void* aUser);
    static void  AppOpenDevMenu(void* aUser);
    static void  AppSaveProfile(void* aUser, const BLProfile* aProf);
    static void  AppQuit(void* aUser);

private:
    enum TState { ELoading, ERun, EError };
    CIdle*        iIdle;
    CBruceScreen* iScreen;
    TState        iState;
    TInt          iErr;
    TBool         iPaused;
    TBool         iQuitRequested;
    TBool         iExiting;

    // Auto-Fit Screen Engine: physical display (iDispW x iDispH) vs internal 76,800-px render buffer (320x240 or 240x320)
    enum TBlitMode { EBlit1to1 = 0, EBlit2x = 1, EBlitLut = 2 };
    TInt          iDispW;
    TInt          iDispH;
    TInt          iRenderW;
    TInt          iRenderH;
    TBlitMode     iBlitMode;
    TUint16*      iBlitXMap;      // precomputed xMap[iDispW] for EBlitLut (0 div during Present!)
    TUint16*      iBlitYMap;      // precomputed yMap[iDispH] for EBlitLut

    // 76,800-pixel (320x240 landscape or 240x320 portrait) render, depth, static scene cache, and pause snapshot buffers
    TUint32*      iFb;            // iRenderW x iRenderH active render target (XRGB or 16-bit RGB565 in lower half)
    TUint16*      iZb;            // iRenderW x iRenderH depth buffer
    TUint32*      iBgFb;          // static arena color cache (bit-exact when camera is steady)
    TUint16*      iBgZb;          // static arena depth cache
    TUint32*      iPauseFb;       // frozen 3D fight frame shown behind translucent Pause UI
    const TUint32* iPresentSrc;
    TBool         iFrameIs16;     // ETrue when iFb currently holds native 16-bit RGB565 pixels (L1..L6)
    TBool         iBgValid;
    TInt          iLastKey[16];
    TInt          iStable;

    // GUI & Game Mode engine (bl4app + bl4canvas + bl4guitex streaming)
    RFs           iGuiFs;
    RFile         iGuiTexF;
    TBool         iGuiTexOpen;
    TUint8*       iGuiBuf;
    TUint8*       iLangBuf;
    TInt          iCurLangId;
    TUint8*       iFontBuf[3];
    TUint32*      iFontEnt[3];
    BLFont        iFonts[3];
    BLFontBank    iFontBank;
    BLGuiRes      iGuiRes;
    BLLang        iLang;
    BLGuiTexPack  iGuiTex;
    BLCanvas      iCanvas;
    BLApp         iApp;

    // Fight assets & simulation
    TBool         iFightCoreLoaded;
    TBool         iFightActive;
    TBool         iFightPaused;
    TBool         iReplayBgActive;
    TBool         iStyle3dActive;
    char          iStyleAnimName[40];
    TInt          iStyleFrame16;
    TInt          iStyleClipIdx;
    TBool         iHasPendingReq;
    BLMatchReq    iPendingReq;
    BLMatchReq    iActiveReq;

    RChunk        iSceneChunk;    // Symbian local RChunk: returns 100% of 6-11 MB arena RAM to OS immediately (zero RHeap fragmentation!)
    TBool         iSceneChunkOpen;
    TUint8*       iSceneData;     // allocated on-demand for active arena ONLY; freed in AbortFightMatch()
    TInt          iSceneCap;
    TInt          iArena;
    TInt          iGfxLevel;          // 1..8 fine-grained graphics preset
    TInt          iArenaMaxTex;       // 512 (L1..L7) or 1024 (L8 Ultra)
    TInt          iLoadedArenaMaxTex; // texture cap of currently loaded arena
    TBool         iHasAnim;
    BL4Scene      iScene;

    RChunk        iModelChunk[2]; // Symbian local RChunk per fighter model (zero RHeap fragmentation on fighter swaps!)
    TBool         iModelChunkOpen[2];
    TUint8*       iModelData[2];
    TUint16*      iModelDif565[2]; // 4x4-tiled <=256px RGB565 diffuse pyramid per fighter (L1 turbo cache path)
    TInt          iCharIdx[2];
    BL4Model      iModel[2];
    BL4Pose       iPose[2];
    BL4Pose       iBlendPose;
    BL4CPSRig     iCps[2];        // CConstrainedParticleSystem hair/sash/beard physics
    BL4Ctx        iCtx;

    BL4AnimPack   iPack;
    TUint8*       iAnimHdr;
    TBool         iAnimOk;
    RFile         iAnimF;
    TBool         iAnimFileOpen;
    enum { KAnimCacheSlots = 32, KAnimCacheMaxBytes = 1536 * 1024 };
    struct TAnimCacheSlot { TInt clipIdx; TUint8* data; TInt size; TUint32 stamp; };
    TAnimCacheSlot iAnimCache[KAnimCacheSlots];
    TInt          iAnimCacheBytes;
    TUint32       iAnimCacheClock;
    TInt          iClipIdx[2];
    TInt          iPrevClipIdx[2];
    TInt          iFrame16[2];
    BL4Clip       iClip[2];
    BL4Bind       iBind[2];
    TUint8*       iClipBuf[2];    // non-owning pointer into iAnimCache[]
    TUint8*       iPrevBuf[2];    // non-owning pointer into iAnimCache[]
    BL4Clip       iPrevClip[2];
    BL4Bind       iPrevBind[2];
    TInt          iPrevHave[2];
    TUint32       iSeenSeq[2];

    BFWorld       iBF;
    BFSet         iBSet[4];       // brucelee, kungfu, karate, thai
    TUint8*       iBSetData[4];
    TUint8*       iBSetWork[4];
    TUint8*       iRtData;        // anims.rt
    TInt          iRtN;
    TBool         iFightOk;
    TUint8*       iAIData[8];     // all 8 original AI decision trees (incl. standard_mancos)
    BAITree       iAITree[8];
    TUint8*       iCams;          // cams.bin
    TUint8*       iCamMap;        // cammap.bin
    BCamDrv       iAcDrv;
    TInt          iAcSet[2];
    TUint8*       iHud;           // hud.bin
    enum { KHudCacheMax = 160 };
    struct THudEntry { TInt x, y, w, h; const TUint32* px; };
    THudEntry     iHudTab[KHudCacheMax];
    TInt          iHudCount;
    TInt16        iHud0Span0[64]; // non-zero alpha X range per row of hud[0] (skips 49% empty pixels!)
    TInt16        iHud0Span1[64];
    TInt16        iHudSpan0[9][64]; // non-zero alpha X range per row of hud[0..8]
    TInt16        iHudSpan1[9][64];
    TUint32*      iHudPack;       // single-word packed (a5<<16)|rgb565 for hud[0..8] (1 LDR/px -> 2x faster DrawHud16!)
    TInt          iHudPackOff[10];// start offset in iHudPack per sprite 0..8 (-1 if unavailable)
    TInt          iHudDrawX[9];   // display-adapted X/W for hud[0..8] (exact 1:1 on 320x240, 3/4 scaled on 240x320)
    TInt          iHudDrawW[9];
    TUint32*      iHudScaled32;   // 32-bit scaled hud[0..6] when iRenderW != 320 (NULL on 320x240 -> 0 RAM!)
    TInt          iHudScaled32Off[9];
    enum { KHudDynMaxPx = 2560 };
    TInt          iHudDynId[3];   // cached sprite index for dynamic DrawHud16 slots: 0=P1 name, 1=P2 name, 2=clock
    TUint32*      iHudDynPack;    // 3 x KHudDynMaxPx single-word packed (a5<<16)|rgb565 (~30 KB)
    TInt16        iHudDynSpan0[3][48];
    TInt16        iHudDynSpan1[3][48];
    enum { KModeHudH = 33 };
    TUint32*      iModeHudPack;   // cached 320x33 packed (a5<<16)|rgb565 bottom HUD strip ("STAGE 1"/"WINS: 0")
    TInt16        iModeHudSpan0[KModeHudH];
    TInt16        iModeHudSpan1[KModeHudH];
    char          iModeHudKey[64];
    TInt          iModeHudLang;
    TUint32       iInfoProfFrame; // throttles live INFO/FPS per-pass timers to 1-in-4 frames (0 impact on AUTO BENCH)
    TUint8*       iGTextData;     // gtext.bin
    BGText        iGT;
    TInt          iGTok;

    TInt          iCtrl;
    TInt          iMode[2];
    TInt          iAiLevel;
    TInt          iCtrlHeld[12];
    TInt          iPhysTouched[12]; // 1 while BF_Update hasn't seen this key-down yet (prevents dropped quick taps at 12-20 FPS!)
    TInt          iPhysPendRel[12]; // 1 if key-up arrived before first BF_Update step since key-down
    TInt          iPulseTimer[12];
    TUint32       iLastStarHashScanMs;
    TUint32       iLastDevScanMs;
    TUint32       iLastInactMs;     // throttles User::ResetInactivityTime() to once per 2000 ms (avoids WSERV IPC every frame!)

    // Guided Training Lesson state
    TInt          iTrainLesson;   // 0 = none/free, 1..6 = guided lesson
    TInt          iTrainStep;
    TBool         iTrainStepDone;
    TInt          iTrainHoldMs;

    // Restored Dev Menu + Free Look + Perf Stats state
    TBool         iDev;
    TBool         iDevPreviewLive; // ETrue while live Intro/Outro/Char preview plays behind transparent Dev Menu
    TInt          iDevSel;
    TInt          iPendingArena;
    TInt          iPendingChar[2];
    TInt          iPendingClip[2];
    TInt          iManual[2];
    TInt          iDevIntroSel[2]; // 0 = AUTO (RNG), 1..nIntro = fixed intro
    TInt          iDevOutroSel[2]; // 0 = AUTO (RNG), 1..nVic = char victory, +defeat + all 13 original outros
    TInt          iQuality;       // 0=Q0 nearest, 1=Q1 bilinear (default), 2=Q2 crisp
    TBool         iShowInfo;
    TBool         iSimPause;
    TBool         iShadows;
    TBool         iCpsEnabled;
    TBool         iSceneAnim;
    TBool         iFreeLook;
    TInt          iFreeKeys;      // bitmask: 1=L, 2=R, 4=zoomIn, 8=zoomOut, 16=Zup, 32=Zdn, 64=pitchUp, 128=pitchDn
    TInt          iCamAng;
    TInt          iCamYaw;
    TInt          iCamPitch;
    TInt          iFreeDist;
    TInt          iFreeZ;
    TInt          iCamLockMode;   // 0=OFF (default), 1=FOLLOW (locked custom orbit follows fighters), 2=FIXED (locked world pos)
    TInt          iLockYaw;
    TInt          iLockPitch;
    TInt          iLockDist;
    TInt          iLockZ;
    TInt          iLockEye[3];
    TInt          iLockTgt[3];
    TInt          iFps;
    TInt          iFpsFrames;
    TUint32       iFpsT0;
    TInt          iTScene;
    TInt          iTChars;
    TInt          iTOther;
    TInt          iTPresent;
    TInt          iTSceneUs;
    TInt          iTCharsUs;
    TBool         iLastBgHit;
    TInt          iLastDispMode;

    // Hands-free Automatic E72 Benchmark state
    TInt          iBenchState;        // 0 = OFF, 1 = RUNNING, 2 = DONE
    TInt          iBenchStep;         // 0 = Microbench, 1..KBenchCombatSteps = live AI combat steps
    TInt          iBenchSub;          // 0 = pending load/init, 1 = warmup, 2 = measuring
    TTime         iBenchPhaseT0;
    TUint32       iBenchUsTot;
    TUint32       iBenchUsScene;
    TUint32       iBenchUsChars;
    TUint32       iBenchUsHud;
    TUint32       iBenchUsPres;
    TUint32       iBenchTris;
    TUint32       iBenchKpix;
    TUint32       iBenchSpans;
    TInt          iBenchBgHits;
    TInt          iBenchFrames;
    TUint16       iBenchFrameMs10[256];
    char          iBenchLabel[48];
    char          iBenchPath[64];
    TInt          iBenchSavedArena;
    TInt          iBenchSavedChar[2];
    TInt          iBenchSavedMode[2];
    TInt          iBenchSavedAiLvl;
    TInt          iBenchSavedGfx;
    TUint8        iBenchSavedShOpt;
    TUint8        iBenchSavedCpsOpt;
    TUint8        iBenchSavedScAnimOpt;
    TBool         iBenchSavedSh;
    TBool         iBenchSavedCps;
    TBool         iBenchSavedScAnim;
    TBool         iBenchSavedInfo;
    TBool         iBenchSavedSimPause;

    // Original HUD smoothing (CBruceLeeHUD::Update) & CSpriteAnimator queue
    TInt          iHudLife[2], iHudOr[2], iHudRage[2], iHudLast[2], iHudOrT[2];
    TInt          iTxtId[6], iTxtT[6], iTxtSnd[6], iNTxt;

    // Original fight camera state (CBeatEmUpCamera)
    TInt          iCs[4], iCsAcc, iCsState, iShakeT0, iHitSeen;
    TInt          iLastUx, iLastUy;
    TBool         iWasAnimCam;
    TBool         iKoVoiceCut[2];
    TUint32       iVoicePlaySeq[2]; // animSeq on which each fighter last triggered a voice (preserves frame-0 hurt grunts!)

    // Audio & Hardware Volume OSD
    CBruceAudio*  iAudio;
    TInt          iHwVolStep;     // 0..10 (side volume rocker)
    TUint32       iVolOsdUntilMs;
    TUint32       iPauseGuardUntilMs;

    // Timing clocks (exact CBeatEmUpMatch 65 ms delta clamp for fight + scene anim)
    TTime         iLastT;
    TBool         iHaveLast;
    TUint32       iAppMs;
    TInt          iSimMs;
    TInt          iMatchStartMs;
    TInt          iSceneMs;
    };
#endif
