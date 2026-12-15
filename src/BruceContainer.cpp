// BruceContainer.cpp - v0.18.0: Complete authentic Nokia E72 / S60v3 port of Bruce Lee: Dragon Warrior.
// DSA + CDirectScreenBitmap double-buffered output, streaming GUI texture pack (325 lossless textures),
// Authentic Story Mode (3 slots, auto-launch prologues, 2-side-event queue, 5 map icons, 49 unlock subevents),
// Unified 117-ID CUnlocker, Live 3D Style Editor Preview + Dynamic Mapped Keycaps, Post-Fight 0.5x 3D Replay,
// Attract Mode, EN/VI/ID localization, remappable controls (2/8/4/6 + 5/0/*/#), Guided Training,
// Dev Menu (with Intro/Outro Switcher & Live Preview) + Free Look + full Q1 bilinear bl4 3D + CPS physics.
#include <avkon.hrh>
#include <aknappui.h>
#include <eikenv.h>
#include <eikappui.h>
#include <e32keys.h>
#include <e32math.h>
#include <f32file.h>
#include <w32std.h>
#include <coemain.h>
#include <cdsb.h>
#include <fbs.h>
#include <hal.h>
#include "BruceContainer.h"
#include "BruceAudio.h"
#include "arenas.h"
#include "fight_chars.h"
#include "anm_versions.h"
#include "bl_meta.h"
#include "bl_extras.h"

// 15 characters (files data\<name>.blm2)
static const char* const KCharFiles[15] = {
    "bruce.blm2", "bruce2.blm2", "bruce3.blm2", "bruce4.blm2",
    "master.blm2", "brick.blm2", "sinfu.blm2", "ken.blm2",
    "loming1.blm2", "loming2.blm2", "shenlo.blm2", "johnson.blm2",
    "smallboy.blm2", "chief1.blm2", "chief2.blm2"
};
static const char* const KCharDevNames[15] = {
    "BRUCE 1", "BRUCE 2", "BRUCE 3", "BRUCE 4",
    "THE MASTER", "BRICK", "SIN FU", "KEN",
    "LO MING 1", "LO MING 2", "SHEN LO", "JOHNSON",
    "SMALL BOY", "CHIEF 1", "CHIEF 2"
};
// app character index (KCharFiles order) -> index in fight_chars.h (= characters.list order)
static const TInt KListIdx[15] = { 0, 1, 2, 3, 5, 11, 7, 10, 13, 14, 4, 12, 6, 8, 9 };
static const char* const KSetFiles[4] = { "brucelee.bset", "kungfu.bset", "karate.bset", "thai.bset" };

static TInt SetIndex(const char* aName)
    {
    for (TInt i = 0; i < 4; ++i)
        {
        const char* a = KSetFiles[i];
        TInt k = 0;
        while (aName[k] && a[k] == aName[k]) ++k;
        if (!aName[k] && a[k] == '.') return i;
        }
    return 0;
    }

static void ModelFileName(TInt aIdx, TDes& aOut)
    {
    const char* f = KCharFiles[(aIdx >= 0 && aIdx < 15) ? aIdx : 0];
    aOut.Zero();
    for (TInt i = 0; f[i]; ++i) aOut.Append((TChar)f[i]);
    }

static char* PutStr(char* aOut, const char* aS)
    {
    while (*aS) *aOut++ = *aS++;
    *aOut = 0;
    return aOut;
    }

static char* PutNum(char* aOut, TInt aV)
    {
    char t[16];
    TInt n = 0;
    if (aV < 0) { *aOut++ = '-'; aV = -aV; }
    do { t[n++] = (char)('0' + (aV % 10)); aV /= 10; } while (aV);
    while (n) *aOut++ = t[--n];
    *aOut = 0;
    return aOut;
    }

static char* PutUNum(char* aOut, TUint32 aV)
    {
    char t[16];
    TInt n = 0;
    do { t[n++] = (char)('0' + (aV % 10u)); aV /= 10u; } while (aV);
    while (n) *aOut++ = t[--n];
    *aOut = 0;
    return aOut;
    }

static char* PutDec1(char* aOut, TUint32 aTenths)
    {
    aOut = PutUNum(aOut, aTenths / 10u);
    *aOut++ = '.';
    *aOut++ = (char)('0' + (aTenths % 10u));
    *aOut = 0;
    return aOut;
    }

static char* PutHex32(char* aOut, TUint32 aV)
    {
    static const char KHex[17] = "0123456789ABCDEF";
    *aOut++ = '0'; *aOut++ = 'x';
    for (TInt s = 28; s >= 0; s -= 4) *aOut++ = KHex[(aV >> s) & 15u];
    *aOut = 0;
    return aOut;
    }

static char* PutPadStr(char* aOut, const char* aS, TInt aWidth)
    {
    TInt n = 0;
    while (aS[n]) { *aOut++ = aS[n]; ++n; }
    while (n < aWidth) { *aOut++ = ' '; ++n; }
    *aOut = 0;
    return aOut;
    }

static inline TInt DiffUs(const TTime& aA, const TTime& aB)
    {
    TInt64 d = aA.MicroSecondsFrom(aB).Int64();
    if (d < 0) return 0;
    if (d > 2000000000LL) return 2000000000;
    return (TInt)I64LOW(d);
    }

static TBool StrEqI(const char* aA, const char* aB)
    {
    if (!aA || !aB) return EFalse;
    while (*aA && *aB)
        {
        char ca = *aA++, cb = *aB++;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return EFalse;
        }
    return *aA == *aB;
    }

// Open file from external microSD data folder (for fast ~180KB Lite .sisx) OR app private folder.
// Search order: E:\Data\BruceLee\, E:\BruceLee\, C:\Data\BruceLee\, <appDrive>\private\E0B2C3D4\, C:\private\..., E:\private\...
static TInt gDataRootIdx = -1;
static TInt OpenData(RFs& aFs, RFile& aFile, const TDesC& aName)
    {
    TFileName priv;
    aFs.PrivatePath(priv);
    RProcess proc;
    TFileName appPath = proc.FileName();
    TFileName roots[6];
    roots[0].Copy(_L("E:\\Data\\BruceLee\\"));
    roots[1].Copy(_L("E:\\BruceLee\\"));
    roots[2].Copy(_L("C:\\Data\\BruceLee\\"));
    roots[3].Copy(appPath.Left(2)); roots[3].Append(priv);
    roots[4].Copy(_L("C:"));        roots[4].Append(priv);
    roots[5].Copy(_L("E:"));        roots[5].Append(priv);

    if (gDataRootIdx >= 0 && gDataRootIdx < 6)
        {
        TFileName full(roots[gDataRootIdx]);
        full.Append(aName);
        if (aFile.Open(aFs, full, EFileRead | EFileShareReadersOnly) == KErrNone) return KErrNone;
        }
    TInt r = KErrNotFound;
    for (TInt i = 0; i < 6; ++i)
        {
        if (i == gDataRootIdx) continue;
        TFileName full(roots[i]);
        full.Append(aName);
        r = aFile.Open(aFs, full, EFileRead | EFileShareReadersOnly);
        if (r == KErrNone)
            {
            if (gDataRootIdx < 0) gDataRootIdx = i;
            return KErrNone;
            }
        }
    return r;
    }

static TUint8* ReadRange(RFs& aFs, const TDesC& aName, TInt aPos, TInt aLen, TInt& aErr)
    {
    RFile f;
    aErr = OpenData(aFs, f, aName);
    if (aErr != KErrNone) return NULL;
    TUint8* buf = (TUint8*)User::Alloc(aLen + 16);
    if (!buf) { f.Close(); aErr = KErrNoMemory; return NULL; }
    TPtr8 p(buf, 0, aLen);
    aErr = f.Read(aPos, p, aLen);
    if (aErr == KErrNone && p.Length() != aLen) aErr = KErrCorrupt;
    f.Close();
    if (aErr != KErrNone) { User::Free(buf); return NULL; }
    return buf;
    }

static TUint8* ReadAll(RFs& aFs, const TDesC& aName, TInt& aSize, TInt& aErr)
    {
    RFile f;
    aErr = OpenData(aFs, f, aName);
    if (aErr != KErrNone) return NULL;
    TInt size = 0;
    TUint8* buf = NULL;
    aErr = f.Size(size);
    if (aErr == KErrNone)
        {
        buf = (TUint8*)User::Alloc(size + 16);
        if (!buf) aErr = KErrNoMemory;
        }
    if (aErr == KErrNone)
        {
        TPtr8 p(buf, 0, size);
        aErr = f.Read(p, size);
        if (aErr == KErrNone && p.Length() != size) aErr = KErrCorrupt;
        }
    f.Close();
    if (aErr != KErrNone) { User::Free(buf); return NULL; }
    aSize = size;
    return buf;
    }

// =====================================================================================
//  CBruceScreen: DSA + CDirectScreenBitmap (fast DMA) with automatic CFbsBitmap + BitBlt
//  fallback for Symbian Anna/Belle (Nokia E6-00) or devices where DSB fails/aborts.
// =====================================================================================
NONSHARABLE_CLASS(CBruceScreen) : public CBase, public MDirectScreenAccess
    {
public:
    static CBruceScreen* NewL(RWindow& aWindow, const TRect& aRect);
    ~CBruceScreen();
    TUint8* BeginUpdate(TInt& aMode, TInt& aPitch);
    void EndUpdate();
    TBool Aborted() const { return iAborted && !iUseFallback; }
    TBool UsingFallback() const { return iUseFallback; }
    CFbsBitmap* FallbackBitmap() const { return iUseFallback ? iFallbackBmp : NULL; }
    void EnsureStarted();
    void Resize(const TRect& aRect);
    void SwitchToFallback();
    void Restart(RDirectScreenAccess::TTerminationReasons aReason);
    void AbortNow(RDirectScreenAccess::TTerminationReasons aReason);
private:
    CBruceScreen(RWindow& aWindow, const TRect& aRect)
        : iWindow(aWindow), iDsa(NULL), iDsb(NULL), iFallbackBmp(NULL), iRect(aRect),
          iAborted(ETrue), iUpdatePending(EFalse), iUseFallback(EFalse), iHeapLocked(EFalse),
          iDsbFailCount(0), iFlags(CDirectScreenBitmap::ENone) {}
    void ConstructL(RWindow& aWindow);
    void CreateBitmap();
    void EnsureFallbackBmp();
    void WaitPending();
private:
    RWindow&             iWindow;
    CDirectScreenAccess* iDsa;
    CDirectScreenBitmap* iDsb;
    CFbsBitmap*          iFallbackBmp;
    TRect                iRect;
    TBool                iAborted;
    TBool                iUpdatePending;
    TBool                iUseFallback;
    TBool                iHeapLocked;
    TInt                 iDsbFailCount;
    CDirectScreenBitmap::TSettingsFlags iFlags;
    TRequestStatus       iStatus;
    };

CBruceScreen* CBruceScreen::NewL(RWindow& aWindow, const TRect& aRect)
    {
    CBruceScreen* self = new (ELeave) CBruceScreen(aWindow, aRect);
    CleanupStack::PushL(self);
    self->ConstructL(aWindow);
    CleanupStack::Pop(self);
    return self;
    }

void CBruceScreen::ConstructL(RWindow& aWindow)
    {
    iStatus = KErrNone;
    iUpdatePending = EFalse;
    iUseFallback = EFalse;
    iHeapLocked = EFalse;
    iDsbFailCount = 0;
    TRAPD(dsaErr,
        iDsa = CDirectScreenAccess::NewL(CCoeEnv::Static()->WsSession(), *(CCoeEnv::Static()->ScreenDevice()),
                                         aWindow, *this));
    if (dsaErr == KErrNone && iDsa)
        {
        TInt err = KErrNone;
        TRAP(err, iDsa->StartL());
        if (!err) iAborted = EFalse;
        CreateBitmap();
        if (!iDsb || iAborted)
            {
            SwitchToFallback();
            }
        }
    else
        {
        SwitchToFallback();
        }
    }

void CBruceScreen::CreateBitmap()
    {
    WaitPending();
    if (iDsb) { iDsb->Close(); delete iDsb; iDsb = NULL; }
    TRAPD(err, iDsb = CDirectScreenBitmap::NewL());
    if (err || !iDsb) { iDsb = NULL; return; }
    iFlags = CDirectScreenBitmap::EDoubleBuffer;
    if (iDsb->Create(iRect, iFlags) != KErrNone)
        {
        iFlags = CDirectScreenBitmap::ENone;
        if (iDsb->Create(iRect, iFlags) != KErrNone)
            {
            delete iDsb; iDsb = NULL;
            }
        }
    }

void CBruceScreen::EnsureFallbackBmp()
    {
    const TSize want = iRect.Size();
    if (want.iWidth <= 0 || want.iHeight <= 0) return;
    if (iFallbackBmp && iFallbackBmp->SizeInPixels() == want) return;
    if (iHeapLocked && iFallbackBmp) { iFallbackBmp->UnlockHeap(); iHeapLocked = EFalse; }
    delete iFallbackBmp;
    iFallbackBmp = NULL;
    CFbsBitmap* bmp = new CFbsBitmap;
    if (!bmp) return;
    TInt err = bmp->Create(want, EColor16MU);
    if (err != KErrNone) err = bmp->Create(want, EColor64K);
    if (err != KErrNone) { delete bmp; return; }
    iFallbackBmp = bmp;
    }

void CBruceScreen::SwitchToFallback()
    {
    WaitPending();
    if (iDsb) { iDsb->Close(); delete iDsb; iDsb = NULL; }
    if (iDsa) { iDsa->Cancel(); }
    iAborted = ETrue;
    iUseFallback = ETrue;
    EnsureFallbackBmp();
    }

void CBruceScreen::Resize(const TRect& aRect)
    {
    if (aRect.Width() <= 0 || aRect.Height() <= 0) return;
    iRect = aRect;
    if (iUseFallback)
        {
        EnsureFallbackBmp();
        return;
        }
    WaitPending();
    if (iDsb) { iDsb->Close(); delete iDsb; iDsb = NULL; }
    if (iDsa)
        {
        iDsa->Cancel();
        TInt err = KErrNone;
        TRAP(err, iDsa->StartL());
        if (err == KErrNone)
            {
            CreateBitmap();
            if (iDsb) { iAborted = EFalse; return; }
            }
        }
    SwitchToFallback();
    }

void CBruceScreen::WaitPending()
    {
    // CRITICAL SYMBIAN FIX: ALWAYS consume the thread request semaphore signal for every EndUpdate(),
    // even when iStatus has already completed (!= KRequestPending)! Otherwise every frame leaks +1 signal
    // and pressing Home (pausing CIdle) immediately crashes with E32USER-CBase 46 (Stray Signal)!
    if (iUpdatePending)
        {
        User::WaitForRequest(iStatus);
        iUpdatePending = EFalse;
        }
    }

CBruceScreen::~CBruceScreen()
    {
    WaitPending();
    if (iHeapLocked && iFallbackBmp) { iFallbackBmp->UnlockHeap(); iHeapLocked = EFalse; }
    delete iFallbackBmp;
    if (iDsb) iDsb->Close();
    delete iDsb;
    if (iDsa) iDsa->Cancel();
    delete iDsa;
    }

TUint8* CBruceScreen::BeginUpdate(TInt& aMode, TInt& aPitch)
    {
    if (!iUseFallback)
        {
        if (!iAborted && iDsb)
            {
            WaitPending();
            TAcceleratedBitmapInfo info;
            Mem::FillZ(&info, sizeof(info));
            iDsb->BeginUpdate(info);
            const TInt dm = (TInt)info.iDisplayMode;
            const TBool validMode = (dm == EColor16MU || dm == EColor16MA || dm == EColor16MAP || dm == EColor64K);
            if (info.iAddress && info.iLinePitch > 0 && validMode)
                {
                iDsbFailCount = 0;
                aMode = dm;
                aPitch = info.iLinePitch;
                return (TUint8*)info.iAddress;
                }
            // DSB returned NULL/invalid surface (e.g. Symbian Anna/Belle compositor) -> switch cleanly to CFbsBitmap!
            SwitchToFallback();
            }
        else
            {
            ++iDsbFailCount;
            if (iDsbFailCount >= 4)
                {
                SwitchToFallback();
                }
            else
                {
                return NULL;
                }
            }
        }
    if (iUseFallback)
        {
        EnsureFallbackBmp();
        if (!iFallbackBmp) return NULL;
        iFallbackBmp->LockHeap();
        iHeapLocked = ETrue;
        const TDisplayMode dm = iFallbackBmp->DisplayMode();
        aMode = (TInt)dm;
        aPitch = CFbsBitmap::ScanLineLength(iRect.Width(), dm);
        return (TUint8*)iFallbackBmp->DataAddress();
        }
    return NULL;
    }

void CBruceScreen::EndUpdate()
    {
    if (iUseFallback)
        {
        if (iHeapLocked && iFallbackBmp) { iFallbackBmp->UnlockHeap(); iHeapLocked = EFalse; }
        CCoeEnv* env = CCoeEnv::Static();
        if (env && iFallbackBmp)
            {
            CWindowGc& gc = env->SystemGc();
            iWindow.Invalidate(iRect);
            iWindow.BeginRedraw(iRect);
            gc.Activate(iWindow);
            gc.BitBlt(TPoint(0, 0), iFallbackBmp);
            gc.Deactivate();
            iWindow.EndRedraw();
            env->WsSession().Flush();
            }
        return;
        }
    if (!iDsb) return;
    iUpdatePending = ETrue;
    iDsb->EndUpdate(iStatus);
    }

void CBruceScreen::EnsureStarted()
    {
    if (iUseFallback)
        {
        EnsureFallbackBmp();
        return;
        }
    if (!iDsa) { SwitchToFallback(); return; }
    if (!iAborted && iDsb) return;
    TInt err = KErrNone;
    TRAP(err, iDsa->StartL());
    if (err) { SwitchToFallback(); return; }
    if (!iDsb) CreateBitmap();
    if (iDsb) iAborted = EFalse;
    else SwitchToFallback();
    }

void CBruceScreen::Restart(RDirectScreenAccess::TTerminationReasons aReason)
    {
    if (iUseFallback) return;
    if (aReason == RDirectScreenAccess::ETerminateCancel) { iAborted = ETrue; return; }
    TInt err = KErrNone;
    TRAP(err, iDsa->StartL());
    if (err) return;
    if (!iDsb) CreateBitmap();
    if (iDsb) iAborted = EFalse;
    }

void CBruceScreen::AbortNow(RDirectScreenAccess::TTerminationReasons /*aReason*/)
    {
    if (iUseFallback) return;
    iAborted = ETrue;
    WaitPending();
    if (iDsb) { iDsb->Close(); delete iDsb; iDsb = NULL; }
    }

// =====================================================================================
//  CBruceContainer
// =====================================================================================
CBruceContainer* CBruceContainer::NewL(const TRect& aRect)
    {
    CBruceContainer* self = new (ELeave) CBruceContainer;
    CleanupStack::PushL(self);
    self->ConstructL(aRect);
    CleanupStack::Pop(self);
    return self;
    }

void CBruceContainer::ConfigureScreen(const TRect& aRect)
    {
    TInt dw = aRect.Width(), dh = aRect.Height();
    if (dw <= 0 || dh <= 0) { dw = 320; dh = 240; }
    iDispW = dw;
    iDispH = dh;
    if (dw == 320 && dh == 240)
        {
        iRenderW = 320; iRenderH = 240; iBlitMode = EBlit1to1;
        }
    else if (dw == 240 && dh == 320)
        {
        iRenderW = 240; iRenderH = 320; iBlitMode = EBlit1to1;
        }
    else if (dw == 640 && dh == 480)
        {
        iRenderW = 320; iRenderH = 240; iBlitMode = EBlit2x;
        }
    else if (dw == 480 && dh == 640)
        {
        iRenderW = 240; iRenderH = 320; iBlitMode = EBlit2x;
        }
    else if (dw < dh)
        {
        iRenderW = 240; iRenderH = 320; iBlitMode = EBlitLut;
        }
    else
        {
        iRenderW = 320; iRenderH = 240; iBlitMode = EBlitLut;
        }

    User::Free(iBlitXMap); iBlitXMap = NULL;
    User::Free(iBlitYMap); iBlitYMap = NULL;
    if (iBlitMode == EBlitLut)
        {
        iBlitXMap = (TUint16*)User::Alloc(iDispW * (TInt)sizeof(TUint16));
        iBlitYMap = (TUint16*)User::Alloc(iDispH * (TInt)sizeof(TUint16));
        if (iBlitXMap)
            {
            for (TInt x = 0; x < iDispW; ++x)
                {
                TInt sx = (x * iRenderW) / iDispW;
                if (sx >= iRenderW) sx = iRenderW - 1;
                iBlitXMap[x] = (TUint16)sx;
                }
            }
        if (iBlitYMap)
            {
            for (TInt y = 0; y < iDispH; ++y)
                {
                TInt sy = (y * iRenderH) / iDispH;
                if (sy >= iRenderH) sy = iRenderH - 1;
                iBlitYMap[y] = (TUint16)sy;
                }
            }
        }
    iCtx.w = iRenderW;
    iCtx.h = iRenderH;
    }

void CBruceContainer::HandleScreenResize(const TRect& aRect)
    {
    if (aRect.Width() <= 0 || aRect.Height() <= 0) return;
    if (aRect.Width() == iDispW && aRect.Height() == iDispH) return;
    const TInt oldRW = iRenderW, oldRH = iRenderH;
    SetRect(aRect);
    ConfigureScreen(aRect);
    if (iScreen) iScreen->Resize(TRect(TPoint(0, 0), aRect.Size()));
    if (iRenderW != oldRW || iRenderH != oldRH)
        {
        BLC_FlushTextCache(&iCanvas);
        if (iCanvas.fonts)
            {
            BLC_Init(&iCanvas, (unsigned*)iFb, iRenderW, iRenderH, 480, 320, &iFontBank, AppAlloc, AppFree, this);
            }
        iBgValid = EFalse;
        iStable = 0;
        iModeHudKey[0] = 0;
        iModeHudLang = -1;
        for (TInt i = 0; i < 3; ++i) iHudDynId[i] = -1;
        if (iHudCount > 0) RebuildHudPack();
        }
    }

void CBruceContainer::ConstructL(const TRect& aRect)
    {
    CreateWindowL();
    Window().SetRequiredDisplayMode(EColor16MU);
    SetRect(aRect);

    iDispW = 320; iDispH = 240;
    iRenderW = 320; iRenderH = 240;
    iBlitMode = EBlit1to1;
    iBlitXMap = NULL;
    iBlitYMap = NULL;
    Mem::FillZ(&iCtx, sizeof(iCtx));
    ConfigureScreen(aRect);

    const TInt pix = 320 * 240; // Always 76,800 pixels for both 320x240 landscape and 240x320 portrait!
    iFb      = (TUint32*)User::AllocL(pix * 4);
    iZb      = (TUint16*)User::AllocL(pix * 2);
    iBgFb    = NULL; // allocated on-demand in StartFightMatch(), freed in AbortFightMatch()
    iBgZb    = NULL;
    iPauseFb = NULL; // allocated on-demand only while fight is paused
    Mem::FillZ(iFb, pix * 4);

    iCtx.fb = iFb;
    iCtx.zb = iZb;
    iCtx.w = iRenderW;
    iCtx.h = iRenderH;
    iGfxLevel = 1;
    iArenaMaxTex = 512;
    iLoadedArenaMaxTex = 0;
    iQuality = 0;
    iCtx.bilinear = 0;
    iCtx.sceneFilter = 1;
    iCtx.charFast = 2;
    iCtx.sceneAffine = 1;
    iCtx.sceneScale = 0;
    iCtx.lodBias = 6;

    iState = ELoading;
    iErr = KErrNone;
    iPaused = EFalse;
    iQuitRequested = EFalse;
    iExiting = EFalse;
    iFrameIs16 = EFalse;
    iBgValid = EFalse;
    iStable = 0;
    Mem::FillZ(iLastKey, sizeof(iLastKey));

    iGuiTexOpen = EFalse;
    iGuiBuf = NULL;
    iLangBuf = NULL;
    iCurLangId = -1;
    for (TInt i = 0; i < 3; ++i) { iFontBuf[i] = NULL; iFontEnt[i] = NULL; }
    Mem::FillZ(&iGuiTex, sizeof(iGuiTex));
    Mem::FillZ(&iCanvas, sizeof(iCanvas));
    Mem::FillZ(&iApp, sizeof(iApp));

    iFightCoreLoaded = EFalse;
    iFightActive = EFalse;
    iFightPaused = EFalse;
    iReplayBgActive = EFalse;
    iStyle3dActive = EFalse;
    iStyleAnimName[0] = 0;
    iStyleFrame16 = 0;
    iStyleClipIdx = -1;
    iHasPendingReq = EFalse;
    Mem::FillZ(&iPendingReq, sizeof(iPendingReq));
    Mem::FillZ(&iActiveReq, sizeof(iActiveReq));

    iSceneChunkOpen = EFalse;
    iSceneData = NULL;
    iSceneCap = 0;
    iArena = -1;
    iHasAnim = EFalse;
    iModelChunkOpen[0] = iModelChunkOpen[1] = EFalse;
    iModelData[0] = iModelData[1] = NULL;
    iModelDif565[0] = iModelDif565[1] = NULL;
    iCharIdx[0] = iCharIdx[1] = -1;
    Mem::FillZ(iCps, sizeof(iCps));

    iAnimHdr = NULL;
    iAnimOk = EFalse;
    iAnimFileOpen = EFalse;
    for (TInt i = 0; i < KAnimCacheSlots; ++i)
        { iAnimCache[i].clipIdx = -1; iAnimCache[i].data = NULL; iAnimCache[i].size = 0; iAnimCache[i].stamp = 0; }
    iAnimCacheBytes = 0;
    iAnimCacheClock = 0;
    iClipIdx[0] = iClipIdx[1] = -1;
    iPrevClipIdx[0] = iPrevClipIdx[1] = -1;
    iFrame16[0] = iFrame16[1] = 0;
    iClipBuf[0] = iClipBuf[1] = NULL;
    iPrevBuf[0] = iPrevBuf[1] = NULL;
    iPrevHave[0] = iPrevHave[1] = 0;
    iSeenSeq[0] = iSeenSeq[1] = 0xFFFFFFFFu;

    for (TInt i = 0; i < 4; ++i) { iBSetData[i] = NULL; iBSetWork[i] = NULL; }
    for (TInt i = 0; i < 8; ++i) iAIData[i] = NULL;
    iRtData = NULL;
    iRtN = 0;
    iFightOk = EFalse;
    iCams = NULL;
    iCamMap = NULL;
    BCamDrv_Reset(&iAcDrv);
    iAcSet[0] = iAcSet[1] = 0;
    iHud = NULL;
    iHudCount = 0;
    Mem::FillZ(iHudTab, sizeof(iHudTab));
    Mem::FillZ(iHud0Span0, sizeof(iHud0Span0));
    Mem::FillZ(iHud0Span1, sizeof(iHud0Span1));
    Mem::FillZ(iHudSpan0, sizeof(iHudSpan0));
    Mem::FillZ(iHudSpan1, sizeof(iHudSpan1));
    iHudPack = NULL;
    for (TInt i = 0; i < 10; ++i) iHudPackOff[i] = -1;
    for (TInt i = 0; i < 9; ++i) { iHudDrawX[i] = 0; iHudDrawW[i] = 0; iHudScaled32Off[i] = -1; }
    iHudScaled32 = NULL;
    iHudDynPack = NULL;
    for (TInt i = 0; i < 3; ++i) iHudDynId[i] = -1;
    iModeHudPack = NULL;
    iModeHudKey[0] = 0;
    iModeHudLang = -1;
    iInfoProfFrame = 0;
    iGTextData = NULL;
    iGTok = 0;

    iCtrl = 0;
    iMode[0] = 0;
    iMode[1] = 1;
    iAiLevel = 0;
    Mem::FillZ(iCtrlHeld, sizeof(iCtrlHeld));
    Mem::FillZ(iPhysTouched, sizeof(iPhysTouched));
    Mem::FillZ(iPhysPendRel, sizeof(iPhysPendRel));
    Mem::FillZ(iPulseTimer, sizeof(iPulseTimer));
    iLastStarHashScanMs = 0;
    iLastDevScanMs = 0;
    iLastInactMs = 0;

    iTrainLesson = 0;
    iTrainStep = 0;
    iTrainStepDone = EFalse;
    iTrainHoldMs = 0;

    iDev = EFalse;
    iDevPreviewLive = EFalse;
    iDevSel = 0;
    iPendingArena = -1;
    iPendingChar[0] = iPendingChar[1] = -1;
    iPendingClip[0] = iPendingClip[1] = 0;
    iManual[0] = iManual[1] = 0;
    iDevIntroSel[0] = iDevIntroSel[1] = 0;
    iDevOutroSel[0] = iDevOutroSel[1] = 0;
    iShowInfo = EFalse;
    iSimPause = EFalse;
    iShadows = EFalse;
    iCpsEnabled = EFalse;
    iSceneAnim = EFalse;
    iFreeLook = EFalse;
    iFreeKeys = 0;
    iCamAng = 0;
    iCamYaw = 0;
    iCamPitch = 0;
    iFreeDist = 275;
    iFreeZ = 112 * 65536;
    iCamLockMode = 0;
    iLockYaw = 0;
    iLockPitch = 0;
    iLockDist = 275;
    iLockZ = 112 * 65536;
    for (TInt i = 0; i < 3; ++i) { iLockEye[i] = 0; iLockTgt[i] = 0; }
    iFps = 0;
    iFpsFrames = 0;
    iFpsT0 = 0;
    iTScene = 0;
    iTChars = 0;
    iTOther = 0;
    iTPresent = 0;
    iTSceneUs = 0;
    iTCharsUs = 0;
    iLastBgHit = EFalse;
    iBenchState = 0;
    iBenchStep = 0;
    iBenchSub = 0;
    iBenchFrames = 0;
    iBenchLabel[0] = 0;
    iBenchPath[0] = 0;

    iNTxt = 0;
    iCsAcc = 0;
    iCsState = -1;
    iShakeT0 = -100000;
    iHitSeen = 0;
    iCs[0] = -100 * 65536; iCs[1] = 0; iCs[2] = 100 * 65536; iCs[3] = 0;
    iLastUx = 65536; iLastUy = 0;
    iWasAnimCam = EFalse;
    iKoVoiceCut[0] = iKoVoiceCut[1] = EFalse;
    iVoicePlaySeq[0] = iVoicePlaySeq[1] = 0xFFFFFFFFu;

    iAudio = NULL;
    iHwVolStep = 10;
    iVolOsdUntilMs = 0;
    iPauseGuardUntilMs = 0;
    iHaveLast = EFalse;
    iAppMs = 0;
    iSimMs = 1000;
    iMatchStartMs = 1000;
    iSceneMs = 0;

    ActivateL();
    iScreen = CBruceScreen::NewL(Window(), TRect(TPoint(0, 0), aRect.Size()));
    // EPriorityLow (-20): removes idle-priority frame stalls during manual play while staying below WSERV keys (0) & DevSound!
    iIdle = CIdle::NewL(CActive::EPriorityLow);
    StartLoop();
    }

CBruceContainer::~CBruceContainer()
    {
    StopLoop();
    delete iIdle;
    delete iScreen;

    BLC_FlushTextCache(&iCanvas);
    BLGT_Close(&iGuiTex);
    FlushAnimCache();
    if (iAnimFileOpen) { iAnimF.Close(); iAnimFileOpen = EFalse; }
    if (iGuiTexOpen) { iGuiTexF.Close(); iGuiFs.Close(); iGuiTexOpen = EFalse; }
    User::Free(iGuiBuf);
    User::Free(iLangBuf);
    for (TInt i = 0; i < 3; ++i) { User::Free(iFontBuf[i]); User::Free(iFontEnt[i]); }

    FreeSceneMem();
    FreeModelMem(0);
    FreeModelMem(1);
    User::Free(iModelDif565[0]);
    User::Free(iModelDif565[1]);
    User::Free(iAnimHdr);
    User::Free(iRtData);
    for (TInt i = 0; i < 4; ++i) { User::Free(iBSetData[i]); User::Free(iBSetWork[i]); }
    for (TInt i = 0; i < 8; ++i) User::Free(iAIData[i]);
    User::Free(iCams);
    User::Free(iCamMap);
    User::Free(iHud);
    User::Free(iHudPack);
    User::Free(iHudScaled32);
    User::Free(iHudDynPack);
    User::Free(iModeHudPack);
    User::Free(iGTextData);
    delete iAudio;

    User::Free(iBlitXMap);
    User::Free(iBlitYMap);
    User::Free(iFb);
    User::Free(iZb);
    User::Free(iBgFb);
    User::Free(iBgZb);
    User::Free(iPauseFb);
    }

void CBruceContainer::StartLoop()
    {
    if (iIdle && !iIdle->IsActive()) { iIdle->Start(TCallBack(TickCb, this)); iHaveLast = EFalse; }
    }

void CBruceContainer::StopLoop() { if (iIdle) iIdle->Cancel(); }

void CBruceContainer::SetPaused(TBool aPaused)
    {
    if (iPaused == aPaused) return;
    iPaused = aPaused;
    if (iAudio) iAudio->SetPaused(aPaused);
    if (aPaused)
        {
        ReleaseGameKeys();
        iFreeKeys = 0;
        StopLoop();
        // Auto-pause active fight cleanly when sent to background (Home key multitasking)
        if (iState == ERun && iApp.screen == BLSCR_FIGHTING && iFightActive && !iFightPaused && !iActiveReq.isAttract)
            {
            EnterFightPause();
            }
        // Release transient caches so Symbian OOM Monitor keeps Bruce Lee alive in background
        BLGT_FlushCache(&iGuiTex);
        BLC_FlushTextCache(&iCanvas);
        User::Heap().Compress();
        }
    else
        {
        if (iScreen) iScreen->EnsureStarted();
        StartLoop();
        }
    }

void CBruceContainer::AdjustMasterVolume(TInt aDelta)
    {
    TInt nv = iHwVolStep + aDelta;
    if (nv < 0) nv = 0;
    if (nv > 10) nv = 10;
    iHwVolStep = nv;
    iApp.prof.hwVol = (unsigned char)(nv + 1); // 1..11 => step 0..10 (0 = unset default 10)
    // If user presses Vol+ while both software sliders were muted at 0, bring them back to audible 5/10
    if (aDelta > 0 && iApp.prof.musicVol == 0 && iApp.prof.soundVol == 0)
        {
        iApp.prof.musicVol = 5;
        iApp.prof.soundVol = 5;
        if (iAudio) iAudio->SetVolumes(128, 128);
        }
    if (iAudio) iAudio->SetMasterVolumeStep(iHwVolStep);
    iVolOsdUntilMs = iAppMs + 1800u;
    if (iState == ERun) SaveProfile(iApp.prof);
    }

void CBruceContainer::DrawVolumeOsd()
    {
    if (iFrameIs16) Expand16To32();
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    const TBool isPort = (iRenderW < iRenderH);
    const float oy = 8.0f;
    const float ox = isPort ? 74.0f : 128.0f;
    const float ow = isPort ? 332.0f : 224.0f;
    BLC_DrawRect(&iCanvas, ox, oy, ow, 28, 0, 0, 0, 210);
    BLC_DrawRect(&iCanvas, ox, oy, ow, isPort ? 1.0f : 2.0f, 255, 220, 0, 255);
    BLC_DrawRect(&iCanvas, ox, oy + (isPort ? 27.0f : 26.0f), ow, isPort ? 1.0f : 2.0f, 255, 220, 0, 255);
    BLC_DrawRect(&iCanvas, ox, oy, 2, 28, 255, 220, 0, 255);
    BLC_DrawRect(&iCanvas, ox + ow - 2.0f, oy, 2, 28, 255, 220, 0, 255);
    BLC_DrawTextBox(&iCanvas, 0, "VOL", ox + 6.0f, oy + 6.0f, isPort ? 64 : 40, 20, BLTXT_LEFT, BLTXT_SHADOW, 0, 255, 230, 60, 255, 0, 0);
    const float bx0 = isPort ? (ox + 78.0f) : 176.0f;
    const float bst = isPort ? 17.0f : 12.0f;
    const float bw  = isPort ? 13.0f : 9.0f;
    for (TInt i = 0; i < 10; ++i)
        {
        TBool on = (i < iHwVolStep);
        BLC_DrawRect(&iCanvas, bx0 + (float)i * bst, oy + 7.0f, bw, 14.0f,
                     on ? 120 : 60, on ? 255 : 60, on ? 90 : 60, on ? 255 : 180);
        }
    char vb[16];
    if (iHwVolStep <= 0) PutStr(vb, "MUTE");
    else PutStr(PutNum(vb, iHwVolStep * 10), "%");
    BLC_DrawTextBox(&iCanvas, 0, vb, isPort ? (ox + ow - 80.0f) : 298.0f, oy + 6.0f, isPort ? 74 : 48, 20,
                    BLTXT_RIGHT, BLTXT_SHADOW, 0, 255, 255, 255, 255, 0, 0);
    }

void CBruceContainer::Draw(const TRect& aRect) const
    {
    CWindowGc& gc = SystemGc();
    if (iState == ERun && iScreen && iScreen->FallbackBitmap())
        {
        gc.BitBlt(TPoint(0, 0), iScreen->FallbackBitmap());
        return;
        }
    gc.SetBrushColor(KRgbBlack);
    gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    gc.Clear(aRect);
    if (iState == EError)
        {
        gc.SetPenColor(KRgbWhite);
        gc.UseFont(iEikonEnv->NormalFont());
        TBuf<48> t;
        t.Format(_L("Load error: %d"), iErr);
        gc.DrawText(t, TPoint(10, 40));
        gc.DiscardFont();
        }
    }

// =====================================================================================
//  Callbacks, Localization & Resource Loaders
// =====================================================================================
void* CBruceContainer::AppAlloc(void* /*aUser*/, unsigned aBytes) { return User::Alloc((TInt)aBytes); }
void  CBruceContainer::AppFree(void* /*aUser*/, void* aPtr) { User::Free(aPtr); }

int CBruceContainer::GuiTexRead(void* aUser, unsigned aOff, unsigned char* aDst, unsigned aLen)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (!c || !c->iGuiTexOpen) return -1;
    TPtr8 p(aDst, 0, (TInt)aLen);
    if (c->iGuiTexF.Read((TInt)aOff, p, (TInt)aLen) != KErrNone) return -1;
    return p.Length();
    }

void CBruceContainer::AppPlayMusic(void* aUser, const char* aStem)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c && c->iAudio) c->iAudio->PlayMusic(aStem);
    }

void CBruceContainer::AppPlaySfx(void* aUser, int aSid)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c && c->iAudio) c->iAudio->PlayMenuSfx(aSid);
    }

void CBruceContainer::AppSetAudio(void* aUser, int aSfx256, int aMus256)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c && c->iAudio) c->iAudio->SetVolumes(aSfx256, aMus256);
    }

void CBruceContainer::AppSetLanguage(void* aUser, int aLangId)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->LoadLanguage(aLangId);
    }

void CBruceContainer::AppSetGraphics(void* aUser, int aLevel)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->ApplyGraphicsLevel(aLevel, EFalse);
    }

void CBruceContainer::AppSetShadows(void* aUser, int aShadowOpt)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->ApplyShadowsOpt(aShadowOpt);
    }

void CBruceContainer::AppSetCps(void* aUser, int aCpsOpt)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->ApplyCpsOpt(aCpsOpt);
    }

void CBruceContainer::AppSetSceneAnim(void* aUser, int aSceneAnimOpt)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->ApplySceneAnimOpt(aSceneAnimOpt);
    }

void CBruceContainer::AppStartFight(void* aUser, const BLMatchReq* aReq)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (!c || !aReq) return;
    c->iPendingReq = *aReq;
    c->iHasPendingReq = ETrue;
    }

void CBruceContainer::AppResumeFight(void* aUser)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (!c) return;
    User::Free(c->iPauseFb);
    c->iPauseFb = NULL;
    BLGT_FlushCache(&c->iGuiTex);
    BLC_FlushTextCache(&c->iCanvas);
    User::Heap().Compress();
    if (c->iFightActive && c->iArena >= 0 && c->iLoadedArenaMaxTex != c->iArenaMaxTex)
        {
        c->iPendingArena = c->iArena;
        }
    c->iFightPaused = EFalse;
    if (c->iAudio && !c->iDev && !c->iSimPause) c->iAudio->SetFightSfxPaused(EFalse);
    c->ReleaseGameKeys();
    BF_ClearInput(&c->iBF, 0);
    BF_ClearInput(&c->iBF, 1);
    c->iHaveLast = EFalse;
    }

void CBruceContainer::AppRestartFight(void* aUser)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (!c) return;
    c->iPendingReq = c->iActiveReq;
    c->iHasPendingReq = ETrue;
    }

void CBruceContainer::AppAbortFight(void* aUser)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->AbortFightMatch();
    }

void CBruceContainer::AppOpenDevMenu(void* aUser)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->OpenDevMenu();
    }

void CBruceContainer::AppSaveProfile(void* aUser, const BLProfile* aProf)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c && aProf) c->SaveProfile(*aProf);
    }

void CBruceContainer::AppQuit(void* aUser)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (c) c->iQuitRequested = ETrue;
    }

TInt CBruceContainer::LoadLanguage(TInt aLangId)
    {
    if (aLangId < 0 || aLangId >= BLLANG_COUNT) aLangId = BLLANG_EN;
    if (iCurLangId == aLangId && iLangBuf) return KErrNone;

    static const TText* const KLangFiles[BLLANG_COUNT] = {
        _S("LangEnglish.blang"),
        _S("LangVietnamese.blang"),
        _S("LangIndonesian.blang")
    };
    TInt sz = 0, err = KErrNone;
    TUint8* nb = ReadAll(iGuiFs, TPtrC(KLangFiles[aLangId]), sz, err);
    if (!nb)
        {
        // Fallback safely to English if a language pack is missing
        if (aLangId != BLLANG_EN) return LoadLanguage(BLLANG_EN);
        return err != KErrNone ? err : KErrNotFound;
        }
    BLLang nl;
    if (!BLLang_Open(&nl, nb, (unsigned)sz))
        {
        User::Free(nb);
        return KErrCorrupt;
        }
    User::Free(iLangBuf);
    iLangBuf = nb;
    iLang = nl;
    iCurLangId = aLangId;
    iApp.lang = &iLang;
    BLC_FlushTextCache(&iCanvas);
    return KErrNone;
    }

TInt CBruceContainer::LoadProfileRaw(TUint8* aDst, TInt aMaxLen)
    {
    TInt got = 0;
    RFs fs;
    if (fs.Connect() != KErrNone) return 0;
    RFile f;
    if (OpenData(fs, f, _L("save.bin")) == KErrNone)
        {
        TPtr8 p(aDst, 0, aMaxLen);
        if (f.Read(p, aMaxLen) == KErrNone) got = p.Length();
        f.Close();
        }
    fs.Close();
    return got;
    }

void CBruceContainer::SaveProfile(const BLProfile& aProf)
    {
    RFs fs;
    if (fs.Connect() != KErrNone) return;
    RFile f;
    // If running from external data folder (Lite .sisx), keep save.bin there so upgrades never lose progress!
    if (gDataRootIdx == 0 || gDataRootIdx == 1 || gDataRootIdx == 2)
        {
        TFileName ext;
        if (gDataRootIdx == 0) ext.Copy(_L("E:\\Data\\BruceLee\\save.bin"));
        else if (gDataRootIdx == 1) ext.Copy(_L("E:\\BruceLee\\save.bin"));
        else ext.Copy(_L("C:\\Data\\BruceLee\\save.bin"));
        if (f.Replace(fs, ext, EFileWrite) == KErrNone)
            {
            f.Write(TPtrC8((const TUint8*)&aProf, sizeof(aProf)));
            f.Close();
            fs.Close();
            return;
            }
        }
    TFileName priv;
    fs.PrivatePath(priv);
    RProcess proc;
    TFileName appPath = proc.FileName();
    TFileName dir(appPath.Left(2));
    dir.Append(priv);
    fs.MkDirAll(dir);
    TFileName full(dir);
    full.Append(_L("save.bin"));
    if (f.Replace(fs, full, EFileWrite) == KErrNone)
        {
        f.Write(TPtrC8((const TUint8*)&aProf, sizeof(aProf)));
        f.Close();
        }
    fs.Close();
    }

TInt CBruceContainer::LoadGuiResources()
    {
    TInt r = iGuiFs.Connect();
    if (r != KErrNone) return r;

    TInt sz = 0, err = KErrNone;
    iGuiBuf = ReadAll(iGuiFs, _L("gui.bgui"), sz, err);
    if (!iGuiBuf || !BLGuiRes_Open(&iGuiRes, iGuiBuf, (unsigned)sz)) return err != KErrNone ? err : KErrCorrupt;

    r = LoadLanguage(BLLANG_EN);
    if (r != KErrNone) return r;

    static const TText* const KFontNames[3] = { _S("candara16.bfont"), _S("candara20.bfont"), _S("candara25.bfont") };
    iFontBank.count = 3;
    for (TInt i = 0; i < 3; ++i)
        {
        iFontBuf[i] = ReadAll(iGuiFs, TPtrC(KFontNames[i]), sz, err);
        if (!iFontBuf[i] || sz < 16) return err != KErrNone ? err : KErrCorrupt;
        TUint32 gCount = (TUint32)iFontBuf[i][8] | ((TUint32)iFontBuf[i][9] << 8) |
                         ((TUint32)iFontBuf[i][10] << 16) | ((TUint32)iFontBuf[i][11] << 24);
        if (gCount < 64) gCount = 64;
        if (gCount > 65536) return KErrCorrupt;
        iFontEnt[i] = (TUint32*)User::Alloc((TInt)(gCount * sizeof(TUint32)));
        if (!iFontEnt[i]) return KErrNoMemory;
        if (!BLFont_Open(&iFonts[i], iFontBuf[i], (unsigned)sz, (unsigned*)iFontEnt[i])) return KErrCorrupt;
        iFontBank.fonts[i] = &iFonts[i];
        }

    r = OpenData(iGuiFs, iGuiTexF, _L("guitex.bgt"));
    if (r != KErrNone) return r;
    iGuiTexOpen = ETrue;
    // 8 MB menu texture cache (menus have ~39 MB free RAM!): eliminates microSD RLE eviction thrashing during Play Menu crossfade!
    if (BLGT_OpenStream(&iGuiTex, GuiTexRead, AppAlloc, AppFree, this, 8u * 1024u * 1024u) != 0)
        return KErrCorrupt;

    if (!iAudio)
        {
        TRAPD(ae, iAudio = CBruceAudio::NewL());
        if (ae != KErrNone) iAudio = NULL;
        }
    if (iAudio) iAudio->LoadBank();

    BLC_Init(&iCanvas, (unsigned*)iFb, iRenderW, iRenderH, 480, 320, &iFontBank, AppAlloc, AppFree, this);

    TUint8 savedRaw[sizeof(BLProfile)];
    TInt savedLen = LoadProfileRaw(savedRaw, (TInt)sizeof(savedRaw));

    BLAppCallbacks cb;
    Mem::FillZ(&cb, sizeof(cb));
    cb.user         = this;
    cb.playMusic    = AppPlayMusic;
    cb.playSfx      = AppPlaySfx;
    cb.setAudio     = AppSetAudio;
    cb.setLanguage  = AppSetLanguage;
    cb.setGraphics  = AppSetGraphics;
    cb.setShadows   = AppSetShadows;
    cb.setCps       = AppSetCps;
    cb.setSceneAnim = AppSetSceneAnim;
    cb.startFight   = AppStartFight;
    cb.resumeFight  = AppResumeFight;
    cb.restartFight = AppRestartFight;
    cb.abortFight   = AppAbortFight;
    cb.openDevMenu  = AppOpenDevMenu;
    cb.saveProfile  = AppSaveProfile;
    cb.quitApp      = AppQuit;

    BLApp_Init(&iApp, &iCanvas, &iGuiTex, &iGuiRes, &iLang, &cb, savedLen > 0 ? savedRaw : NULL, savedLen, 0);
    iHwVolStep = (iApp.prof.hwVol >= 1 && iApp.prof.hwVol <= 11) ? ((TInt)iApp.prof.hwVol - 1) : 10;
    if (iAudio) iAudio->SetMasterVolumeStep(iHwVolStep);
    return KErrNone;
    }

// =====================================================================================
//  Fight Asset Loaders (lazy-loaded on first fight; GUI texture cache flushed first!)
// =====================================================================================
TInt CBruceContainer::LoadAnimDir()
    {
    iAnimOk = EFalse;
    if (iAnimFileOpen) { iAnimF.Close(); iAnimFileOpen = EFalse; }
    TInt r = OpenData(iGuiFs, iAnimF, _L("anims.bla"));
    if (r != KErrNone) return r;
    iAnimFileOpen = ETrue;

    TUint8 h0[16];
    TPtr8 p0(h0, 0, 16);
    r = iAnimF.Read(0, p0, 16);
    if (r != KErrNone || p0.Length() != 16) { iAnimF.Close(); iAnimFileOpen = EFalse; return r != KErrNone ? r : KErrCorrupt; }
    TInt n = (TInt)(h0[4] | (h0[5] << 8) | (h0[6] << 16) | (h0[7] << 24));
    if (n <= 0 || n > 2000) { iAnimF.Close(); iAnimFileOpen = EFalse; return KErrCorrupt; }
    TInt dirLen = 16 + 64 * n;
    TUint8* h = (TUint8*)User::Alloc(dirLen + 16);
    if (!h) { iAnimF.Close(); iAnimFileOpen = EFalse; return KErrNoMemory; }
    TPtr8 ph(h, 0, dirLen);
    r = iAnimF.Read(0, ph, dirLen);
    if (r != KErrNone || ph.Length() != dirLen) { User::Free(h); iAnimF.Close(); iAnimFileOpen = EFalse; return r != KErrNone ? r : KErrCorrupt; }
    if (BL4_AnimLoad(&iPack, h, dirLen) != 0) { User::Free(h); iAnimF.Close(); iAnimFileOpen = EFalse; return KErrCorrupt; }
    User::Free(iAnimHdr);
    iAnimHdr = h;
    iAnimOk = ETrue;
    return KErrNone;
    }

static TInt FindClip(const BL4AnimPack& aPack, const char* aName)
    {
    for (TInt i = 0; i < aPack.nClips; ++i)
        {
        const TUint8* e = BL4_AnimDir(&aPack, i);
        TInt k = 0;
        while (aName[k] && e[k] == (TUint8)aName[k]) ++k;
        if (!aName[k] && e[k] == 0) return i;
        }
    return -1;
    }

void CBruceContainer::ClipInfo(const BFSet* aSet, TInt aAnim, TInt* aNF, const TInt** aRoot, TInt* aNRoot)
    {
    *aNF = 0; *aRoot = NULL; *aNRoot = 0;
    TInt ci = aSet->clip[aAnim];
    if (ci < 0 || !iAnimOk) return;
    const TUint8* e = BL4_AnimDir(&iPack, ci);
    *aNF = (TInt)(e[36] | (e[37] << 8) | (e[38] << 16) | (e[39] << 24));
    if (!iRtData) return;
    for (TInt i = 0; i < iRtN; ++i)
        {
        const TUint8* r = iRtData + 8 + i * 40;
        if (Mem::Compare(r, 32, e, 32) == 0)
            {
            TUint32 n = (TUint32)(r[32] | (r[33] << 8) | (r[34] << 16) | (r[35] << 24));
            TUint32 off = (TUint32)(r[36] | (r[37] << 8) | (r[38] << 16) | (r[39] << 24));
            *aRoot = (const TInt*)(iRtData + off);
            *aNRoot = (TInt)n;
            return;
            }
        }
    }

int CBruceContainer::FindClipCb(void* aUser, const char* aName)
    { return FindClip(static_cast<CBruceContainer*>(aUser)->iPack, aName); }

void CBruceContainer::ClipInfoCb(void* aUser, const BFSet* aSet, int aAnim, int* aNF, const s32** aRoot, int* aNRoot)
    { static_cast<CBruceContainer*>(aUser)->ClipInfo(aSet, aAnim, aNF, aRoot, aNRoot); }

void CBruceContainer::SoundCb(void* aUser, int aSlot, int aSid, int aVol)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aUser);
    if (aSlot >= 0 && aSlot <= 1 && CBruceAudio::IsVoiceSid(aSid))
        c->iVoicePlaySeq[aSlot] = c->iBF.f[aSlot].animSeq;
    if (c->iAudio) c->iAudio->PlayFighter(aSlot, aSid, aVol);
    }

TInt CBruceContainer::LoadFightTables()
    {
    iFightOk = EFalse;
    RFs fs;
    TInt r = fs.Connect();
    if (r != KErrNone) return r;
    TInt sz = 0, err = 0;

    User::Free(iRtData);
    iRtData = ReadAll(fs, _L("anims.rt"), sz, err);
    iRtN = 0;
    if (iRtData && sz >= 8) iRtN = (TInt)(iRtData[4] | (iRtData[5] << 8) | (iRtData[6] << 16) | (iRtData[7] << 24));

    TInt hs = 0, he = 0;
    User::Free(iHud);       iHud       = ReadAll(fs, _L("hud.bin"), hs, he);
    iHudCount = 0;
    if (iHud && hs >= 8 && iHud[0] == 'B')
        {
        TInt n = iHud[4] | (iHud[5] << 8);
        if (n > KHudCacheMax) n = KHudCacheMax;
        const TUint8* hp = iHud + 8;
        const TUint8* hend = iHud + hs;
        for (TInt i = 0; i < n && hp + 8 <= hend; ++i)
            {
            TInt x = (short)(hp[0] | (hp[1] << 8));
            TInt y = (short)(hp[2] | (hp[3] << 8));
            TInt w = hp[4] | (hp[5] << 8);
            TInt h = hp[6] | (hp[7] << 8);
            if (hp + 8 + w * h * 4 > hend) break;
            iHudTab[i].x = x; iHudTab[i].y = y; iHudTab[i].w = w; iHudTab[i].h = h;
            iHudTab[i].px = (const TUint32*)(hp + 8);
            iHudCount = i + 1;
            hp += 8 + w * h * 4;
            }
        if (iHudCount > 0 && iHudTab[0].h <= 64)
            {
            const THudEntry& h0 = iHudTab[0];
            for (TInt y = 0; y < h0.h; ++y)
                {
                const TUint32* row = h0.px + y * h0.w;
                TInt x0 = h0.w, x1 = 0;
                for (TInt x = 0; x < h0.w; ++x)
                    {
                    if (row[x] >> 24) { if (x < x0) x0 = x; x1 = x + 1; }
                    }
                iHud0Span0[y] = (TInt16)x0;
                iHud0Span1[y] = (TInt16)x1;
                }
            }
        RebuildHudPack();
        // Allocate 3 dynamic single-word packed HUD slots (P1 nameplate, P2 nameplate, clock -> ~30 KB, 1 LDR/px!)
        User::Free(iHudDynPack); iHudDynPack = NULL;
        for (TInt i = 0; i < 3; ++i) iHudDynId[i] = -1;
        iHudDynPack = (TUint32*)User::Alloc(3 * KHudDynMaxPx * 4);
        }
    User::Free(iCams);      iCams      = ReadAll(fs, _L("cams.bin"), hs, he);
    User::Free(iCamMap);    iCamMap    = ReadAll(fs, _L("cammap.bin"), hs, he);
    BCamDrv_Reset(&iAcDrv);
    User::Free(iGTextData); iGTextData = ReadAll(fs, _L("gtext.bin"), hs, he);
    iGTok = (iGTextData && BG_Load(&iGT, iGTextData, hs) == 0);

    for (TInt i = 0; i < 4; ++i)
        {
        TBuf<24> nm;
        for (TInt k = 0; KSetFiles[i][k]; ++k) nm.Append((TChar)KSetFiles[i][k]);
        User::Free(iBSetData[i]);
        iBSetData[i] = ReadAll(fs, nm, sz, err);
        if (!iBSetData[i]) { fs.Close(); return err; }
        TInt wb = BF_SetWorkBytes(iBSetData[i], sz);
        if (wb < 0) { fs.Close(); return KErrCorrupt; }
        User::Free(iBSetWork[i]);
        iBSetWork[i] = (TUint8*)User::Alloc((wb + 3) & ~3);
        if (!iBSetWork[i]) { fs.Close(); return KErrNoMemory; }
        if (BF_SetLoad(&iBSet[i], iBSetData[i], sz, iBSetWork[i], wb) != 0) { fs.Close(); return KErrCorrupt; }
        for (TInt a = 0; a < iBSet[i].nAnim; ++a) iBSet[i].clip[a] = FindClip(iPack, iBSet[i].anim[a].clip);
        }

    static const char* const KAINames[8] = {
        "standard.bait", "counteria.bait", "Default.bait", "dummy.bait",
        "training_stand.bait", "training_attack.bait", "training_stun.bait", "standard_mancos.bait"
    };
    for (TInt i = 0; i < 8; ++i)
        {
        TBuf<28> nm;
        for (TInt k = 0; KAINames[i][k]; ++k) nm.Append((TChar)KAINames[i][k]);
        User::Free(iAIData[i]);
        iAIData[i] = ReadAll(fs, nm, sz, err);
        if (!iAIData[i] || BAI_Load(&iAITree[i], iAIData[i], sz) != 0)
            { fs.Close(); return iAIData[i] ? KErrCorrupt : err; }
        }
    fs.Close();

    BFHooks hk;
    hk.user = this;
    hk.clipInfo = ClipInfoCb;
    hk.sound = SoundCb;
    BF_Init(&iBF, 0, &hk); // Authentic Android 2-button Profile 0 (Punch='5' BP_A, Kick='0' BP_B; Hold Down+5/0 = Low)
    iFightOk = ETrue;
    return KErrNone;
    }

void CBruceContainer::RebuildHudPack()
    {
    User::Free(iHudPack);     iHudPack = NULL;
    User::Free(iHudScaled32); iHudScaled32 = NULL;
    for (TInt i = 0; i < 10; ++i) iHudPackOff[i] = -1;
    for (TInt i = 0; i < 9; ++i) { iHudDrawX[i] = 0; iHudDrawW[i] = 0; iHudScaled32Off[i] = -1; }
    if (iHudCount <= 0) return;

    const TBool isPortrait = (iRenderW < 320);
    TInt packN = (iHudCount < 9) ? iHudCount : 9;
    TInt totPx = 0, tot32Px = 0;
    for (TInt i = 0; i < packN; ++i)
        {
        if (isPortrait && i < 7)
            {
            iHudDrawX[i] = (iHudTab[i].x * iRenderW + 160) / 320;
            iHudDrawW[i] = (iHudTab[i].w * iRenderW + 160) / 320;
            if (iHudDrawW[i] < 1) iHudDrawW[i] = 1;
            tot32Px += iHudDrawW[i] * iHudTab[i].h;
            }
        else
            {
            iHudDrawX[i] = iHudTab[i].x;
            iHudDrawW[i] = iHudTab[i].w;
            }
        totPx += iHudDrawW[i] * iHudTab[i].h;
        }
    if (totPx <= 0) return;
    iHudPack = (TUint32*)User::Alloc(totPx * 4);
    if (isPortrait && tot32Px > 0) iHudScaled32 = (TUint32*)User::Alloc(tot32Px * 4);
    if (!iHudPack) return;

    TInt off = 0, off32 = 0;
    for (TInt i = 0; i < packN; ++i)
        {
        iHudPackOff[i] = off;
        const THudEntry& he = iHudTab[i];
        const TInt dw = iHudDrawW[i];
        const TBool doScale = (isPortrait && i < 7 && dw != he.w && he.w > 0);
        if (doScale && iHudScaled32) iHudScaled32Off[i] = off32;
        for (TInt y = 0; y < he.h; ++y)
            {
            const TUint32* row = he.px + y * he.w;
            TUint32* dst = iHudPack + off + y * dw;
            TUint32* dst32 = (doScale && iHudScaled32) ? (iHudScaled32 + off32 + y * dw) : NULL;
            TInt x0 = dw, x1 = 0;
            for (TInt x = 0; x < dw; ++x)
                {
                TUint32 c;
                if (!doScale)
                    {
                    c = row[x];
                    }
                else
                    {
                    TInt u = (x * he.w << 8) / dw;
                    TInt ix0 = u >> 8;
                    if (ix0 >= he.w) ix0 = he.w - 1;
                    TInt ix1 = (ix0 + 1 < he.w) ? (ix0 + 1) : ix0;
                    TInt fx = u & 255, ifx = 256 - fx;
                    TUint32 p0 = row[ix0], p1 = row[ix1];
                    TInt a0 = (TInt)(p0 >> 24), a1 = (TInt)(p1 >> 24);
                    TInt sa = (a0 * ifx + a1 * fx + 128) >> 8;
                    if (sa <= 0)
                        {
                        c = 0u;
                        }
                    else
                        {
                        TInt w0 = a0 * ifx, w1 = a1 * fx, ws = w0 + w1;
                        if (ws <= 0) c = 0u;
                        else
                            {
                            TInt sr = ((TInt)((p0 >> 16) & 255u) * w0 + (TInt)((p1 >> 16) & 255u) * w1 + (ws >> 1)) / ws;
                            TInt sg = ((TInt)((p0 >> 8) & 255u)  * w0 + (TInt)((p1 >> 8) & 255u)  * w1 + (ws >> 1)) / ws;
                            TInt sb = ((TInt)(p0 & 255u)         * w0 + (TInt)(p1 & 255u)         * w1 + (ws >> 1)) / ws;
                            if (sa > 255) sa = 255; if (sr > 255) sr = 255; if (sg > 255) sg = 255; if (sb > 255) sb = 255;
                            c = ((TUint32)sa << 24) | ((TUint32)sr << 16) | ((TUint32)sg << 8) | (TUint32)sb;
                            }
                        }
                    }
                if (dst32) dst32[x] = c;
                TUint32 a5 = c >> 27;
                if (a5)
                    {
                    TUint32 c565 = ((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu);
                    dst[x] = (a5 << 16) | c565;
                    if (x < x0) x0 = x;
                    x1 = x + 1;
                    }
                else dst[x] = 0u;
                }
            if (y < 64)
                {
                iHudSpan0[i][y] = (TInt16)x0;
                iHudSpan1[i][y] = (TInt16)x1;
                if (i == 0) { iHud0Span0[y] = (TInt16)x0; iHud0Span1[y] = (TInt16)x1; }
                }
            }
        off += dw * he.h;
        if (doScale && iHudScaled32) off32 += dw * he.h;
        }
    }

TInt CBruceContainer::EnsureFightCoreLoaded()
    {
    if (iFightCoreLoaded) return KErrNone;
    TInt r = LoadAnimDir();
    if (r != KErrNone) return r;
    r = LoadFightTables();
    if (r != KErrNone) return r;
    iFightCoreLoaded = ETrue;
    return KErrNone;
    }

void CBruceContainer::FreeSceneMem()
    {
    if (iSceneChunkOpen)
        {
        iSceneChunk.Close();
        iSceneChunkOpen = EFalse;
        }
    else
        {
        User::Free(iSceneData);
        }
    iSceneData = NULL;
    iSceneCap = 0;
    Mem::FillZ(&iScene, sizeof(iScene));
    iHasAnim = EFalse;
    }

void CBruceContainer::FreeModelMem(TInt aSlot)
    {
    if (aSlot < 0 || aSlot > 1) return;
    if (iModelChunkOpen[aSlot])
        {
        iModelChunk[aSlot].Close();
        iModelChunkOpen[aSlot] = EFalse;
        }
    else
        {
        User::Free(iModelData[aSlot]);
        }
    iModelData[aSlot] = NULL;
    Mem::FillZ(&iModel[aSlot], sizeof(iModel[aSlot]));
    }

TInt CBruceContainer::LoadArena(TInt aIdx)
    {
    if (aIdx < 0 || aIdx >= (TInt)BL_NUM_ARENAS) aIdx = 2;
    iSceneMs = 0;
    iBgValid = EFalse;
    iStable = 0;
    if (iArena == aIdx && iSceneData && iLoadedArenaMaxTex == iArenaMaxTex) return KErrNone;

    // Symbian RChunk returns 100% of previous 6-11 MB arena pages directly to OS (eliminates 8+ MB RHeap fragmentation!)
    FreeSceneMem();
    iArena = -1;
    iLoadedArenaMaxTex = 0;
    User::Heap().Compress();

    RFs fs;
    TInt r = fs.Connect();
    if (r != KErrNone) return r;
    const char* fn = KArenas[aIdx].file;
    TBuf<40> name;
    for (TInt i = 0; fn[i]; ++i) name.Append((TChar)fn[i]);
    RFile f;
    r = OpenData(fs, f, name);
    if (r != KErrNone) { fs.Close(); return r; }
    TInt fileSize = 0;
    r = f.Size(fileSize);
    TInt readSize = fileSize;
    if (r == KErrNone && fileSize >= 32)
        {
        TUint8 hdr[32];
        TPtr8 hp(hdr, 0, 32);
        r = f.Read(0, hp, 32);
        if (r == KErrNone && hp.Length() == 32)
            {
            TInt p512 = (TInt)BL4_ScenePrefix512(hdr, (TUint32)fileSize);
            if (iArenaMaxTex <= 512)
                {
                readSize = p512;
                }
            else if (readSize > p512)
                {
                // Symbian OomMonitor (SYBOOM) kills foreground apps if free system RAM drops < ~2-3 MB!
                // Keep >= 6 MB system RAM headroom before allocating a large 1024px Ultra arena.
                TInt ramFree = 0;
                HAL::Get(HALData::EMemoryRAMFree, ramFree);
                if (ramFree > 0 && (ramFree - readSize) < (6 * 1024 * 1024))
                    {
                    FlushAnimCache();
                    User::Heap().Compress();
                    HAL::Get(HALData::EMemoryRAMFree, ramFree);
                    }
                if (ramFree > 0 && (ramFree - readSize) < (6 * 1024 * 1024))
                    {
                    readSize = p512;
                    }
                }
            }
        }
    if (r == KErrNone)
        {
        TInt allocSz = (readSize + 4095) & ~4095;
        if (allocSz < 4096) allocSz = 4096;
        if (iSceneChunk.CreateLocal(allocSz, allocSz) == KErrNone)
            {
            iSceneChunkOpen = ETrue;
            iSceneData = iSceneChunk.Base();
            }
        else
            {
            iSceneData = (TUint8*)User::Alloc(readSize + 16);
            }
        if (!iSceneData && readSize > 0)
            {
            // Flush anim LRU cache & compress heap on low-RAM phone before retrying allocation
            FlushAnimCache();
            User::Heap().Compress();
            if (iSceneChunk.CreateLocal(allocSz, allocSz) == KErrNone)
                {
                iSceneChunkOpen = ETrue;
                iSceneData = iSceneChunk.Base();
                }
            else
                {
                iSceneData = (TUint8*)User::Alloc(readSize + 16);
                }
            }
        if (!iSceneData && readSize > 0)
            {
            // Fallback safety: if 1024px Ultra fails to allocate, retry with 512px prefix!
            if (iArenaMaxTex > 512)
                {
                TUint8 hdr[32];
                TPtr8 hp(hdr, 0, 32);
                if (f.Read(0, hp, 32) == KErrNone && hp.Length() == 32)
                    {
                    TInt p512 = (TInt)BL4_ScenePrefix512(hdr, (TUint32)fileSize);
                    if (p512 < readSize)
                        {
                        readSize = p512;
                        allocSz = (readSize + 4095) & ~4095;
                        if (iSceneChunk.CreateLocal(allocSz, allocSz) == KErrNone)
                            {
                            iSceneChunkOpen = ETrue;
                            iSceneData = iSceneChunk.Base();
                            }
                        else
                            {
                            iSceneData = (TUint8*)User::Alloc(readSize + 16);
                            }
                        }
                    }
                }
            }
        if (iSceneData) iSceneCap = readSize + 16;
        else r = KErrNoMemory;
        }
    if (r == KErrNone)
        {
        TPtr8 p(iSceneData, 0, readSize);
        r = f.Read(0, p, readSize);
        if (r == KErrNone && p.Length() != readSize) r = KErrCorrupt;
        }
    f.Close();
    fs.Close();
    if (r != KErrNone)
        {
        FreeSceneMem();
        return r;
        }
    if (BL4_LoadScene(&iScene, iSceneData, readSize) != 0)
        {
        FreeSceneMem();
        return KErrCorrupt;
        }
    // In-place un-tile <=512px RGB565 scene mips (0 extra RAM, bit-exact, 2-insn linear texel fetch on E72!)
    BL4_LinearizeSceneTex(&iScene, iSceneData, readSize);
    iHasAnim = EFalse;
    for (TInt i = 0; i < iScene.nObjs; ++i) if (iScene.obj[i].an) iHasAnim = ETrue;
    iArena = aIdx;
    iLoadedArenaMaxTex = (readSize < fileSize) ? 512 : iArenaMaxTex;
    return KErrNone;
    }

TInt CBruceContainer::LoadFighter(TInt aSlot, TInt aCharIdx)
    {
    if (aCharIdx < 0 || aCharIdx >= 15) aCharIdx = 0;
    if (iCharIdx[aSlot] == aCharIdx && iModelData[aSlot]) return KErrNone;

    FreeModelMem(aSlot);
    User::Free(iModelDif565[aSlot]);
    iModelDif565[aSlot] = NULL;
    iCharIdx[aSlot] = -1;
    iCps[aSlot].active = 0;

    RFs fs;
    TInt r = fs.Connect();
    if (r != KErrNone) return r;
    TInt size = 0;
    TBuf<40> mname;
    ModelFileName(aCharIdx, mname);
    RFile f;
    r = OpenData(fs, f, mname);
    if (r != KErrNone) { fs.Close(); return r; }
    r = f.Size(size);
    TUint8* d = NULL;
    if (r == KErrNone && size > 0)
        {
        TInt allocSz = (size + 4095) & ~4095;
        if (iModelChunk[aSlot].CreateLocal(allocSz, allocSz) == KErrNone)
            {
            iModelChunkOpen[aSlot] = ETrue;
            d = iModelChunk[aSlot].Base();
            }
        else
            {
            d = (TUint8*)User::Alloc(size + 16);
            }
        if (!d) r = KErrNoMemory;
        }
    if (r == KErrNone && d)
        {
        TPtr8 p(d, 0, size);
        r = f.Read(0, p, size);
        if (r == KErrNone && p.Length() != size) r = KErrCorrupt;
        }
    f.Close();
    fs.Close();
    if (r != KErrNone || !d)
        {
        if (iModelChunkOpen[aSlot]) { iModelChunk[aSlot].Close(); iModelChunkOpen[aSlot] = EFalse; }
        else User::Free(d);
        return r != KErrNone ? r : KErrNoMemory;
        }
    BL4Model nm;
    Mem::FillZ(&nm, sizeof(nm));
    if (BL4_Load(&nm, d, size) != 0)
        {
        if (iModelChunkOpen[aSlot]) { iModelChunk[aSlot].Close(); iModelChunkOpen[aSlot] = EFalse; }
        else User::Free(d);
        return KErrCorrupt;
        }
    // In-place 4x4 tile swizzle (0 extra RAM, bit-exact, kills 4KB L1D cache thrashing on E72!)
    BL4_TileModelTex(&nm, d, size);
    // Build 4x4-tiled <=256px RGB565 diffuse pyramid for L1 turbo path (4x smaller -> fits E72 32KB L1D!)
    TInt needU16 = 0;
    for (TInt p = 0; p < nm.nParts; ++p)
        {
        const BL4Tex& T = nm.tex[p];
        TInt sh = 0;
        while (sh + 1 < T.nlev && ((T.w >> sh) > 256 || (T.h >> sh) > 256)) ++sh;
        for (TInt k = sh; k < T.nlev; ++k) if (T.lev[k]) needU16 += (T.w >> k) * (T.h >> k);
        }
    if (needU16 > 0)
        {
        iModelDif565[aSlot] = (TUint16*)User::Alloc(needU16 * 2);
        if (iModelDif565[aSlot]) BL4_BuildCharDif565(&nm, iModelDif565[aSlot], needU16);
        }
    iModelData[aSlot] = d;
    iModel[aSlot] = nm;
    iCharIdx[aSlot] = aCharIdx;
    SyncDevIntroOutroFromProfile(aSlot);
    BL4_PoseBind(&iModel[aSlot], &iPose[aSlot]);
    // Initialize authentic CConstrainedParticleSystem hair/sash/beard physics rig (PHY1 chunk)
    BL4_CPS_Init(&iCps[aSlot], &iModel[aSlot]);
    return KErrNone;
    }

void CBruceContainer::FlushAnimCache()
    {
    for (TInt i = 0; i < KAnimCacheSlots; ++i)
        {
        if (iAnimCache[i].data) { User::Free(iAnimCache[i].data); iAnimCache[i].data = NULL; }
        iAnimCache[i].clipIdx = -1;
        iAnimCache[i].size = 0;
        iAnimCache[i].stamp = 0;
        }
    iAnimCacheBytes = 0;
    for (TInt s = 0; s < 2; ++s)
        {
        iClipBuf[s] = NULL;
        iPrevBuf[s] = NULL;
        iClipIdx[s] = -1;
        iPrevClipIdx[s] = -1;
        iPrevHave[s] = 0;
        }
    }

TUint8* CBruceContainer::GetCachedClip(TInt aIdx, TInt& aErr)
    {
    aErr = KErrNone;
    // 1. Hot LRU cache hit -> ZERO microSD I/O, ZERO heap alloc during combat!
    for (TInt i = 0; i < KAnimCacheSlots; ++i)
        {
        if (iAnimCache[i].clipIdx == aIdx && iAnimCache[i].data)
            {
            iAnimCache[i].stamp = ++iAnimCacheClock;
            return iAnimCache[i].data;
            }
        }
    if (!iAnimFileOpen)
        {
        aErr = OpenData(iGuiFs, iAnimF, _L("anims.bla"));
        if (aErr != KErrNone) return NULL;
        iAnimFileOpen = ETrue;
        }
    const TUint8* e = BL4_AnimDir(&iPack, aIdx);
    TUint32 off, size;
    BL4_AnimRange(e, &off, &size);
    TInt need = (TInt)size;
    // Evict LRU non-pinned slots until cache stays under 1.5 MB budget and has a free slot
    TInt slot = -1;
    for (;;)
        {
        slot = -1;
        for (TInt i = 0; i < KAnimCacheSlots; ++i) if (!iAnimCache[i].data) { slot = i; break; }
        if (slot >= 0 && (iAnimCacheBytes + need <= KAnimCacheMaxBytes)) break;
        TInt vic = -1;
        TUint32 bestSt = 0xFFFFFFFFu;
        for (TInt i = 0; i < KAnimCacheSlots; ++i)
            {
            if (!iAnimCache[i].data) continue;
            TInt ci = iAnimCache[i].clipIdx;
            if (ci == iClipIdx[0] || ci == iClipIdx[1] || ci == iPrevClipIdx[0] || ci == iPrevClipIdx[1]) continue;
            if (iAnimCache[i].stamp <= bestSt) { bestSt = iAnimCache[i].stamp; vic = i; }
            }
        if (vic < 0) break;
        User::Free(iAnimCache[vic].data);
        iAnimCache[vic].data = NULL;
        iAnimCache[vic].clipIdx = -1;
        iAnimCacheBytes -= iAnimCache[vic].size;
        if (iAnimCacheBytes < 0) iAnimCacheBytes = 0;
        iAnimCache[vic].size = 0;
        iAnimCache[vic].stamp = 0;
        }
    if (slot < 0) { aErr = KErrNoMemory; return NULL; }
    TUint8* d = (TUint8*)User::Alloc(need + 16);
    if (!d) { aErr = KErrNoMemory; return NULL; }
    TPtr8 p(d, 0, need);
    aErr = iAnimF.Read((TInt)off, p, need);
    if (aErr != KErrNone || p.Length() != need)
        {
        User::Free(d);
        if (aErr == KErrNone) aErr = KErrCorrupt;
        return NULL;
        }
    iAnimCache[slot].clipIdx = aIdx;
    iAnimCache[slot].data = d;
    iAnimCache[slot].size = need;
    iAnimCache[slot].stamp = ++iAnimCacheClock;
    iAnimCacheBytes += need;
    return d;
    }

TInt CBruceContainer::SelectClip(TInt aSlot, TInt aIdx)
    {
    if (!iAnimOk || iPack.nClips <= 0) return KErrNotReady;
    while (aIdx < 0) aIdx += iPack.nClips;
    aIdx %= iPack.nClips;
    TInt r = KErrNone;
    TUint8* d = GetCachedClip(aIdx, r);
    if (!d) return r;
    const TUint8* e = BL4_AnimDir(&iPack, aIdx);
    iPrevBuf[aSlot] = iClipBuf[aSlot];
    iPrevClipIdx[aSlot] = iClipIdx[aSlot];
    iPrevClip[aSlot] = iClip[aSlot];
    iPrevBind[aSlot] = iBind[aSlot];
    iPrevHave[aSlot] = (iClipBuf[aSlot] != NULL);
    iClipBuf[aSlot] = d;
    BL4_ClipFromData(e, d, &iClip[aSlot]);
    iClipIdx[aSlot] = aIdx;
    iFrame16[aSlot] = 0;
    BL4_AnimBind(&iModel[aSlot], &iClip[aSlot], &iBind[aSlot]);
    return KErrNone;
    }

void CBruceContainer::SetupAudio()
    {
    if (!iAudio || !iFightOk) return;
    TUint8 mask[40];
    Mem::FillZ(mask, sizeof(mask));
    BF_SoundMask(&iBF.f[0], mask, sizeof(mask));
    BF_SoundMask(&iBF.f[1], mask, sizeof(mask));
    if (iGTok)
        {
        for (TInt a = 0; a < iGT.nAnim; ++a)
            for (TInt k = 0; k < iGT.anim[a].nSnd; ++k)
                {
                TInt sid = iGT.anim[a].snd[k].sid;
                if ((sid >> 3) < 40) mask[sid >> 3] |= (TUint8)(1 << (sid & 7));
                }
        }
    iAudio->SetNeeded(mask, sizeof(mask));
    }

void CBruceContainer::ApplyModes()
    {
    if (!iFightOk) return;
    for (TInt s = 0; s < 2; ++s)
        {
        const FightCharDef& cd = KFightChars[KListIdx[iCharIdx[s]]];
        if (iMode[s] == 0) BF_SetAI(&iBF, s, NULL, NULL, 0, 0);
        else BF_SetAI(&iBF, s, &iAITree[iMode[s] - 1], (const BFProfile*)cd.prof, cd.nProf, iAiLevel);
        BF_ClearInput(&iBF, s);
        }
    iCtrl = (iMode[0] == 0) ? 0 : (iMode[1] == 0 ? 1 : 0);
    }

void CBruceContainer::SetupFighters()
    {
    if (!iFightOk) return;
    for (TInt s = 0; s < 2; ++s)
        {
        iClipBuf[s] = NULL;
        iPrevBuf[s] = NULL;
        iPrevHave[s] = 0;
        iClipIdx[s] = -1;
        iPrevClipIdx[s] = -1;
        iSeenSeq[s] = 0xFFFFFFFFu;
        iManual[s] = 0;
        }
    for (TInt s = 0; s < 2; ++s)
        {
        const FightCharDef& cd = KFightChars[KListIdx[iCharIdx[s]]];
        if (s == 0 && iActiveReq.useCustomStyle)
            {
            // Style Editor custom Bruce Lee move tags!
            BF_SetFighter(&iBF, 0, &iBSet[SetIndex(cd.set)], iActiveReq.customUniques, 8);
            }
        else
            {
            BF_SetFighter(&iBF, s, &iBSet[SetIndex(cd.set)], cd.uniques, cd.nUniques);
            }
        BF_SetFree(&iBF, s, cd.intro, cd.nIntro, cd.victory, cd.nVictory, cd.defeat);
        iBF.f[s].disp16 = cd.disp16;
        iBF.f[s].rad16  = cd.rad16;
        iBF.f[s].infHealth = iActiveReq.isTraining ? 1 : 0;
        iBF.f[s].immortal  = iActiveReq.isTraining ? 1 : 0;
        iBF.f[s].disabledCats = 0;
        iBF.f[s].infRage = (s == 0 ? iActiveReq.p1InfRage : iActiveReq.oppInfRage) ? 1 : 0;
        }
    BF_ApplyVersions(&iBF, KAnmVersions, KNumAnmVersions,
                     KFightChars[KListIdx[iCharIdx[0]]].skel,
                     KFightChars[KListIdx[iCharIdx[1]]].skel,
                     FindClipCb, this);
    ApplyModes();
    if (iAudio) { iAudio->StopFightSfx(); iAudio->SetFightSfxPaused(EFalse); }
    SetupAudio();

    BFMatchCfg mc;
    const TBool noCine = (iActiveReq.isTraining || iActiveReq.isAttract);
    mc.toWin        = iActiveReq.roundsToWin > 0 ? iActiveReq.roundsToWin : 1;
    mc.timeSec      = iActiveReq.timeSec >= 0 ? iActiveReq.timeSec : 60;
    mc.intro1       = noCine ? 0 : 1;
    mc.intro2       = noCine ? 0 : 1;
    mc.victory1     = noCine ? 0 : 1;
    mc.victory2     = noCine ? 0 : 1;
    mc.readyText    = noCine ? 0 : 1;
    mc.resultText   = noCine ? 0 : 1;
    mc.infinite     = iActiveReq.isTraining ? 1 : 0;
    mc.loseOnTimeUp = (iActiveReq.timeAttackLimitSec > 0) ? 1 : 0;
    mc.isAttract    = iActiveReq.isAttract ? 1 : 0;

    iSimMs = 1000;
    iBF.lastNow = (TUint32)iSimMs;
    // Seed RNG & apply Dev Menu Intro/Outro overrides BEFORE BF_MatchStart so Intro 1 randomizes authentically!
    iBF.mRng = (iAppMs ^ 0x9E3779B9u) | 1u;
    ApplyDevOverrides();
    BF_MatchStart(&iBF, (TUint32)iSimMs, &mc, 0);

    TInt startHp = (iActiveReq.p1StartHealth >= 1 && iActiveReq.p1StartHealth <= 100) ? iActiveReq.p1StartHealth : 100;
    iBF.f[0].health = startHp;
    if (iBF.f[0].infRage) iBF.f[0].rage = 100;
    if (iBF.f[1].infRage) iBF.f[1].rage = 100;
    HudReset(startHp);

    // Reset hair/belt CPS particle systems cleanly for both fighters
    BL4_CPS_Reset(&iCps[0]);
    BL4_CPS_Reset(&iCps[1]);

    BCamDrv_Reset(&iAcDrv);
    iCs[0] = -100 * 65536; iCs[1] = 0; iCs[2] = 100 * 65536; iCs[3] = 0;
    iLastUx = 65536; iLastUy = 0;
    iWasAnimCam = EFalse;
    iKoVoiceCut[0] = iKoVoiceCut[1] = EFalse;
    iVoicePlaySeq[0] = iVoicePlaySeq[1] = 0xFFFFFFFFu;
    iCsAcc = 0; iCsState = -1; iShakeT0 = -100000; iHitSeen = 0;
    iBgValid = EFalse; iStable = 0;
    iMatchStartMs = iSimMs;

    if (iTrainLesson >= 1 && iTrainLesson < BL_NUM_TRAININGS) ApplyTrainingStep();
    ApplyAnimChanges();
    }

void CBruceContainer::StartFightMatch(const BLMatchReq& aReq)
    {
    UnloadStyle3d();
    iReplayBgActive = EFalse;
    iActiveReq = aReq;
    iFightActive = EFalse;
    iFightPaused = EFalse;
    iDev = EFalse;
    iDevPreviewLive = EFalse;
    iBenchState = 0;
    iFreeLook = EFalse;
    iFreeKeys = 0;
    iCamLockMode = 0;
    iSimPause = EFalse;
    iPendingArena = -1;
    iPendingChar[0] = iPendingChar[1] = -1;
    iPendingClip[0] = iPendingClip[1] = 0;
    ReleaseGameKeys();

    // Free 100% of GUI texture & text cache RAM BEFORE loading 3D arena + fighter models!
    BLGT_FlushCache(&iGuiTex);
    BLC_FlushTextCache(&iCanvas);
    iGuiTex.maxCacheBytes = 1536u * 1024u; // tight 1.5 MB cap during Pause in fight!

    if (EnsureFightCoreLoaded() != KErrNone)
        {
        BLApp_OnPauseRequest(&iApp);
        return;
        }

    // Allocate static arena cache buffers on-demand for active fight
    const TInt pix = 320 * 240;
    if (!iBgFb) iBgFb = (TUint32*)User::Alloc(pix * 4);
    if (!iBgZb) iBgZb = (TUint16*)User::Alloc(pix * 2);
    iBgValid = EFalse;
    iStable = 0;

    TInt p1App = (aReq.p1ListIdx >= 0 && aReq.p1ListIdx < BL_NUM_CHARS) ? KCharMeta[aReq.p1ListIdx].appIdx : 0;
    TInt p2App = (aReq.p2ListIdx >= 0 && aReq.p2ListIdx < BL_NUM_CHARS) ? KCharMeta[aReq.p2ListIdx].appIdx : 10;

    if (LoadArena(aReq.sceneryIdx) != KErrNone) { AbortFightMatch(); return; }
    if (LoadFighter(0, p1App) != KErrNone)      { AbortFightMatch(); return; }
    if (LoadFighter(1, p2App) != KErrNone)      { AbortFightMatch(); return; }

    iMode[0] = aReq.isAttract ? 1 : 0; // Attract Mode = AI vs AI; normal modes = Human P1
    iMode[1] = (aReq.p2AiMode >= 1 && aReq.p2AiMode <= 8) ? aReq.p2AiMode : 1;
    iAiLevel = (aReq.aiLevel >= 0 && aReq.aiLevel <= 4) ? aReq.aiLevel : 0;
    iCtrl = 0;

    iTrainLesson = (aReq.trainLesson >= 1 && aReq.trainLesson < BL_NUM_TRAININGS) ? aReq.trainLesson : 0;
    iTrainStep = 0;
    iTrainStepDone = EFalse;
    iTrainHoldMs = 0;

    SetupFighters();

    if (iAudio && !aReq.isAttract && iArena >= 0 && iArena < (TInt)BL_NUM_ARENAS)
        iAudio->PlayMusic(KArenas[iArena].music);
    iFightActive = ETrue;
    iHaveLast = EFalse;
    }

void CBruceContainer::AbortFightMatch()
    {
    ReleaseGameKeys();
    UnloadStyle3d();
    iFightActive = EFalse;
    iFightPaused = EFalse;
    iReplayBgActive = EFalse;
    iDev = EFalse;
    iDevPreviewLive = EFalse;
    iBenchState = 0;
    iFreeLook = EFalse;
    iFreeKeys = 0;
    iCamLockMode = 0;
    iSimPause = EFalse;
    iHasPendingReq = EFalse;
    iTrainLesson = 0;
    iBgValid = EFalse;
    iStable = 0;
    FlushAnimCache();
    for (TInt s = 0; s < 2; ++s)
        {
        FreeModelMem(s);
        User::Free(iModelDif565[s]); iModelDif565[s] = NULL;
        iCharIdx[s] = -1;
        iCps[s].active = 0;
        }
    // CRITICAL E72 RAM FIX: free arena + scene cache + pause snapshot + fight-only SFX immediately!
    FreeSceneMem(); iArena = -1; iLoadedArenaMaxTex = 0;
    User::Free(iBgFb);      iBgFb = NULL;
    User::Free(iBgZb);      iBgZb = NULL;
    User::Free(iPauseFb);   iPauseFb = NULL;
    User::Free(iModeHudPack); iModeHudPack = NULL;
    iModeHudKey[0] = 0;
    iModeHudLang = -1;
    if (iAudio)
        {
        iAudio->StopFightSfx();
        iAudio->SetFightSfxPaused(EFalse);
        TUint8 zeroMask[40];
        Mem::FillZ(zeroMask, sizeof(zeroMask));
        iAudio->SetNeeded(zeroMask, sizeof(zeroMask)); // keeps menu SFX (iKeep), releases fight PCMs!
        }
    iGuiTex.maxCacheBytes = 8u * 1024u * 1024u;
    User::Heap().Compress();
    }

// =====================================================================================
//  Style Editor Live 3D Bruce Lee Preview (CStyleEditor::Update @ 0x1f067c)
// =====================================================================================
TInt CBruceContainer::EnsureStyle3dLoaded()
    {
    if (iStyle3dActive && iModelData[0] && iFightCoreLoaded) return KErrNone;
    if (iFightActive || iReplayBgActive) AbortFightMatch();
    // Flush GUI/text caches BEFORE loading 3D fighter model (zero arena ever allocated!)
    BLGT_FlushCache(&iGuiTex);
    BLC_FlushTextCache(&iCanvas);
    TInt r = EnsureFightCoreLoaded();
    if (r != KErrNone) return r;
    // Load Bruce Lee (player's selected Bruce skin if Bruce 1..4, else Bruce D Kimono = appIdx 3)
    TInt bruceApp = (iApp.p1Char >= 0 && iApp.p1Char <= 3) ? KCharMeta[iApp.p1Char].appIdx : 3;
    r = LoadFighter(0, bruceApp);
    if (r != KErrNone) return r;
    iStyle3dActive = ETrue;
    iStyleAnimName[0] = 0;
    iStyleFrame16 = 0;
    iStyleClipIdx = -1;
    iManual[0] = 1;
    return KErrNone;
    }

void CBruceContainer::UnloadStyle3d()
    {
    if (!iStyle3dActive) return;
    iStyle3dActive = EFalse;
    iStyleAnimName[0] = 0;
    iStyleFrame16 = 0;
    iStyleClipIdx = -1;
    iManual[0] = 0;
    FlushAnimCache();
    FreeModelMem(0);
    User::Free(iModelDif565[0]); iModelDif565[0] = NULL;
    iCharIdx[0] = -1;
    iCps[0].active = 0;
    User::Heap().Compress();
    }

void CBruceContainer::RenderStyle3d(const char* aAnimName, TInt aDtMs)
    {
    if (!iStyle3dActive || !iModelData[0] || !iAnimOk || !iFightOk) return;
    iCtx.fb16 = 0;
    iFrameIs16 = EFalse;
    const char* want = (aAnimName && aAnimName[0]) ? aAnimName : "idle2";

    // 1. Draw authentic Style Editor dojo background (valid artwork is 480x320 inside 512x512 texture!) & clear depth buffer
    BLGuiImg bgImg;
    if (BLGT_Get(&iGuiTex, "bl_gui_styleeditor", &bgImg))
        {
        const TInt srcW = (bgImg.w >= 480) ? 480 : bgImg.w;
        const TInt srcH = (bgImg.h >= 320) ? 320 : bgImg.h;
        if (iRenderW < iRenderH) BLC_DrawSpriteCover(&iCanvas, &bgImg, 0, 0, srcW, srcH, 255, false);
        else                     BLC_DrawSprite(&iCanvas, &bgImg, 0, 0, 480, 320, 0, 0, srcW, srcH, 255, 255, 255, 255, false);
        }
    else
        {
        Mem::FillZ(iFb, iRenderW * iRenderH * 4);
        }
    Mem::FillZ(iZb, iRenderW * iRenderH * 2);
    // CRITICAL: Invalidate per-frame bl4 skin cache (g_swCache) and disable fight floor clamp!
    // Without BL4_BeginFrame(), Bruce's skinned body stays frozen on frame 0 while rigid hair (part 1) animates solo!
    BL4_BeginFrame(&iCtx);
    iCtx.floorClampOn = 0;

    // 2. Switch clip cleanly whenever selected Style Editor move changes
    if (!StrEqI(iStyleAnimName, want) || !iClipBuf[0])
        {
        TInt k = 0;
        while (want[k] && k + 1 < (TInt)sizeof(iStyleAnimName)) { iStyleAnimName[k] = want[k]; ++k; }
        iStyleAnimName[k] = 0;

        TInt ai = BF_FindAnim(&iBSet[0], want);
        TInt ci = (ai >= 0) ? iBSet[0].clip[ai] : FindClip(iPack, want);
        if (ci < 0)
            {
            ai = BF_FindAnim(&iBSet[0], "idle2");
            ci = (ai >= 0) ? iBSet[0].clip[ai] : 0;
            }
        if (ci >= 0 && SelectClip(0, ci) == KErrNone)
            {
            iPrevHave[0] = 0;
            iStyleClipIdx = ci;
            iStyleFrame16 = 0;
            BL4_CPS_Reset(&iCps[0]);
            }
        }

    // 3. Advance looping animation (hold end frame briefly on attack previews so move reads clearly)
    if (iClipBuf[0])
        {
        const TInt nf = iClip[0].nFrames;
        const TInt last = (nf > 1) ? ((nf - 1) << 16) : 0;
        const TBool isIdle = StrEqI(iStyleAnimName, "idle2");
        iStyleFrame16 += (TInt)(((TInt64)aDtMs * 30 * 65536) / 1000);
        if (isIdle)
            {
            if (last > 0 && iStyleFrame16 > last) { iStyleFrame16 %= last; BL4_CPS_Reset(&iCps[0]); }
            }
        else
            {
            const TInt cycle = last + (12 << 16); // ~400ms hold before repeating move
            if (cycle > 0 && iStyleFrame16 > cycle) { iStyleFrame16 = 0; BL4_CPS_Reset(&iCps[0]); }
            }
        iFrame16[0] = (iStyleFrame16 > last) ? last : iStyleFrame16;
        }
    MakePose(0);

    // 4. Exact CStyleEditor::Update camera (L170333) on landscape; portrait auto-frames Bruce cleanly above move box / centered!
    TInt eye[3] = { -225 * 65536, -100 * 65536, 75 * 65536 };
    TInt tgt[3] = { 0, -100 * 65536, 75 * 65536 };
    TInt camCyPx = iRenderH >> 1;
    const TInt styleFoc = (iRenderW == 320) ? 231 : ((231 * iRenderW + 160) / 320);
    if (iRenderW < iRenderH)
        {
        if (iApp.screen == BLSCR_STYLE_PICK)
            {
            if (iApp.stylePreviewFull)
                {
                eye[0] = -245 * 65536; eye[1] = 0; eye[2] = 82 * 65536;
                tgt[0] = 0;            tgt[1] = 0; tgt[2] = 82 * 65536;
                camCyPx = 152;
                }
            else
                {
                // Frame full-body Bruce centered cleanly in the upper dojo space (y=24..138) above the y=142 move box
                eye[0] = -280 * 65536; eye[1] = 0; eye[2] = 82 * 65536;
                tgt[0] = 0;            tgt[1] = 0; tgt[2] = 82 * 65536;
                camCyPx = 88;
                }
            }
        else
            {
            // BLSCR_STYLE_EDITOR / BLSCR_STYLE_SUBCAT: stand clearly on left side of dojo next to right-aligned menu
            eye[0] = -235 * 65536; eye[1] = -72 * 65536; eye[2] = 82 * 65536;
            tgt[0] = 0;            tgt[1] = -72 * 65536; tgt[2] = 82 * 65536;
            camCyPx = 150;
            }
        }
    BL4_CamLookAt(&iCtx.cam, eye, tgt, styleFoc);
    iCtx.cam.cx = (iRenderW >> 1) << 16;
    iCtx.cam.cy = camCyPx << 16;

    // Studio warm-dojo lighting for full Q1 normal-mapped + specular shader
    iCtx.light.dir[0] = -37837; iCtx.light.dir[1] = -37837; iCtx.light.dir[2] = 37837;
    iCtx.light.col[0] = 62000;  iCtx.light.col[1] = 60000;  iCtx.light.col[2] = 56000;
    iCtx.light.amb[0] = 26000;  iCtx.light.amb[1] = 24000;  iCtx.light.amb[2] = 22000;

    TInt pl[12];
    BL4_MatYaw(pl, 0, 0, 0, 0); // CFighter::SetPosToOrigin: Bruce stands left-of-center facing right (-y)
    if (iCpsEnabled && iCps[0].active) BL4_CPS_Step(&iCps[0], &iModel[0], &iPose[0], pl, aDtMs, 0.0f);
    if (iShadows) { BL4_ShadowBegin(&iCtx); BL4_DrawShadow(&iCtx, &iModel[0], &iPose[0], pl, 0); }
    BL4_DrawModel(&iCtx, &iModel[0], &iPose[0], pl);
    }

// =====================================================================================
//  Guided Training Lesson Progression & Crisp Banner
// =====================================================================================
void CBruceContainer::ApplyTrainingStep()
    {
    if (iTrainLesson < 1 || iTrainLesson >= BL_NUM_TRAININGS) return;
    const BLTrainLesson& les = KTrainLessons[iTrainLesson];
    if (iTrainStep < 0 || iTrainStep >= les.stepCount) return;
    const BLTrainStep& st = KTrainSteps[les.stepStart + iTrainStep];

    iMode[1] = (st.dummyAi >= 1 && st.dummyAi <= 8) ? (TInt)st.dummyAi : 5;
    ApplyModes();

    iBF.f[0].infHealth = 1;
    iBF.f[0].immortal  = 1;
    iBF.f[0].infRage   = st.infRage ? 1 : 0;
    iBF.f[0].disabledCats = st.disabledCats;
    if (st.infRage) iBF.f[0].rage = 100;

    iBF.f[1].infHealth = st.immortalDummy ? 1 : 0;
    iBF.f[1].immortal  = st.immortalDummy ? 1 : 0;
    iBF.f[1].health    = (TInt)st.dummyHealth;
    iBF.f[1].disabledCats = 0;
    if (st.dummyStartAnim[0])
        {
        BF_ForceAnim(&iBF, 1, st.dummyStartAnim, (TUint32)iSimMs);
        ApplyAnimChanges();
        }
    iTrainStepDone = EFalse;
    iTrainHoldMs = 0;
    }

void CBruceContainer::UpdateTrainingLesson(TInt aDtMs)
    {
    if (iTrainLesson < 1 || iTrainLesson >= BL_NUM_TRAININGS || !iFightOk) return;
    const BLTrainLesson& les = KTrainLessons[iTrainLesson];
    if (iTrainStep >= les.stepCount) return;
    const BLTrainStep& st = KTrainSteps[les.stepStart + iTrainStep];

    if (iTrainStepDone)
        {
        iTrainHoldMs += aDtMs;
        TInt dur = st.durationMs >= 1000 ? (TInt)st.durationMs : 2100;
        if (iTrainHoldMs >= dur)
            {
            iTrainStep++;
            if (iTrainStep >= les.stepCount)
                {
                AbortFightMatch();
                BLApp_Update(&iApp, iAppMs);
                BLApp_OnTrainingLessonFinished(&iApp);
                return;
                }
            ApplyTrainingStep();
            }
        return;
        }

    // Check all up to 4 original success_animations[]
    const BFFighter& p1 = iBF.f[0];
    const BFSet* cs = BF_ActiveSet(&p1);
    if (cs && p1.anim >= 0 && p1.anim < cs->nAnim)
        {
        const char* cur = cs->anim[p1.anim].name;
        TBool hit = EFalse;
        for (TInt k = 0; k < 4; ++k)
            if (st.anim[k][0] && StrEqI(cur, st.anim[k])) { hit = ETrue; break; }
        if (hit)
            {
            iTrainStepDone = ETrue;
            iTrainHoldMs = 0;
            if (iAudio) iAudio->PlayMenuSfx(9); // bonus_2_kata_scream feedback
            }
        }
    }

static void ExpandHintTokens(const BLProfile& aProf, const BLLang& aLang, const char* aIn, char* aOut, TInt aCap)
    {
    static const char* const KTok[10] = { "UP", "DOWN", "LEFT", "RIGHT", "PUNCH", "KICK", "HPUNCH", "LPUNCH", "HKICK", "LKICK" };
    static const TInt KAct[10] = { BLACT_UP, BLACT_DOWN, BLACT_LEFT, BLACT_RIGHT, BLACT_PUNCH, BLACT_KICK, BLACT_PUNCH, BLACT_PUNCH, BLACT_KICK, BLACT_KICK };
    TInt o = 0;
    const char* p = aIn;
    while (*p && o + 2 < aCap)
        {
        TBool matched = EFalse;
        if (p[0] == 'H' && p[1] == 'O' && p[2] == 'L' && p[3] == 'D' && !(p[4] >= 'A' && p[4] <= 'Z'))
            {
            const char* hw = BLLang_Get(&aLang, "hold");
            if (!hw || !hw[0]) hw = "HOLD";
            while (*hw && o + 2 < aCap) aOut[o++] = *hw++;
            p += 4;
            continue;
            }
        for (TInt t = 0; t < 10; ++t)
            {
            TInt len = 0;
            while (KTok[t][len] && p[len] == KTok[t][len]) ++len;
            if (!KTok[t][len] && !(p[len] >= 'A' && p[len] <= 'Z'))
                {
                const char* kn = BLApp_KeyName(aProf.keyMap[KAct[t]]);
                while (*kn && o + 2 < aCap) aOut[o++] = *kn++;
                p += len;
                matched = ETrue;
                break;
                }
            }
        if (!matched) aOut[o++] = *p++;
        }
    aOut[o] = 0;
    }

void CBruceContainer::DrawTrainingBanner()
    {
    if (iTrainLesson < 1 || iTrainLesson >= BL_NUM_TRAININGS) return;
    const BLTrainLesson& les = KTrainLessons[iTrainLesson];
    if (iTrainStep >= les.stepCount) return;
    const BLTrainStep& st = KTrainSteps[les.stepStart + iTrainStep];

    if (iFrameIs16) Expand16To32();
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    const float by = (iRenderW < iRenderH) ? 248.0f : 252.0f;
    BLC_DrawRect(&iCanvas, 0, by, 480, 72, 0, 0, 0, 185);
    BLC_DrawRect(&iCanvas, 0, by, 480, 2, iTrainStepDone ? 80 : 255, 255, iTrainStepDone ? 80 : 0, 255);

    char hdr[160];
    char* o = PutStr(hdr, "(");
    o = PutNum(o, iTrainStep + 1);
    o = PutStr(o, "/");
    o = PutNum(o, les.stepCount);
    o = PutStr(o, ") ");
    const char* title = BLLang_Get(&iLang, st.titleKey);
    PutStr(o, title ? title : st.titleKey);

    BLC_DrawTextBox(&iCanvas, 0, hdr, 14, by + 4.0f, 452, 24, BLTXT_CENTER, BLTXT_SHADOW, 0,
                    iTrainStepDone ? 100 : 255, 255, iTrainStepDone ? 100 : 0, 255, 0, 0);

    if (iTrainStepDone)
        {
        const char* ok = BLLang_Get(&iLang, "great");
        BLC_DrawTextBox(&iCanvas, 0, ok ? ok : "GREAT!", 14, by + 30.0f, 452, 34, BLTXT_CENTER, BLTXT_SHADOW, 0,
                        110, 255, 110, 255, 0, 0);
        }
    else if (st.seqIcons[0])
        {
        const char* holdStr = st.hasHold ? BLLang_Get(&iLang, "hold") : NULL;
        BLApp_DrawKeySeq(&iCanvas, &iApp.prof, st.seqIcons, st.hasHold, 0,
                         holdStr ? holdStr : "HOLD", 14.0f, by + 30.0f, 452.0f, 34.0f, BLTXT_CENTER);
        }
    else
        {
        char keyHint[96];
        ExpandHintTokens(iApp.prof, iLang, st.inputHint, keyHint, (TInt)sizeof(keyHint));
        BLC_DrawTextBox(&iCanvas, 0, keyHint, 14, by + 30.0f, 452, 34, BLTXT_CENTER, BLTXT_SHADOW, 0,
                        255, 255, 255, 255, 0, 0);
        }
    }

// =====================================================================================
//  Restored Dev Menu (22 items, localized EN/VI/ID, Free Look w/ Camera Lock + AUTO BENCH)
// =====================================================================================
static const TInt KDevItems = 22;

TInt CBruceContainer::DevOutroCount(TInt aSlot) const
    {
    (void)aSlot;
    // 0 = AUTO (RNG), 1..K_NUM_ALL_OUTROS = char's own victories first, then defeat, then all other original outros
    return 1 + K_NUM_ALL_OUTROS;
    }

const char* CBruceContainer::DevOutroName(TInt aSlot, TInt aIdx) const
    {
    if (aIdx <= 0) return "AUTO (RNG)";
    TInt ci = (aSlot >= 0 && aSlot <= 1 && iCharIdx[aSlot] >= 0 && iCharIdx[aSlot] < 15) ? KListIdx[iCharIdx[aSlot]] : 0;
    const FightCharDef& cd = KFightChars[ci];
    const char* list[K_NUM_ALL_OUTROS + 4];
    TInt n = 0;
    // 1. Character's own authentic victory animation(s)
    for (TInt i = 0; i < cd.nVictory && n < K_NUM_ALL_OUTROS; ++i) list[n++] = cd.victory[i];
    // 2. Authentic defeat outro
    if (cd.defeat && cd.defeat[0] && n < K_NUM_ALL_OUTROS)
        {
        TBool dup = EFalse;
        for (TInt j = 0; j < n; ++j) if (StrEqI(list[j], cd.defeat)) dup = ETrue;
        if (!dup) list[n++] = cd.defeat;
        }
    // 3. Remaining original game outros from freeanimations.list
    for (TInt i = 0; i < K_NUM_ALL_OUTROS && n < K_NUM_ALL_OUTROS; ++i)
        {
        TBool dup = EFalse;
        for (TInt j = 0; j < n; ++j) if (StrEqI(list[j], KAllOutros[i])) dup = ETrue;
        if (!dup) list[n++] = KAllOutros[i];
        }
    TInt k = aIdx - 1;
    return (k >= 0 && k < n) ? list[k] : "AUTO (RNG)";
    }

void CBruceContainer::SyncDevIntroOutroFromProfile(TInt aSlot)
    {
    if (aSlot < 0 || aSlot > 1) return;
    TInt cIdx = (iCharIdx[aSlot] >= 0 && iCharIdx[aSlot] < 15) ? iCharIdx[aSlot] : 0;
    TInt ci = KListIdx[cIdx];
    TInt nIn = 1 + KFightChars[ci].nIntro;
    TInt nOut = DevOutroCount(aSlot);
    TInt svIn = (TInt)iApp.prof.devIntro[aSlot][cIdx];
    TInt svOut = (TInt)iApp.prof.devOutro[aSlot][cIdx];
    iDevIntroSel[aSlot] = (svIn >= 0 && svIn < nIn) ? svIn : 0;
    iDevOutroSel[aSlot] = (svOut >= 0 && svOut < nOut) ? svOut : 0;
    }

void CBruceContainer::SaveDevIntroOutroToProfile(TInt aSlot)
    {
    if (aSlot < 0 || aSlot > 1) return;
    TInt cIdx = (iCharIdx[aSlot] >= 0 && iCharIdx[aSlot] < 15) ? iCharIdx[aSlot] : 0;
    unsigned char vIn = (unsigned char)((iDevIntroSel[aSlot] >= 0 && iDevIntroSel[aSlot] < 255) ? iDevIntroSel[aSlot] : 0);
    unsigned char vOut = (unsigned char)((iDevOutroSel[aSlot] >= 0 && iDevOutroSel[aSlot] < 255) ? iDevOutroSel[aSlot] : 0);
    iApp.prof.devIntro[aSlot][cIdx] = vIn;
    iApp.prof.devOutro[aSlot][cIdx] = vOut;
    // Sync sibling outfits of the same character (Bruce 1..4, Lo Ming 1..2, Chief 1..2) so saved intro/outro sticks across Story/Arcade outfits!
    if (cIdx >= 0 && cIdx <= 3)
        {
        for (TInt k = 0; k <= 3; ++k) { iApp.prof.devIntro[aSlot][k] = vIn; iApp.prof.devOutro[aSlot][k] = vOut; }
        }
    else if (cIdx == 8 || cIdx == 9)
        {
        for (TInt k = 8; k <= 9; ++k) { iApp.prof.devIntro[aSlot][k] = vIn; iApp.prof.devOutro[aSlot][k] = vOut; }
        }
    else if (cIdx == 13 || cIdx == 14)
        {
        for (TInt k = 13; k <= 14; ++k) { iApp.prof.devIntro[aSlot][k] = vIn; iApp.prof.devOutro[aSlot][k] = vOut; }
        }
    SaveProfile(iApp.prof);
    }

void CBruceContainer::StartDevPreview(TInt aSlot, TInt aKind, TBool aKeepDevOpen)
    {
    if (!iFightOk || aSlot < 0 || aSlot > 1) return;
    iSimPause = EFalse;
    iManual[0] = iManual[1] = 0;
    ApplyDevOverrides();
    if (iAudio)
        {
        iAudio->StopFightSfx();
        iAudio->SetFightSfxPaused(EFalse);
        }
    if (aKind == 0)
        BF_PlayIntroNow(&iBF, aSlot, iBF.forceIntro[aSlot], (TUint32)iSimMs);
    else
        BF_PlayOutroNow(&iBF, aSlot, iBF.forceOutro[aSlot], (TUint32)iSimMs);
    BF_SetDevPreviewHold(&iBF, aKeepDevOpen ? 1 : 0);
    iDevPreviewLive = aKeepDevOpen;
    BCamDrv_Reset(&iAcDrv);
    ApplyAnimChanges();
    for (TInt sl = 0; sl < 2; ++sl) if (iClipBuf[sl]) iFrame16[sl] = iBF.f[sl].fp16;
    BL4_CPS_Reset(&iCps[0]);
    BL4_CPS_Reset(&iCps[1]);
    iBgValid = EFalse;
    iStable = 0;
    iHaveLast = EFalse;
    if (!aKeepDevOpen)
        {
        iDev = EFalse;
        if (iFightActive && iArena >= 0 && iLoadedArenaMaxTex != iArenaMaxTex && iPendingArena < 0)
            iPendingArena = iArena;
        ReleaseGameKeys();
        BF_ClearInput(&iBF, 0);
        BF_ClearInput(&iBF, 1);
        }
    }

void CBruceContainer::ApplyDevOverrides()
    {
    if (!iFightOk) return;
    for (TInt s = 0; s < 2; ++s)
        {
        if (!iBF.f[s].set) continue;
        TInt ci = (iCharIdx[s] >= 0 && iCharIdx[s] < 15) ? KListIdx[iCharIdx[s]] : 0;
        const FightCharDef& cd = KFightChars[ci];
        if (iDevIntroSel[s] > 0 && iDevIntroSel[s] <= cd.nIntro)
            iBF.forceIntro[s] = BF_FindAnim(iBF.f[s].set, cd.intro[iDevIntroSel[s] - 1]);
        else
            iBF.forceIntro[s] = -1;

        if (iDevOutroSel[s] > 0)
            iBF.forceOutro[s] = BF_FindAnim(iBF.f[s].set, DevOutroName(s, iDevOutroSel[s]));
        else
            iBF.forceOutro[s] = -1;
        }
    }

void CBruceContainer::ApplyShadowsOpt(TInt aShadowOpt)
    {
    iShadows = (aShadowOpt == 2) ? ETrue : EFalse;
    }

void CBruceContainer::ApplyCpsOpt(TInt aCpsOpt)
    {
    iCpsEnabled = (aCpsOpt == 2) ? ETrue : EFalse;
    if (iCpsEnabled)
        {
        if (iCps[0].active) BL4_CPS_Reset(&iCps[0]);
        if (iCps[1].active) BL4_CPS_Reset(&iCps[1]);
        }
    }

void CBruceContainer::ApplySceneAnimOpt(TInt aSceneAnimOpt)
    {
    iSceneAnim = (aSceneAnimOpt == 2) ? ETrue : EFalse;
    iBgValid = EFalse;
    iStable = 0;
    }

void CBruceContainer::ApplyGraphicsLevel(TInt aLevel, TBool aReloadArena)
    {
    if (aLevel < 1) aLevel = 1;
    if (aLevel > 8) aLevel = 8;
    iGfxLevel = aLevel;
    iApp.prof.gfxPreset = (unsigned char)aLevel;
    iCtx.lodBias = 0;
    iCtx.charFast = 0;
    iCtx.sceneScale = 0; // ALL 8 levels stay 100% CRISP FULL 320x240 (zero blurry half-res BG!)
    iCtx.sceneAffine = 0;
    switch (aLevel)
        {
        case 8: // ULTRA MAX: 100% original 320x240 (Bilinear all, 1024px arena)
            iQuality = 2; iCtx.bilinear = 1; iCtx.sceneFilter = 2; iArenaMaxTex = 1024;
            break;
        case 7: // VERY HIGH: 320x240 Bilinear all, 512px arena (>20MB free RAM)
            iQuality = 1; iCtx.bilinear = 1; iCtx.sceneFilter = 2; iArenaMaxTex = 512;
            break;
        case 6: // HIGH: 320x240 Bilinear fighters + crisp Nearest arena
            iQuality = 1; iCtx.bilinear = 1; iCtx.sceneFilter = 1; iArenaMaxTex = 512;
            break;
        case 5: // BALANCED: 320x240 Bilinear fighters + Nearest static arena
            iQuality = 1; iCtx.bilinear = 1; iCtx.sceneFilter = 1; iArenaMaxTex = 512;
            break;
        case 4: // STANDARD: 320x240 Q0 Nearest all (full normal+spec) + balanced affine (zDiv=12)
            iQuality = 0; iCtx.bilinear = 0; iCtx.sceneFilter = 1; iCtx.sceneAffine = 2; iArenaMaxTex = 512;
            break;
        case 3: // FAST E72: Full 320x240 Q0 Normal-Mapped Diffuse fighters + balanced affine (zDiv=12) arena
            iQuality = 0; iCtx.bilinear = 0; iCtx.sceneFilter = 1; iCtx.charFast = 1; iCtx.sceneAffine = 2; iArenaMaxTex = 512;
            break;
        case 2: // SMOOTH E72: Full 320x240 Q0 Normal-Mapped Diffuse fighters + Turbo Affine Nearest arena
            iQuality = 0; iCtx.bilinear = 0; iCtx.sceneFilter = 1; iCtx.charFast = 1; iCtx.sceneAffine = 1; iCtx.lodBias = 4; iArenaMaxTex = 512;
            break;
        default: // Level 1 MAX FPS E72 (default): Full CRISP 320x240 Fast Lit fighters + Turbo Affine Nearest arena
            iQuality = 0; iCtx.bilinear = 0; iCtx.sceneFilter = 1; iCtx.charFast = 2; iCtx.sceneAffine = 1; iCtx.lodBias = 6; iArenaMaxTex = 512;
            break;
        }
    ApplyShadowsOpt((TInt)iApp.prof.shadowOpt);
    ApplyCpsOpt((TInt)iApp.prof.cpsOpt);
    ApplySceneAnimOpt((TInt)iApp.prof.sceneAnimOpt);
    iBgValid = EFalse;
    iStable = 0;
    if (aReloadArena && iFightActive && iArena >= 0 && iLoadedArenaMaxTex != iArenaMaxTex)
        {
        iPendingArena = iArena;
        }
    }

void CBruceContainer::SetQuality(TInt aQ)
    {
    if (aQ < 0) aQ = 0;
    if (aQ > 2) aQ = 2;
    iQuality = aQ;
    if (aQ == 0)      { iCtx.bilinear = 0; iCtx.sceneFilter = 1; iCtx.lodBias = 0; }
    else if (aQ == 1) { iCtx.bilinear = 1; iCtx.sceneFilter = 2; iCtx.lodBias = 0; }
    else              { iCtx.bilinear = 1; iCtx.sceneFilter = 2; iCtx.lodBias = -16; }
    iBgValid = EFalse;
    iStable = 0;
    }

void CBruceContainer::EnterFightPause()
    {
    ReleaseGameKeys();
    BF_ClearInput(&iBF, 0);
    BF_ClearInput(&iBF, 1);
    iDev = EFalse;
    iDevPreviewLive = EFalse;
    iBenchState = 0;
    iFreeLook = EFalse;
    iFreeKeys = 0;
    if (iFrameIs16) Expand16To32();
    if (!iPauseFb) iPauseFb = (TUint32*)User::Alloc(320 * 240 * 4);
    if (iPauseFb) Mem::Copy(iPauseFb, iFb, 320 * 240 * 4);
    iFightPaused = ETrue;
    iPauseGuardUntilMs = iAppMs + 500u;
    if (iAudio) iAudio->SetFightSfxPaused(ETrue);
    BLApp_OnPauseRequest(&iApp);
    }

void CBruceContainer::OpenDevMenu()
    {
    ReleaseGameKeys();
    BF_ClearInput(&iBF, 0);
    BF_ClearInput(&iBF, 1);
    iFreeKeys = 0;
    iFreeLook = EFalse;
    iDev = ETrue;
    iDevPreviewLive = EFalse;
    if (iAudio) iAudio->SetFightSfxPaused(ETrue);
    iHaveLast = EFalse;
    }

void CBruceContainer::CloseDevMenu()
    {
    iDev = EFalse;
    if (iDevPreviewLive)
        {
        iDevPreviewLive = EFalse;
        if (iFightOk && iBF.devPreview)
            {
            if (iAudio) iAudio->StopFightSfx();
            BF_EndDevPreview(&iBF, (TUint32)iSimMs);
            BCamDrv_Reset(&iAcDrv);
            ApplyAnimChanges();
            for (TInt sl = 0; sl < 2; ++sl) if (iClipBuf[sl]) iFrame16[sl] = iBF.f[sl].fp16;
            BL4_CPS_Reset(&iCps[0]);
            BL4_CPS_Reset(&iCps[1]);
            iBgValid = EFalse;
            iStable = 0;
            }
        }
    if (iFightActive && iArena >= 0 && iLoadedArenaMaxTex != iArenaMaxTex && iPendingArena < 0)
        {
        iPendingArena = iArena;
        }
    if (iAudio && !iFightPaused && !iSimPause) iAudio->SetFightSfxPaused(EFalse);
    ReleaseGameKeys();
    BF_ClearInput(&iBF, 0);
    BF_ClearInput(&iBF, 1);
    iHaveLast = EFalse;
    }

void CBruceContainer::DevAdjust(TInt aItem, TInt aDir)
    {
    switch (aItem)
        {
        case 0: // ARENA
            if (aDir) iPendingArena = (iArena + aDir + (TInt)BL_NUM_ARENAS) % (TInt)BL_NUM_ARENAS;
            break;
        case 1: // P1 CHAR
        case 2: // P2 CHAR
            if (aDir) iPendingChar[aItem - 1] = (iCharIdx[aItem - 1] + aDir + 15) % 15;
            break;
        case 3: // P1 MODE
        case 4: // P2 MODE
            iMode[aItem - 3] = (iMode[aItem - 3] + (aDir ? aDir : 1) + 9) % 9;
            ApplyModes();
            break;
        case 5: // AI LEVEL
            iAiLevel = (iAiLevel + (aDir ? aDir : 1) + 5) % 5;
            ApplyModes();
            break;
        case 6: // QUALITY (8 fine-grained levels: L1 Max FPS E72 .. L8 Ultra 1024)
            {
            TInt nxt = iGfxLevel + (aDir ? aDir : 1);
            if (nxt < 1) nxt = 8;
            if (nxt > 8) nxt = 1;
            // Defer 512<->1024 arena reload until CloseDevMenu() so cycling past L8 doesn't spike RAM!
            ApplyGraphicsLevel(nxt, EFalse);
            SaveProfile(iApp.prof);
            break;
            }
        case 7: // INFO / FPS
            iShowInfo = !iShowInfo;
            break;
        case 8: // AUTO BENCH (Hands-free full real-E72 hardware & combat profiler -> e72_bench.txt)
            if (!aDir) StartAutoBench();
            break;
        case 9: // FREE LOOK (OK enters Free Look where OK/0 locks & plays and 5 resets; L/R resets lock if active!)
            if (aDir && iCamLockMode != 0)
                {
                iCamLockMode = 0;
                iFreeLook = EFalse;
                iFreeKeys = 0;
                iCamYaw = iCamAng; iCamPitch = 0; iFreeDist = 275; iFreeZ = 112 * 65536;
                iBgValid = EFalse; iStable = 0;
                break;
                }
            iFreeLook = !iFreeLook;
            iFreeKeys = 0;
            if (iFreeLook)
                {
                if (iCamLockMode != 0)
                    {
                    iCamYaw   = iLockYaw;
                    iCamPitch = iLockPitch;
                    iFreeDist = iLockDist;
                    iFreeZ    = iLockZ;
                    }
                else
                    {
                    iCamYaw   = iCamAng;
                    iCamPitch = 0;
                    iFreeDist = 275;
                    iFreeZ    = 112 * 65536;
                    }
                iDev = EFalse;
                iDevPreviewLive = EFalse;
                if (iFightOk && iBF.devPreview) BF_EndDevPreview(&iBF, (TUint32)iSimMs);
                if (iAudio && !iFightPaused && !iSimPause) iAudio->SetFightSfxPaused(EFalse);
                }
            break;
        case 10: // SIM PAUSE
            iSimPause = !iSimPause;
            if (iAudio && !iDev) iAudio->SetFightSfxPaused(iSimPause);
            break;
        case 11: // RESTART
            iDevPreviewLive = EFalse;
            SetupFighters();
            break;
        case 12: // P1 INTRO (L/R saves & previews live behind transparent Dev Menu; OK plays full-screen without Dev Menu!)
        case 13: // P2 INTRO
            {
            TInt s = aItem - 12;
            TInt ci = (iCharIdx[s] >= 0 && iCharIdx[s] < 15) ? KListIdx[iCharIdx[s]] : 0;
            TInt n = 1 + KFightChars[ci].nIntro;
            if (aDir)
                {
                iDevIntroSel[s] = (iDevIntroSel[s] + aDir + n) % n;
                SaveDevIntroOutroToProfile(s);
                StartDevPreview(s, 0, ETrue);
                }
            else if (iFightOk)
                {
                StartDevPreview(s, 0, EFalse);
                }
            break;
            }
        case 14: // P1 OUTRO (L/R saves & previews live behind transparent Dev Menu; OK plays full-screen without Dev Menu!)
        case 15: // P2 OUTRO
            {
            TInt s = aItem - 14;
            TInt n = DevOutroCount(s);
            if (aDir)
                {
                iDevOutroSel[s] = (iDevOutroSel[s] + aDir + n) % n;
                SaveDevIntroOutroToProfile(s);
                StartDevPreview(s, 1, ETrue);
                }
            else if (iFightOk)
                {
                StartDevPreview(s, 1, EFalse);
                }
            break;
            }
        case 16: // P1 CLIP
        case 17: // P2 CLIP
            {
            TInt s = aItem - 16;
            if (iDevPreviewLive && iFightOk && iBF.devPreview)
                {
                iDevPreviewLive = EFalse;
                BF_EndDevPreview(&iBF, (TUint32)iSimMs);
                BCamDrv_Reset(&iAcDrv);
                ApplyAnimChanges();
                }
            if (!aDir) { iManual[s] = 0; iSeenSeq[s] = 0xFFFFFFFFu; iPrevHave[s] = 0; }
            else { iManual[s] = 1; iPendingClip[s] = aDir; }
            break;
            }
        case 18: // SHADOWS (synced with Settings -> Graphics)
            iApp.prof.shadowOpt = (unsigned char)(iShadows ? 1 : 2);
            ApplyShadowsOpt((TInt)iApp.prof.shadowOpt);
            SaveProfile(iApp.prof);
            break;
        case 19: // HAIR/BELT PHY (synced with Settings -> Graphics)
            iApp.prof.cpsOpt = (unsigned char)(iCpsEnabled ? 1 : 2);
            ApplyCpsOpt((TInt)iApp.prof.cpsOpt);
            SaveProfile(iApp.prof);
            break;
        case 20: // SCENE ANIM (synced with Settings -> Graphics)
            iApp.prof.sceneAnimOpt = (unsigned char)(iSceneAnim ? 1 : 2);
            ApplySceneAnimOpt((TInt)iApp.prof.sceneAnimOpt);
            SaveProfile(iApp.prof);
            break;
        case 21: // UNLOCK ALL
            BLApp_UnlockAll(&iApp);
            if (iAudio) iAudio->PlayMenuSfx(9);
            break;
        }
    iHaveLast = EFalse;
    }

void CBruceContainer::DevKey(TInt aNav)
    {
    switch (aNav)
        {
        case BLKEY_UP:    iDevSel = (iDevSel + KDevItems - 1) % KDevItems; break;
        case BLKEY_DOWN:  iDevSel = (iDevSel + 1) % KDevItems; break;
        case BLKEY_LEFT:  DevAdjust(iDevSel, -1); break;
        case BLKEY_RIGHT: DevAdjust(iDevSel, 1); break;
        case BLKEY_OK:    DevAdjust(iDevSel, 0); break;
        case BLKEY_BACK:  CloseDevMenu(); break;
        default: break;
        }
    }

void CBruceContainer::DrawDevMenu()
    {
    // Full localization for all 3 supported languages: 0=English, 1=Vietnamese (UTF-8), 2=Indonesian
    const TInt lg = (iApp.prof.language >= 0 && iApp.prof.language < BLLANG_COUNT) ? iApp.prof.language : 0;

    static const char* const KDevLabels[3][KDevItems] = {
        { // English
            "ARENA", "P1 CHAR", "P2 CHAR", "P1 MODE", "P2 MODE",
            "AI LEVEL", "QUALITY", "INFO / FPS", "AUTO BENCH", "FREE LOOK",
            "SIM PAUSE", "RESTART", "P1 INTRO", "P2 INTRO",
            "P1 OUTRO", "P2 OUTRO", "P1 CLIP", "P2 CLIP", "SHADOWS",
            "HAIR/BELT PHY", "SCENE ANIM", "UNLOCK ALL"
        },
        { // Vietnamese (UTF-8)
            "S\xC3\x80N \xC4\x90\xE1\xBA\xA4U", "NH\xC3\x82N V\xE1\xBA\xACT 1", "NH\xC3\x82N V\xE1\xBA\xACT 2",
            "\xC4\x90I\xE1\xBB\x80U KHI\xE1\xBB\x82N P1", "\xC4\x90I\xE1\xBB\x80U KHI\xE1\xBB\x82N P2",
            "C\xE1\xBA\xA4P \xC4\x90\xE1\xBB\x98 AI", "\xC4\x90\xE1\xBB\x92 H\xE1\xBB\x8C" "A", "HI\xE1\xBB\x86N FPS",
            "CH\xE1\xBA\xA0Y BENCH", "CAMERA T\xE1\xBB\xB0 DO",
            "T\xE1\xBA\xA0M D\xE1\xBB\xAANG", "\xC4\x90\xE1\xBA\xA4U L\xE1\xBA\xA0I", "INTRO P1", "INTRO P2",
            "OUTRO P1", "OUTRO P2", "ANIM P1", "ANIM P2", "\xC4\x90\xE1\xBB\x94 B\xC3\x93NG",
            "V\xE1\xBA\xACT L\xC3\x9D T\xC3\x93" "C/\xC4\x90" "AI", "C\xE1\xBA\xA2NH \xC4\x90\xE1\xBB\x98NG", "M\xE1\xBB\x9E KH\xC3\x93" "A H\xE1\xBA\xBET"
        },
        { // Indonesian
            "ARENA", "KARAKTER P1", "KARAKTER P2", "MODE P1", "MODE P2",
            "LEVEL AI", "GRAFIK", "INFO / FPS", "AUTO BENCH", "KAMERA BEBAS",
            "JEDA SIM", "ULANG LAGA", "INTRO P1", "INTRO P2",
            "OUTRO P1", "OUTRO P2", "KLIP P1", "KLIP P2", "BAYANGAN",
            "FISIKA RAMBUT", "ANIM ARENA", "BUKA SEMUA"
        }
    };
    static const char* const KModes[3][9] = {
        { "HUMAN", "AI STANDARD", "AI COUNTERIA", "AI DEFAULT", "DUMMY", "TRAIN STAND", "TRAIN ATTACK", "TRAIN STUN", "AI MANCOS" },
        { "NG\xC6\xAF\xE1\xBB\x9CI CH\xC6\xA0I", "AI CHU\xE1\xBA\xA8N", "AI PH\xE1\xBA\xA2N \xC4\x90\xC3\x92N", "AI M\xE1\xBA\xB6" "C \xC4\x90\xE1\xBB\x8ANH",
          "H\xC3\x8CNH N\xE1\xBB\x98M", "T\xE1\xBA\xACP: \xC4\x90\xE1\xBB\xA8NG Y\xC3\x8AN", "T\xE1\xBA\xACP: T\xE1\xBA\xA4N C\xC3\x94NG", "T\xE1\xBA\xACP: CHO\xC3\x81NG", "AI D\xE1\xBB\x84" },
        { "PEMAIN", "AI STANDAR", "AI BALASAN", "AI BAWAAN", "BONEKA", "LATIH: DIAM", "LATIH: SERANG", "LATIH: PINGSAN", "AI MUDAH" }
    };
    static const char* const KQual[3][8] = {
        { "L1 MAX FPS (320p TURBO)", "L2 SMOOTH (320p AFFINE)", "L3 FAST (320p CRISP)", "L4 STANDARD (Q0 320p)",
          "L5 BALANCED (STATIC)", "L6 HIGH (CHAR BIL)", "L7 VERY HIGH (512)", "L8 ULTRA (1024)" },
        { "L1 SI\xC3\x8AU M\xC6\xAF\xE1\xBB\xA2T (TURBO)", "L2 M\xC6\xAF\xE1\xBB\xA2T (AFFINE)", "L3 NHANH (320p N\xC3\x89T)", "L4 CHU\xE1\xBA\xA8N (Q0 320p)",
          "L5 C\xC3\x82N B\xE1\xBA\xB0NG", "L6 CAO (CHAR BIL)", "L7 R\xE1\xBA\xA4T CAO (512)", "L8 T\xE1\xBB\x90I \xC4\x90" "A (1024)" },
        { "L1 MAX FPS (TURBO)", "L2 HALUS (AFFINE)", "L3 CEPAT (320p TAJAM)", "L4 STANDAR (Q0 320p)",
          "L5 SEIMBANG", "L6 TINGGI (CHAR BIL)", "L7 SANGAT TINGGI (512)", "L8 ULTRA (1024)" }
    };
    const char* sOn   = (lg == BLLANG_VI) ? "B\xE1\xBA\xACT" : (lg == BLLANG_ID ? "AKTIF" : "ON");
    const char* sOff  = (lg == BLLANG_VI) ? "T\xE1\xBA\xAET" : (lg == BLLANG_ID ? "MATI"  : "OFF");
    const char* sLock = (lg == BLLANG_VI) ? "\xC4\x90\xC3\x83 KH\xC3\x93" "A [T/P:Reset]" : (lg == BLLANG_ID ? "TERKUNCI [K/K:Reset]" : "LOCKED [L/R:Reset]");
    const char* sTitle  = (lg == BLLANG_VI) ? "MENU DEV (v0.52.0)" : (lg == BLLANG_ID ? "MENU DEV (v0.52.0)" : "DEV MENU (v0.52.0)");
    const char* sBench  = (lg == BLLANG_VI) ? "[OK:Ch\xE1\xBA\xA1y H\xE1\xBA\xBFt]" : (lg == BLLANG_ID ? "[OK:Mulai]" : "[OK:Run All]");
    const char* sAutoP  = (lg == BLLANG_VI) ? "T\xE1\xBB\xB0 \xC4\x90\xE1\xBB\x98NG [OK:Xem]" : (lg == BLLANG_ID ? "AUTO [OK:Putar]" : "AUTO  [OK:Play]");
    const char* sGameC  = (lg == BLLANG_VI) ? "M\xE1\xBA\xB6" "C \xC4\x90\xE1\xBB\x8ANH < >" : (lg == BLLANG_ID ? "GAME < >" : "GAME  < >");
    const char* sUnl    = (lg == BLLANG_VI) ? "\xC4\x90\xC3\x83 M\xE1\xBB\x9E KH\xC3\x93" "A" : (lg == BLLANG_ID ? "TERBUKA" : "UNLOCKED");
    const char* sFooter = (lg == BLLANG_VI)
        ? "L\xC3\x8AN/XU\xE1\xBB\x90NG:Ch\xE1\xBB\x8Dn  T/P:\xC4\x90\xE1\xBB\x95i  OK:Ch\xE1\xBA\xA1y"
        : (lg == BLLANG_ID ? "ATAS/BWH:Pilih  K/K:Ubah  OK:Jalankan"
                           : "UP/DN:Sel  L/R:Edit  OK:Play/Do");

    if (iFrameIs16) Expand16To32();
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    const TBool isPort = (iRenderW < iRenderH);
    const float panX   = isPort ? 10.0f : 16.0f;
    const float panW   = isPort ? 460.0f : 448.0f;
    const float panY   = isPort ? 8.0f : 12.0f;
    const float panH   = isPort ? 304.0f : 296.0f;
    const float titY   = isPort ? 13.0f : 16.0f;
    const float rowY0  = isPort ? 34.0f : 42.0f;
    const float rowSt  = isPort ? 19.5f : 23.5f;
    const float rowH   = isPort ? 18.0f : 22.0f;
    const float footY  = isPort ? 290.0f : 282.0f;
    const TInt vis     = isPort ? 13 : 10;

    BLC_DrawRect(&iCanvas, panX, panY, panW, panH, 0, 0, 0, 110);
    BLC_DrawRect(&iCanvas, panX, panY, panW, 2, 255, 220, 0, 255);
    BLC_DrawRect(&iCanvas, panX, panY + panH - 2.0f, panW, 2, 255, 220, 0, 255);
    BLC_DrawTextBox(&iCanvas, 0, sTitle, panX + 8.0f, titY, (TInt)(panW - 16.0f), 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 220, 0, 255, 0, 0);

    TInt top = iDevSel - vis / 2;
    if (top < 0) top = 0;
    if (top > KDevItems - vis) top = KDevItems - vis;

    for (TInt r = 0; r < vis; ++r)
        {
        TInt i = top + r;
        float ry = rowY0 + (float)r * rowSt;
        TBool sel = (i == iDevSel);
        if (sel) BLC_DrawRect(&iCanvas, panX + 6.0f, ry, panW - 12.0f, rowH, 255, 220, 0, 78);

        char val[64];
        val[0] = 0;
        switch (i)
            {
            case 0: PutStr(val, (iArena >= 0 && iArena < (TInt)BL_NUM_ARENAS) ? KArenas[iArena].name : "?"); break;
            case 1: PutStr(val, (iCharIdx[0] >= 0 && iCharIdx[0] < 15) ? KCharDevNames[iCharIdx[0]] : "?"); break;
            case 2: PutStr(val, (iCharIdx[1] >= 0 && iCharIdx[1] < 15) ? KCharDevNames[iCharIdx[1]] : "?"); break;
            case 3: PutStr(val, KModes[lg][iMode[0] % 9]); break;
            case 4: PutStr(val, KModes[lg][iMode[1] % 9]); break;
            case 5: PutNum(val, iAiLevel); break;
            case 6: PutStr(val, KQual[lg][(iGfxLevel >= 1 && iGfxLevel <= 8) ? (iGfxLevel - 1) : 0]); break;
            case 7: PutStr(val, iShowInfo ? sOn : sOff); break;
            case 8: PutStr(val, sBench); break;
            case 9: PutStr(val, iFreeLook ? sOn : (iCamLockMode != 0 ? sLock : sOff)); break;
            case 10: PutStr(val, iSimPause ? sOn : sOff); break;
            case 11: PutStr(val, "[OK]"); break;
            case 12: case 13:
                {
                TInt sl = i - 12;
                TInt ci = (iCharIdx[sl] >= 0 && iCharIdx[sl] < 15) ? KListIdx[iCharIdx[sl]] : 0;
                const FightCharDef& cd = KFightChars[ci];
                if (iDevIntroSel[sl] > 0 && iDevIntroSel[sl] <= cd.nIntro)
                    PutStr(val, cd.intro[iDevIntroSel[sl] - 1]);
                else
                    PutStr(val, sAutoP);
                break;
                }
            case 14: case 15:
                {
                TInt sl = i - 14;
                if (iDevOutroSel[sl] > 0)
                    PutStr(val, DevOutroName(sl, iDevOutroSel[sl]));
                else
                    PutStr(val, sAutoP);
                break;
                }
            case 16: case 17:
                {
                TInt sl = i - 16;
                if (iManual[sl] && iClipBuf[sl])
                    {
                    TInt q = 0;
                    for (; q < 20 && iClip[sl].name[q]; ++q) val[q] = iClip[sl].name[q];
                    val[q] = 0;
                    }
                else PutStr(val, sGameC);
                break;
                }
            case 18: PutStr(val, iShadows ? sOn : sOff); break;
            case 19: PutStr(val, iCpsEnabled ? sOn : sOff); break;
            case 20: PutStr(val, iSceneAnim ? sOn : sOff); break;
            case 21: PutStr(val, iApp.prof.unlockAllFlag ? sUnl : "[OK]"); break;
            }
        BLC_DrawTextBox(&iCanvas, 0, KDevLabels[lg][i], panX + 12.0f, ry + 2.0f, 190, 22, BLTXT_LEFT, BLTXT_SHADOW, 0,
                        255, 255, sel ? 0 : 255, 255, 0, 0);
        BLC_DrawTextBox(&iCanvas, 0, val, panX + 204.0f, ry + 2.0f, (TInt)(panW - 216.0f), 22, BLTXT_RIGHT, BLTXT_SHADOW, 0,
                        sel ? 255 : 210, 255, sel ? 80 : 230, 255, 0, 0);
        }
    BLC_DrawTextBox(&iCanvas, 0, sFooter, panX + 6.0f, footY, (TInt)(panW - 12.0f), 22,
                    BLTXT_CENTER, BLTXT_SHADOW, 0, 140, 255, 140, 255, 0, 0);
    }

// Zero-cost pure-integer 5x7 ASCII bitmap font (32..95, 320 B ROM) for live INFO/FPS overlay (v0.43.0):
// Replaces ~9-10 ms/frame 16->32->16 + BLC_DrawText (soft-float dfpaeabi uncached glyphs) with ~0.08 ms direct RGB565!
static const TUint8 KFont5x7[64][5] = {
    {0x00,0x00,0x00,0x00,0x00}, // ' ' 32
    {0x00,0x00,0x5F,0x00,0x00}, // '!' 33
    {0x00,0x07,0x00,0x07,0x00}, // '"' 34
    {0x14,0x7F,0x14,0x7F,0x14}, // '#' 35
    {0x24,0x2A,0x7F,0x2A,0x12}, // '$' 36
    {0x23,0x13,0x08,0x64,0x62}, // '%' 37
    {0x36,0x49,0x55,0x22,0x50}, // '&' 38
    {0x00,0x05,0x03,0x00,0x00}, // '\'' 39
    {0x00,0x1C,0x22,0x41,0x00}, // '(' 40
    {0x00,0x41,0x22,0x1C,0x00}, // ')' 41
    {0x14,0x08,0x3E,0x08,0x14}, // '*' 42
    {0x08,0x08,0x3E,0x08,0x08}, // '+' 43
    {0x00,0x50,0x30,0x00,0x00}, // ',' 44
    {0x08,0x08,0x08,0x08,0x08}, // '-' 45
    {0x00,0x60,0x60,0x00,0x00}, // '.' 46
    {0x20,0x10,0x08,0x04,0x02}, // '/' 47
    {0x3E,0x51,0x49,0x45,0x3E}, // '0' 48
    {0x00,0x42,0x7F,0x40,0x00}, // '1' 49
    {0x42,0x61,0x51,0x49,0x46}, // '2' 50
    {0x21,0x41,0x45,0x4B,0x31}, // '3' 51
    {0x18,0x14,0x12,0x7F,0x10}, // '4' 52
    {0x27,0x45,0x45,0x45,0x39}, // '5' 53
    {0x3C,0x4A,0x49,0x49,0x30}, // '6' 54
    {0x01,0x71,0x09,0x05,0x03}, // '7' 55
    {0x36,0x49,0x49,0x49,0x36}, // '8' 56
    {0x06,0x49,0x49,0x29,0x1E}, // '9' 57
    {0x00,0x36,0x36,0x00,0x00}, // ':' 58
    {0x00,0x56,0x36,0x00,0x00}, // ';' 59
    {0x08,0x14,0x22,0x41,0x00}, // '<' 60
    {0x14,0x14,0x14,0x14,0x14}, // '=' 61
    {0x00,0x41,0x22,0x14,0x08}, // '>' 62
    {0x02,0x01,0x51,0x09,0x06}, // '?' 63
    {0x32,0x49,0x79,0x41,0x3E}, // '@' 64
    {0x7E,0x11,0x11,0x11,0x7E}, // 'A' 65
    {0x7F,0x49,0x49,0x49,0x36}, // 'B' 66
    {0x3E,0x41,0x41,0x41,0x22}, // 'C' 67
    {0x7F,0x41,0x41,0x22,0x1C}, // 'D' 68
    {0x7F,0x49,0x49,0x49,0x41}, // 'E' 69
    {0x7F,0x09,0x09,0x09,0x01}, // 'F' 70
    {0x3E,0x41,0x49,0x49,0x7A}, // 'G' 71
    {0x7F,0x08,0x08,0x08,0x7F}, // 'H' 72
    {0x00,0x41,0x7F,0x41,0x00}, // 'I' 73
    {0x20,0x40,0x41,0x3F,0x01}, // 'J' 74
    {0x7F,0x08,0x14,0x22,0x41}, // 'K' 75
    {0x7F,0x40,0x40,0x40,0x40}, // 'L' 76
    {0x7F,0x02,0x0C,0x02,0x7F}, // 'M' 77
    {0x7F,0x04,0x08,0x10,0x7F}, // 'N' 78
    {0x3E,0x41,0x41,0x41,0x3E}, // 'O' 79
    {0x7F,0x09,0x09,0x09,0x06}, // 'P' 80
    {0x3E,0x41,0x51,0x21,0x5E}, // 'Q' 81
    {0x7F,0x09,0x19,0x29,0x46}, // 'R' 82
    {0x46,0x49,0x49,0x49,0x31}, // 'S' 83
    {0x01,0x01,0x7F,0x01,0x01}, // 'T' 84
    {0x3F,0x40,0x40,0x40,0x3F}, // 'U' 85
    {0x1F,0x20,0x40,0x20,0x1F}, // 'V' 86
    {0x3F,0x40,0x38,0x40,0x3F}, // 'W' 87
    {0x63,0x14,0x08,0x14,0x63}, // 'X' 88
    {0x07,0x08,0x70,0x08,0x07}, // 'Y' 89
    {0x61,0x51,0x49,0x45,0x43}, // 'Z' 90
    {0x00,0x7F,0x41,0x41,0x00}, // '[' 91
    {0x02,0x04,0x08,0x10,0x20}, // '\\' 92
    {0x00,0x41,0x41,0x7F,0x00}, // ']' 93
    {0x04,0x02,0x01,0x02,0x04}, // '^' 94
    {0x40,0x40,0x40,0x40,0x40}  // '_' 95
};

static void DrawStr5x7_16(TUint16* aFb16, TInt aW, TInt aH, TInt aX, TInt aY, const char* aStr, TUint16 aCol)
    {
    if (aY < 0 || aY + 8 > aH) return;
    TInt x = aX;
    for (const char* s = aStr; *s && x <= aW - 6; ++s, x += 6)
        {
        unsigned char c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
        if (c < 32 || c > 95) continue;
        const TUint8* g = KFont5x7[c - 32];
        for (TInt col = 0; col < 5; ++col)
            {
            TUint8 bits = g[col];
            if (!bits) continue;
            TUint16* p = aFb16 + aY * aW + x + col;
            for (TInt row = 0; row < 7; ++row, bits >>= 1, p += aW)
                {
                if (bits & 1u)
                    {
                    p[aW + 1] = 0x0000u; // crisp 1px drop shadow
                    p[0]      = aCol;
                    }
                }
            }
        }
    }

static void DrawStr5x7_32(TUint32* aFb32, TInt aW, TInt aH, TInt aX, TInt aY, const char* aStr, TUint32 aCol)
    {
    if (aY < 0 || aY + 8 > aH) return;
    TInt x = aX;
    for (const char* s = aStr; *s && x <= aW - 6; ++s, x += 6)
        {
        unsigned char c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z') c = (unsigned char)(c - 32);
        if (c < 32 || c > 95) continue;
        const TUint8* g = KFont5x7[c - 32];
        for (TInt col = 0; col < 5; ++col)
            {
            TUint8 bits = g[col];
            if (!bits) continue;
            TUint32* p = aFb32 + aY * aW + x + col;
            for (TInt row = 0; row < 7; ++row, bits >>= 1, p += aW)
                {
                if (bits & 1u)
                    {
                    p[aW + 1] = 0xFF000000u;
                    p[0]      = aCol;
                    }
                }
            }
        }
    }

void CBruceContainer::DrawInfoOverlay()
    {
    const TBool narrow = (iRenderW < 300);
    char l1[128], l2[128];
    char* o = PutStr(l1, "FPS:"); o = PutNum(o, iFps);
    o = PutStr(o, " SC:"); o = PutNum(o, iTScene);
    o = PutStr(o, " CH:"); o = PutNum(o, iTChars);
    o = PutStr(o, " OH:"); o = PutNum(o, iTOther);
    o = PutStr(o, " PR:"); o = PutNum(o, iTPresent);
    o = PutStr(o, " T:"); PutNum(o, iCtx.st.trisDrawn);

    if (narrow)
        {
        o = PutStr(l2, "P1:"); o = PutNum(o, iBF.f[0].health);
        o = PutStr(o, " P2:"); o = PutNum(o, iBF.f[1].health);
        o = PutStr(o, " L"); o = PutNum(o, iGfxLevel);
        o = PutStr(o, iFrameIs16 ? " 16B " : " 32B ");
        o = PutStr(o, (iLastDispMode == EColor64K) ? "64K" : "16M");
        o = PutStr(o, " S:"); o = PutStr(o, iShadows ? "1" : "0");
        }
    else
        {
        o = PutStr(l2, "P1:"); o = PutNum(o, iBF.f[0].health);
        o = PutStr(o, " P2:"); o = PutNum(o, iBF.f[1].health);
        o = PutStr(o, " L"); o = PutNum(o, iGfxLevel);
        o = PutStr(o, iFrameIs16 ? " 16B " : " 32B ");
        o = PutStr(o, (iLastDispMode == EColor64K) ? "64K" : "16M");
        o = PutStr(o, " SH:"); o = PutStr(o, iShadows ? "ON" : "OFF");
        }
    if (iAudio)
        {
        o = PutStr(o, " A:");
        if (iAudio->Ready())
            {
            o = PutNum(o, iAudio->Rate() / 1000);
            o = PutStr(o, iAudio->Stereo() ? "S" : "M");
            if (!iAudio->BankOk()) PutStr(o, "!");
            }
        else if (iAudio->LastErr() != KErrNone)
            {
            o = PutStr(o, "E"); PutNum(o, iAudio->LastErr());
            }
        else
            {
            PutStr(o, "WAIT");
            }
        }

    const TInt scrY0 = 33, scrH = 24;
    const TInt tx = narrow ? 4 : 6;
    if (iFrameIs16)
        {
        // Zero-cost direct RGB565 overlay (~0.08 ms vs ~9-10 ms BLC_DrawText!): 0 expand, 0 soft-float, 0 FPS drop!
        TUint32* p32 = (TUint32*)(((TUint16*)iFb) + scrY0 * iRenderW);
        const TInt n32 = (iRenderW * scrH) >> 1;
        for (TInt i = 0; i < n32; ++i)
            p32[i] = (p32[i] >> 2) & 0x39E739E7u; // ~75% dark translucent bar, 2 px/word
        DrawStr5x7_16((TUint16*)iFb, iRenderW, iRenderH, tx, scrY0 + 3,  l1, 0x7FE7u); // crisp bright green
        DrawStr5x7_16((TUint16*)iFb, iRenderW, iRenderH, tx, scrY0 + 13, l2, 0xFFE7u); // crisp warm yellow
        return;
        }
    TUint32* p32 = iFb + scrY0 * iRenderW;
    const TInt n = iRenderW * scrH;
    for (TInt i = 0; i < n; ++i)
        p32[i] = 0xFF000000u | ((p32[i] >> 2) & 0x003F3F3Fu);
    DrawStr5x7_32(iFb, iRenderW, iRenderH, tx, scrY0 + 3,  l1, 0xFF78FF78u);
    DrawStr5x7_32(iFb, iRenderW, iRenderH, tx, scrY0 + 13, l2, 0xFFFFFF78u);
    }

void CBruceContainer::DrawFreeLookHint()
    {
    const TInt lg = (iApp.prof.language >= 0 && iApp.prof.language < BLLANG_COUNT) ? iApp.prof.language : 0;
    const char* l1 = (lg == BLLANG_VI)
        ? "CAMERA T\xE1\xBB\xB0 DO  2/4/6/8:Xoay  1/7:Zoom  3/9:Cao"
        : (lg == BLLANG_ID ? "KAMERA BEBAS  2/4/6/8:Putar  1/7:Zoom  3/9:Tinggi"
                           : "FREE LOOK  2/4/6/8:Orbit  1/7:Zoom  3/9:Height");
    const char* l2 = (lg == BLLANG_VI)
        ? "OK/0:KH\xC3\x93" "A & CH\xC6\xA0I   5:Reset g\xC3\xB3" "c   QL:Tho\xC3\xA1t"
        : (lg == BLLANG_ID ? "OK/0:KUNCI & MAIN   5:Reset   KMB:Keluar"
                           : "OK/0:LOCK & PLAY   5:Reset   BACK:Exit");
    if (iFrameIs16) Expand16To32();
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    const float hy = (iRenderW < iRenderH) ? 266.0f : 274.0f;
    BLC_DrawRect(&iCanvas, 0, hy, 480, 50, 0, 0, 0, 185);
    BLC_DrawRect(&iCanvas, 0, hy, 480, 2, 100, 255, 255, 220);
    BLC_DrawTextBox(&iCanvas, 0, l1, 8, hy + 4.0f, 464, 18, BLTXT_CENTER, BLTXT_SHADOW, 0, 120, 255, 255, 255, 0, 0);
    BLC_DrawTextBox(&iCanvas, 0, l2, 8, hy + 24.0f, 464, 18, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 235, 90, 255, 0, 0);
    }

// =====================================================================================
//  Hands-Free Automatic E72 Real-Hardware Benchmark Suite (writes E:\Data\BruceLee\e72_bench.txt)
// =====================================================================================
struct TBenchCase
    {
    const char* name;
    TInt arena;
    TInt p1;
    TInt p2;
    TInt level;
    TInt shadows;
    TInt cps;
    TInt audio;
    };

static const TInt KBenchCombatCount = 26;
static const TBenchCase KBenchCases[KBenchCombatCount] = {
    // 1..8: All 8 Graphics Levels on Market Day (Bruce 1 vs Shen Lo)
    { "MARKET_L1",        0, 0, 10, 1, 0, 0, 1 },
    { "MARKET_L2",        0, 0, 10, 2, 1, 0, 1 },
    { "MARKET_L3",        0, 0, 10, 3, 1, 1, 1 },
    { "MARKET_L4",        0, 0, 10, 4, 1, 1, 1 },
    { "MARKET_L5",        0, 0, 10, 5, 1, 1, 1 },
    { "MARKET_L6",        0, 0, 10, 6, 1, 1, 1 },
    { "MARKET_L7",        0, 0, 10, 7, 1, 1, 1 },
    { "MARKET_L8_1024",   0, 0, 10, 8, 1, 1, 1 },
    // 9..17: All Remaining 9 Arenas at L1 (Max FPS E72)
    { "MARKETB_L1",       1, 0, 10, 1, 0, 0, 1 },
    { "TEMPLE_L1",        2, 0, 10, 1, 0, 0, 1 },
    { "TEMPLEB_L1",       3, 0, 10, 1, 0, 0, 1 },
    { "HARBOUR_L1",       4, 0, 10, 1, 0, 0, 1 },
    { "HARBOURB_L1",      5, 0, 10, 1, 0, 0, 1 },
    { "TOURN_L1",         6, 0, 10, 1, 0, 0, 1 },
    { "TOURNB_L1",        7, 0, 10, 1, 0, 0, 1 },
    { "ROOFS_L1",         8, 0, 10, 1, 0, 0, 1 },
    { "ROOFSB_L1",        9, 0, 10, 1, 0, 0, 1 },
    // 18..21: Heavy Arenas at L4 (Standard Q0)
    { "MARKETB_L4",       1, 0, 10, 4, 1, 1, 1 },
    { "TEMPLE_L4",        2, 0, 10, 4, 1, 1, 1 },
    { "HARBOUR_L4",       4, 0, 10, 4, 1, 1, 1 },
    { "ROOFSB_L4",        9, 0, 10, 4, 1, 1, 1 },
    // 22..25: Heavy Double-CPS & Shadow Stress (The Master vs Chief V2 on Market)
    { "HEAVY_L1_NOCPS",   0, 4, 14, 1, 0, 0, 1 },
    { "HEAVY_L1_CPS",     0, 4, 14, 1, 0, 1, 1 },
    { "HEAVY_L1_CPSSH",   0, 4, 14, 1, 1, 1, 1 },
    { "HEAVY_L4_CPSSH",   0, 4, 14, 4, 1, 1, 1 },
    // 26: Audio Mixer Overhead Check (Market L1 Audio OFF vs Step 1 Audio ON)
    { "MARKET_L1_NOAUD",  0, 0, 10, 1, 0, 0, 0 }
};

TBool CBruceContainer::BenchWriteText(const char* aText, TBool aCreateNew)
    {
    RFs fs;
    if (fs.Connect() != KErrNone) return EFalse;
    TFileName path;
    if (!iBenchPath[0])
        {
        const char* cands[3] = {
            "E:\\Data\\BruceLee\\e72_bench.txt",
            "E:\\BruceLee\\e72_bench.txt",
            "C:\\Data\\BruceLee\\e72_bench.txt"
        };
        TInt pref = (gDataRootIdx >= 0 && gDataRootIdx <= 2) ? gDataRootIdx : 0;
        TInt order[3] = { pref, (pref + 1) % 3, (pref + 2) % 3 };
        TBool ok = EFalse;
        for (TInt i = 0; i < 3; ++i)
            {
            const char* c = cands[order[i]];
            path.Zero();
            for (TInt k = 0; c[k]; ++k) path.Append((TChar)c[k]);
            // Ensure parent directory exists
            TInt lastSl = 0;
            for (TInt k = 0; c[k]; ++k) if (c[k] == '\\') lastSl = k;
            TFileName dir;
            for (TInt k = 0; k <= lastSl; ++k) dir.Append((TChar)c[k]);
            fs.MkDirAll(dir);
            RFile tf;
            if (tf.Replace(fs, path, EFileWrite) == KErrNone)
                {
                tf.Close();
                PutStr(iBenchPath, c);
                ok = ETrue;
                break;
                }
            }
        if (!ok)
            {
            TFileName priv;
            fs.PrivatePath(priv);
            RProcess proc;
            TFileName appPath = proc.FileName();
            TFileName dir(appPath.Left(2));
            dir.Append(priv);
            fs.MkDirAll(dir);
            path.Copy(dir);
            path.Append(_L("e72_bench.txt"));
            PutStr(iBenchPath, "private\\e72_bench.txt");
            }
        }
    else
        {
        path.Zero();
        for (TInt k = 0; iBenchPath[k]; ++k) path.Append((TChar)iBenchPath[k]);
        }

    RFile f;
    TInt r = aCreateNew ? f.Replace(fs, path, EFileWrite) : f.Open(fs, path, EFileWrite);
    if (r != KErrNone && !aCreateNew) r = f.Replace(fs, path, EFileWrite);
    if (r == KErrNone)
        {
        if (!aCreateNew)
            {
            TInt pos = 0;
            f.Seek(ESeekEnd, pos);
            }
        TInt len = 0;
        while (aText[len]) ++len;
        f.Write(TPtrC8((const TUint8*)aText, len));
        f.Close();
        }
    fs.Close();
    return (r == KErrNone);
    }

void CBruceContainer::StartAutoBench()
    {
    if (!iFightOk || !iFightActive) return;
    ReleaseGameKeys();
    iDev = EFalse;
    iDevPreviewLive = EFalse;
    iFreeLook = EFalse;
    iFreeKeys = 0;
    iCamLockMode = 0;

    // Save current fight settings to restore cleanly on finish/abort
    iBenchSavedArena    = iArena;
    iBenchSavedChar[0]  = iCharIdx[0];
    iBenchSavedChar[1]  = iCharIdx[1];
    iBenchSavedMode[0]  = iMode[0];
    iBenchSavedMode[1]  = iMode[1];
    iBenchSavedAiLvl    = iAiLevel;
    iBenchSavedGfx      = iGfxLevel;
    iBenchSavedShOpt    = iApp.prof.shadowOpt;
    iBenchSavedCpsOpt   = iApp.prof.cpsOpt;
    iBenchSavedScAnimOpt= iApp.prof.sceneAnimOpt;
    iBenchSavedSh       = iShadows;
    iBenchSavedCps      = iCpsEnabled;
    iBenchSavedScAnim   = iSceneAnim;
    iBenchSavedInfo     = iShowInfo;
    iBenchSavedSimPause = iSimPause;

    iSimPause = EFalse;
    iShowInfo = EFalse;
    iManual[0] = iManual[1] = 0;
    iBenchPath[0] = 0;
    iBenchState = 1;
    iBenchStep = 0;
    iBenchSub = 0;
    iBenchFrames = 0;
    PutStr(iBenchLabel, "HW MICROBENCH + PASSES");
    iHaveLast = EFalse;
    }

void CBruceContainer::StopAutoBench(TBool aAborted)
    {
    if (!iBenchState) return;
    if (aAborted && iBenchState == 1)
        {
        BenchWriteText("\r\n# STOPPED BY USER\r\n", EFalse);
        }
    iBenchState = 0;
    iBenchStep = 0;
    iBenchSub = 0;
    if (iAudio) iAudio->SetPaused(EFalse);

    // Restore original fight configuration cleanly
    iApp.prof.shadowOpt    = iBenchSavedShOpt;
    iApp.prof.cpsOpt       = iBenchSavedCpsOpt;
    iApp.prof.sceneAnimOpt = iBenchSavedScAnimOpt;
    ApplyGraphicsLevel(iBenchSavedGfx, EFalse);
    iShadows    = iBenchSavedSh;
    iCpsEnabled = iBenchSavedCps;
    iSceneAnim  = iBenchSavedScAnim;
    iShowInfo   = iBenchSavedInfo;
    iSimPause   = iBenchSavedSimPause;
    iMode[0]    = iBenchSavedMode[0];
    iMode[1]    = iBenchSavedMode[1];
    iAiLevel    = iBenchSavedAiLvl;

    LoadArena(iBenchSavedArena >= 0 ? iBenchSavedArena : 0);
    LoadFighter(0, iBenchSavedChar[0] >= 0 ? iBenchSavedChar[0] : 0);
    LoadFighter(1, iBenchSavedChar[1] >= 0 ? iBenchSavedChar[1] : 10);
    SetupFighters();
    if (iAudio && !iActiveReq.isAttract && iArena >= 0 && iArena < (TInt)BL_NUM_ARENAS)
        {
        iAudio->PlayMusic(KArenas[iArena].music);
        iAudio->SetFightSfxPaused(EFalse);
        }
    ReleaseGameKeys();
    iHaveLast = EFalse;
    }

void CBruceContainer::RunBenchMicro()
    {
    char buf[2048];
    char* o = buf;
    TInt machUid = 0, cpuMhz = 0, ramTot = 0, ramFree = 0, heapBig = 0;
    HAL::Get(HALData::EMachineUid, machUid);
    HAL::Get(HALData::ECPUSpeed, cpuMhz);
    HAL::Get(HALData::EMemoryRAM, ramTot);
    HAL::Get(HALData::EMemoryRAMFree, ramFree);
    TInt heapAvail = User::Heap().Available(heapBig);

    o = PutStr(o, "========================================================================\r\n");
    o = PutStr(o, " BruceLee S60 v0.52.0 - REAL HARDWARE AUTO BENCH REPORT\r\n");
    o = PutStr(o, "========================================================================\r\n");
    o = PutStr(o, "HW: uid="); o = PutHex32(o, (TUint32)machUid);
    o = PutStr(o, " cpu="); o = PutNum(o, cpuMhz);
    o = PutStr(o, "kHz ramTot="); o = PutNum(o, ramTot >> 10);
    o = PutStr(o, "KB ramFree="); o = PutNum(o, ramFree >> 10);
    o = PutStr(o, "KB heapFree="); o = PutNum(o, heapAvail >> 10);
    o = PutStr(o, "KB disp="); o = PutStr(o, (iLastDispMode == EColor64K) ? "64K" : "16MU");
    o = PutStr(o, " root="); o = PutNum(o, gDataRootIdx);
    o = PutStr(o, "\r\n\r\n[SECTION 1: RAW MEMORY, VRAM BLIT & HUD MICROBENCHMARKS]\r\n");

    // 1. RAM Mem::Copy bandwidth (153.6KB RGB565 & 307.2KB XRGB32, 100x each)
    User::ResetInactivityTime();
    if (iFb && iBgFb)
        {
        TTime t0, t1;
        t0.UniversalTime();
        for (TInt i = 0; i < 100; ++i) Mem::Copy(iBgFb, iFb, 320 * 240 * 2);
        t1.UniversalTime();
        TUint32 us16 = (TUint32)DiffUs(t1, t0); if (us16 < 1u) us16 = 1u;
        o = PutStr(o, "MEMCPY_153KB (100x): "); o = PutDec1(o, us16 / 10000u);
        o = PutStr(o, " ms/fr | "); o = PutDec1(o, 153600000u / us16); o = PutStr(o, " MB/s\r\n");

        t0.UniversalTime();
        for (TInt i = 0; i < 100; ++i) Mem::Copy(iBgFb, iFb, 320 * 240 * 4);
        t1.UniversalTime();
        TUint32 us32 = (TUint32)DiffUs(t1, t0); if (us32 < 1u) us32 = 1u;
        o = PutStr(o, "MEMCPY_307KB (100x): "); o = PutDec1(o, us32 / 10000u);
        o = PutStr(o, " ms/fr | "); o = PutDec1(o, 307200000u / us32); o = PutStr(o, " MB/s\r\n");
        }

    // 2. Real LCD VRAM Present16 & Present32 (50x each: separate pure CPU->VRAM copy vs EndUpdate vsync wait!)
    if (iScreen && iFb)
        {
        TInt mode = 0, pitch = 0, got = 0;
        TUint32 copyUs = 0u, syncUs = 0u;
        for (TInt i = 0; i < 50; ++i)
            {
            TTime t0, t1, t2;
            t0.UniversalTime();
            TUint8* dst = iScreen->BeginUpdate(mode, pitch);
            if (dst)
                {
                Present16(dst, mode, pitch);
                t1.UniversalTime();
                iScreen->EndUpdate();
                t2.UniversalTime();
                copyUs += (TUint32)DiffUs(t1, t0);
                syncUs += (TUint32)DiffUs(t2, t1);
                got++;
                }
            }
        if (copyUs < 1u) copyUs = 1u;
        TUint32 n16 = (got > 0) ? (TUint32)got : 1u;
        o = PutStr(o, "PRESENT16    ("); o = PutNum(o, got); o = PutStr(o, "x): copy=");
        o = PutDec1(o, copyUs / (n16 * 100u)); o = PutStr(o, "ms sync=");
        o = PutDec1(o, syncUs / (n16 * 100u)); o = PutStr(o, "ms | src=");
        o = PutDec1(o, (n16 * 1536000u) / copyUs); o = PutStr(o, " MB/s | mode=");
        o = PutStr(o, (mode == EColor64K) ? "64K" : "16MU"); o = PutStr(o, " pitch=");
        o = PutNum(o, pitch); o = PutStr(o, "\r\n");

        if (iFrameIs16) Expand16To32();
        got = 0; copyUs = 0u; syncUs = 0u;
        iPresentSrc = iFb;
        for (TInt i = 0; i < 50; ++i)
            {
            TTime t0, t1, t2;
            t0.UniversalTime();
            TUint8* dst = iScreen->BeginUpdate(mode, pitch);
            if (dst)
                {
                Present(dst, mode, pitch);
                t1.UniversalTime();
                iScreen->EndUpdate();
                t2.UniversalTime();
                copyUs += (TUint32)DiffUs(t1, t0);
                syncUs += (TUint32)DiffUs(t2, t1);
                got++;
                }
            }
        if (copyUs < 1u) copyUs = 1u;
        TUint32 n32 = (got > 0) ? (TUint32)got : 1u;
        o = PutStr(o, "PRESENT32    ("); o = PutNum(o, got); o = PutStr(o, "x): copy=");
        o = PutDec1(o, copyUs / (n32 * 100u)); o = PutStr(o, "ms sync=");
        o = PutDec1(o, syncUs / (n32 * 100u)); o = PutStr(o, "ms | src=");
        o = PutDec1(o, (n32 * 3072000u) / copyUs); o = PutStr(o, " MB/s\r\n");
        }

    // 3. Real-hardware ARM1176 L1D cache proof: 256x256 tilted-wall reads (LINEAR vs 4x4 TILED, 256K samples)
    if (iFb)
        {
        TUint16* tex = (TUint16*)iFb;
        for (TInt i = 0; i < 65536; ++i) tex[i] = (TUint16)(i ^ (i >> 5));
        volatile TUint32 sink = 0u;
        TTime t0, t1;
        t0.UniversalTime();
        TUint32 sumL = 0u, uu = 0u, vv = 0u;
        for (TInt p = 0; p < 4; ++p)
            {
            for (TInt k = 0; k < 65536; ++k)
                {
                sumL += tex[((vv >> 16) & 0xFF00u) | (uu >> 24)];
                uu += 0x00199999u; vv += 0x01333333u;
                }
            }
        t1.UniversalTime();
        sink = sumL;
        TUint32 usLin = (TUint32)DiffUs(t1, t0);

        t0.UniversalTime();
        TUint32 sumT = 0u; uu = 0u; vv = 0u;
        for (TInt p = 0; p < 4; ++p)
            {
            for (TInt k = 0; k < 65536; ++k)
                {
                sumT += tex[((vv >> 16) & 0xFC00u) | ((uu >> 22) & 0x03F0u) | ((vv >> 22) & 0x000Cu) | ((uu >> 24) & 3u)];
                uu += 0x00199999u; vv += 0x01333333u;
                }
            }
        t1.UniversalTime();
        sink ^= sumT;
        TUint32 usTile = (TUint32)DiffUs(t1, t0);
        o = PutStr(o, "TEX_LIN_256  (256K): "); o = PutDec1(o, usLin / 100u);
        o = PutStr(o, " ms | TEX_TILE_256 (256K): "); o = PutDec1(o, usTile / 100u); o = PutStr(o, " ms\r\n");

        // 3b. Real-hardware ARM1176 L1D proof: 128x128 tilted-wall reads (LINEAR vs 4x4 TILED, 256K samples)
        t0.UniversalTime();
        TUint32 sumL128 = 0u; uu = 0u; vv = 0u;
        for (TInt p = 0; p < 4; ++p)
            {
            for (TInt k = 0; k < 65536; ++k)
                {
                sumL128 += tex[((vv >> 18) & 0x3F80u) | (uu >> 25)];
                uu += 0x00199999u; vv += 0x01333333u;
                }
            }
        t1.UniversalTime();
        sink ^= sumL128;
        TUint32 usLin128 = (TUint32)DiffUs(t1, t0);

        t0.UniversalTime();
        TUint32 sumT128 = 0u; uu = 0u; vv = 0u;
        for (TInt p = 0; p < 4; ++p)
            {
            for (TInt k = 0; k < 65536; ++k)
                {
                sumT128 += tex[((vv >> 18) & 0x3E00u) | ((uu >> 23) & 0x01F0u) | ((vv >> 23) & 0x000Cu) | ((uu >> 25) & 3u)];
                uu += 0x00199999u; vv += 0x01333333u;
                }
            }
        t1.UniversalTime();
        sink ^= sumT128;
        TUint32 usTile128 = (TUint32)DiffUs(t1, t0);
        o = PutStr(o, "TEX_LIN_128  (256K): "); o = PutDec1(o, usLin128 / 100u);
        o = PutStr(o, " ms | TEX_TILE_128 (256K): "); o = PutDec1(o, usTile128 / 100u); o = PutStr(o, " ms\r\n");
        }

    // 4. DrawHud16 & DrawHud32 (100x each; force BM_FIGHT so HUD always renders even if triggered during Intro)
    if (iFb)
        {
        TInt savedMState = iBF.mState;
        iBF.mState = BM_FIGHT;
        HudReset(100);
        TTime t0, t1;
        t0.UniversalTime();
        for (TInt i = 0; i < 100; ++i) DrawHud16((TUint16*)iFb);
        t1.UniversalTime();
        TUint32 usH16 = (TUint32)DiffUs(t1, t0);
        o = PutStr(o, "DRAW_HUD16   (100x): "); o = PutDec1(o, usH16 / 10000u); o = PutStr(o, " ms/fr\r\n");

        t0.UniversalTime();
        for (TInt i = 0; i < 100; ++i) DrawHud(iFb);
        t1.UniversalTime();
        TUint32 usH32 = (TUint32)DiffUs(t1, t0);
        o = PutStr(o, "DRAW_HUD32   (100x): "); o = PutDec1(o, usH32 / 10000u); o = PutStr(o, " ms/fr\r\n");
        iBF.mState = savedMState;
        }

    BenchWriteText(buf, ETrue);

    // 4. Isolated 3D Pass Breakdown on Market Day (arena=0, Bruce 1 vs Shen Lo) at L1, L4, L6
    o = buf;
    o = PutStr(o, "\r\n[SECTION 2: ISOLATED 3D PASS BREAKDOWN - MARKET DAY (BRUCE vs SHEN LO, 8x AVG)]\r\n");
    LoadArena(0);
    LoadFighter(0, 0);
    LoadFighter(1, 10);
    iMode[0] = 1; iMode[1] = 1; iAiLevel = 2;
    SetupFighters();
    iBF.mState = BM_FIGHT;
    iBF.mVisible[0] = iBF.mVisible[1] = 1;
    iBF.f[0].pos[0] = -85 * 65536; iBF.f[0].pos[1] = 0; iBF.f[0].yaw = 256;
    iBF.f[1].pos[0] =  85 * 65536; iBF.f[1].pos[1] = 0; iBF.f[1].yaw = 768;
    // Force deterministic standing idle pose on both fighters so Section 2 is 100% reproducible across runs!
    BF_ForceAnim(&iBF, 0, "idle", (TUint32)iSimMs);
    BF_ForceAnim(&iBF, 1, "idle", (TUint32)iSimMs);
    ApplyAnimChanges();
    iFrame16[0] = 0; iFrame16[1] = 0;
    BCamDrv_Reset(&iAcDrv);
    iWasAnimCam = EFalse;
    iCs[0] = iBF.f[0].pos[0]; iCs[1] = 0; iCs[2] = iBF.f[1].pos[0]; iCs[3] = 0;
    iCsAcc = 0;
    UpdateCamera(33);

    const BLArenaDef& ar = KArenas[0];
    for (TInt i = 0; i < 3; ++i) { iCtx.light.dir[i] = ar.lightDir[i]; iCtx.light.col[i] = ar.lightCol[i]; }
    s32 floorAt[2];
    float floorAtF[2];
    TInt pl[2][12], amb[2][3];
    for (TInt s = 0; s < 2; ++s)
        {
        floorAt[s] = BL4_SceneFloorAt(&iScene, iBF.f[s].pos[0], iBF.f[s].pos[1]);
        floorAtF[s] = (float)floorAt[s] * (1.0f / 65536.0f);
        BL4_MatYaw(pl[s], iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], floorAt[s]);
        BL4_StageAmbient(ar.amb, iBF.f[s].pos[0], iBF.f[s].pos[1], amb[s]);
        }

    static const TInt KPassLvls[3] = { 1, 4, 6 };
    for (TInt li = 0; li < 3; ++li)
        {
        User::ResetInactivityTime();
        TInt lvl = KPassLvls[li];
        ApplyGraphicsLevel(lvl, EFalse);
        iCtx.fb16 = (u16*)iFb;
        iFrameIs16 = ETrue;
        const TInt iters = 8;
        const TInt clearCol = 1; // Always clear color buffer (matches glClear, eliminates Harbour skybox-horizon gap stale pixels!)
        TUint32 uPose = 0, uClr = 0, uChOp = 0, uScOp = 0, uSh = 0, uScAl = 0, uChAl = 0;
        TInt tChOp = 0, kChOp = 0, tScOp = 0, kScOp = 0, tScAl = 0, kScAl = 0;
        for (TInt it = 0; it < iters; ++it)
            {
            TTime a, b;
            a.UniversalTime();
            MakePose(0); MakePose(1);
            TInt clampOn[2] = { 0, 0 };
            for (TInt s = 0; s < 2; ++s)
                {
                s32 tz = BL4_ComputeFloorLift(&iModel[s], &iPose[s], floorAt[s]);
                TInt pb = (iModel[s].pelvisBone >= 0 && iModel[s].pelvisBone < iModel[s].nBones) ? (TInt)iModel[s].pelvisBone : 0;
                clampOn[s] = (iModel[s].nBones > 0 && iPose[s].W[pb][11] < (72 << 16)) ? 1 : 0;
                BL4_MatYaw(pl[s], iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tz);
                if (iCps[s].active) BL4_CPS_Step(&iCps[s], &iModel[s], &iPose[s], pl[s], 33, floorAtF[s]);
                }
            b.UniversalTime(); uPose += (TUint32)DiffUs(b, a);

            a.UniversalTime();
            BL4_ClearScene(&iCtx, 0, clearCol);
            b.UniversalTime(); uClr += (TUint32)DiffUs(b, a);

            iCtx.st.tris = iCtx.st.trisDrawn = iCtx.st.pixels = iCtx.st.spans = 0;
            a.UniversalTime();
            for (TInt s = 0; s < 2; ++s)
                {
                iCtx.floorClampOn = clampOn[s];
                iCtx.floorClampZ = floorAt[s] + 36045;
                for (TInt k = 0; k < 3; ++k) iCtx.light.amb[k] = amb[s][k];
                BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 0);
                }
            iCtx.floorClampOn = 0;
            b.UniversalTime(); uChOp += (TUint32)DiffUs(b, a);
            tChOp = iCtx.st.trisDrawn; kChOp = iCtx.st.pixels >> 10;

            iCtx.st.tris = iCtx.st.trisDrawn = iCtx.st.pixels = iCtx.st.spans = 0;
            a.UniversalTime();
            BL4_UpdateHiZ(&iCtx);
            BL4_DrawScenePass(&iCtx, &iScene, 0, 3);
            b.UniversalTime(); uScOp += (TUint32)DiffUs(b, a);
            tScOp = iCtx.st.trisDrawn; kScOp = iCtx.st.pixels >> 10;

            a.UniversalTime();
            BL4_ShadowBegin(&iCtx);
            BL4_DrawShadow(&iCtx, &iModel[0], &iPose[0], pl[0], floorAt[0]);
            BL4_DrawShadow(&iCtx, &iModel[1], &iPose[1], pl[1], floorAt[1]);
            b.UniversalTime(); uSh += (TUint32)DiffUs(b, a);

            iCtx.st.tris = iCtx.st.trisDrawn = iCtx.st.pixels = iCtx.st.spans = 0;
            a.UniversalTime();
            BL4_DrawScenePass(&iCtx, &iScene, 0, 4);
            b.UniversalTime(); uScAl += (TUint32)DiffUs(b, a);
            tScAl = iCtx.st.trisDrawn; kScAl = iCtx.st.pixels >> 10;

            a.UniversalTime();
            for (TInt s = 0; s < 2; ++s)
                {
                iCtx.floorClampOn = clampOn[s];
                iCtx.floorClampZ = floorAt[s] + 36045;
                for (TInt k = 0; k < 3; ++k) iCtx.light.amb[k] = amb[s][k];
                BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 1);
                }
            iCtx.floorClampOn = 0;
            b.UniversalTime(); uChAl += (TUint32)DiffUs(b, a);
            }
        const TUint32 div10 = (TUint32)(iters * 100);
        TUint32 totNoSh = uPose + uClr + uChOp + uScOp + uScAl + uChAl;
        o = PutStr(o, "PASS L"); o = PutNum(o, lvl);
        o = PutStr(o, ": pose="); o = PutDec1(o, uPose / div10);
        o = PutStr(o, " clr="); o = PutDec1(o, uClr / div10);
        o = PutStr(o, " chOp="); o = PutDec1(o, uChOp / div10);
        o = PutStr(o, " scOp="); o = PutDec1(o, uScOp / div10);
        o = PutStr(o, " sh="); o = PutDec1(o, uSh / div10);
        o = PutStr(o, " scAl="); o = PutDec1(o, uScAl / div10);
        o = PutStr(o, " chAl="); o = PutDec1(o, uChAl / div10);
        o = PutStr(o, " | sumNoSh="); o = PutDec1(o, totNoSh / div10);
        o = PutStr(o, "ms | chTri="); o = PutNum(o, tChOp);
        o = PutStr(o, " chKp="); o = PutNum(o, kChOp);
        o = PutStr(o, " scTri="); o = PutNum(o, tScOp);
        o = PutStr(o, " scKp="); o = PutNum(o, kScOp);
        o = PutStr(o, " alTri="); o = PutNum(o, tScAl);
        o = PutStr(o, " alKp="); o = PutNum(o, kScAl);
        o = PutStr(o, "\r\n");
        }

    o = PutStr(o, "\r\n[SECTION 3: LIVE AI-VS-AI COMBAT BENCHMARK (MOVING CAMERA, 5.0s EACH)]\r\n");
    o = PutStr(o, "STEP    SCENARIO           LVL  FMT SH CPS AUD |  FPS   avg   p95 |   SC    CH    OH    PR |  tri  kpix  span  bg% | freeRAM\r\n");
    BenchWriteText(buf, EFalse);
    }

void CBruceContainer::BeginBenchStep(TInt aStepIdx)
    {
    if (aStepIdx < 1 || aStepIdx > KBenchCombatCount) return;
    User::ResetInactivityTime();
    const TBenchCase& bc = KBenchCases[aStepIdx - 1];
    PutStr(iBenchLabel, bc.name);

    // Apply target graphics level & overrides BEFORE loading arena (handles L8 1024px vs L1..L7 512px!)
    iApp.prof.shadowOpt = (unsigned char)(bc.shadows ? 2 : 1);
    ApplyGraphicsLevel(bc.level, EFalse);
    iShadows    = bc.shadows ? ETrue : EFalse;
    iCpsEnabled = bc.cps ? ETrue : EFalse;
    iSceneAnim  = (bc.level >= 6) ? ETrue : EFalse;
    if (iAudio) iAudio->SetPaused(bc.audio ? EFalse : ETrue);

    LoadArena(bc.arena);
    LoadFighter(0, bc.p1);
    LoadFighter(1, bc.p2);
    iMode[0] = 1; // AI STANDARD vs AI STANDARD
    iMode[1] = 1;
    iAiLevel = 2;

    // Configure non-stop instant combat (no intros/ready text, immortal so fights never stop mid-bench!)
    BLMatchReq savedReq = iActiveReq;
    iActiveReq.isTraining = 1;
    iActiveReq.isAttract  = 0;
    iActiveReq.p1InfRage  = 1;
    iActiveReq.oppInfRage = 1;
    SetupFighters();
    iActiveReq = savedReq;
    iBF.f[0].infHealth = 1; iBF.f[0].immortal = 1; iBF.f[0].rage = 70;
    iBF.f[1].infHealth = 1; iBF.f[1].immortal = 1; iBF.f[1].rage = 70;
    if (iAudio && bc.audio && iArena >= 0 && iArena < (TInt)BL_NUM_ARENAS)
        iAudio->PlayMusic(KArenas[iArena].music);

    iBenchSub = 1; // start 500ms warmup
    iBenchPhaseT0.UniversalTime();
    iBenchUsTot = iBenchUsScene = iBenchUsChars = iBenchUsHud = iBenchUsPres = 0u;
    iBenchTris = iBenchKpix = iBenchSpans = 0u;
    iBenchBgHits = 0;
    iBenchFrames = 0;
    iHaveLast = EFalse;
    }

void CBruceContainer::FinishBenchStep()
    {
    if (iBenchStep < 1 || iBenchStep > KBenchCombatCount) return;
    const TBenchCase& bc = KBenchCases[iBenchStep - 1];
    TUint32 n = (iBenchFrames > 0) ? (TUint32)iBenchFrames : 1u;
    TUint32 totMs = iBenchUsTot / 1000u; if (totMs < 1u) totMs = 1u;
    TUint32 fps10 = (n * 10000u) / totMs;
    TUint32 avg10 = iBenchUsTot / (n * 100u);
    TUint32 sc10  = iBenchUsScene / (n * 100u);
    TUint32 ch10  = iBenchUsChars / (n * 100u);
    TUint32 oh10  = iBenchUsHud / (n * 100u);
    TUint32 pr10  = iBenchUsPres / (n * 100u);

    // Insertion-sort up to 256 frame times for exact p95
    TInt cnt = (iBenchFrames < 256) ? iBenchFrames : 256;
    for (TInt i = 1; i < cnt; ++i)
        {
        TUint16 v = iBenchFrameMs10[i];
        TInt j = i - 1;
        while (j >= 0 && iBenchFrameMs10[j] > v) { iBenchFrameMs10[j + 1] = iBenchFrameMs10[j]; --j; }
        iBenchFrameMs10[j + 1] = v;
        }
    TUint32 p95_10 = (cnt > 0) ? (TUint32)iBenchFrameMs10[(cnt * 95) / 100] : avg10;
    TInt ramFree = 0;
    HAL::Get(HALData::EMemoryRAMFree, ramFree);

    char line[256];
    char* o = line;
    *o++ = '[';
    if (iBenchStep < 10) *o++ = '0';
    o = PutNum(o, iBenchStep);
    o = PutStr(o, "/"); o = PutNum(o, KBenchCombatCount); o = PutStr(o, "] ");
    o = PutPadStr(o, bc.name, 18);
    o = PutStr(o, " L"); o = PutNum(o, bc.level);
    o = PutStr(o, iFrameIs16 ? "  16B " : "  32B ");
    o = PutNum(o, bc.shadows); o = PutStr(o, "   ");
    o = PutNum(o, bc.cps);     o = PutStr(o, "   ");
    o = PutNum(o, bc.audio);   o = PutStr(o, "  | ");
    o = PutDec1(o, fps10);     o = PutStr(o, "  ");
    o = PutDec1(o, avg10);     o = PutStr(o, "  ");
    o = PutDec1(o, p95_10);    o = PutStr(o, " | ");
    o = PutDec1(o, sc10);      o = PutStr(o, "  ");
    o = PutDec1(o, ch10);      o = PutStr(o, "  ");
    o = PutDec1(o, oh10);      o = PutStr(o, "  ");
    o = PutDec1(o, pr10);      o = PutStr(o, " | ");
    o = PutUNum(o, iBenchTris / n);  o = PutStr(o, "  ");
    o = PutUNum(o, iBenchKpix / n);  o = PutStr(o, "  ");
    o = PutUNum(o, iBenchSpans / n); o = PutStr(o, "  ");
    o = PutUNum(o, ((TUint32)iBenchBgHits * 100u) / n); o = PutStr(o, "% | t=");
    o = PutNum(o, iLoadedArenaMaxTex); o = PutStr(o, " ram=");
    o = PutNum(o, ramFree >> 10); o = PutStr(o, "KB\r\n");
    BenchWriteText(line, EFalse);
    }

void CBruceContainer::DrawBenchOverlay()
    {
    if (iBenchState == 2)
        {
        if (iFrameIs16) Expand16To32();
        BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
        BLC_DrawRect(&iCanvas, 24, 62, 432, 196, 0, 16, 8, 232);
        BLC_DrawRect(&iCanvas, 24, 62, 432, 3, 80, 255, 120, 255);
        BLC_DrawRect(&iCanvas, 24, 255, 432, 3, 80, 255, 120, 255);
        BLC_DrawTextBox(&iCanvas, 0, "AUTO BENCH COMPLETE!", 36, 78, 408, 28,
                        BLTXT_CENTER, BLTXT_SHADOW, 0, 100, 255, 130, 255, 0, 0);
        BLC_DrawTextBox(&iCanvas, 0, "All 27 real-hardware tests saved to:", 36, 118, 408, 24,
                        BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 255, 0, 0);
        BLC_DrawTextBox(&iCanvas, 0, iBenchPath[0] ? iBenchPath : "E:\\Data\\BruceLee\\e72_bench.txt",
                        30, 148, 420, 28, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 230, 80, 255, 0, 0);
        BLC_DrawTextBox(&iCanvas, 0, "Send this file back for E72 FPS tuning!", 36, 186, 408, 24,
                        BLTXT_CENTER, BLTXT_SHADOW, 0, 180, 230, 255, 255, 0, 0);
        BLC_DrawTextBox(&iCanvas, 0, "Press OK or BACK to return", 36, 222, 408, 24,
                        BLTXT_CENTER, BLTXT_SHADOW, 0, 150, 255, 150, 255, 0, 0);
        return;
        }
    if (iBenchState != 1) return;

    char msg[96];
    char* o = PutStr(msg, "AUTO BENCH ");
    o = PutNum(o, iBenchStep);
    o = PutStr(o, "/");
    o = PutNum(o, KBenchCombatCount);
    o = PutStr(o, ": ");
    o = PutStr(o, iBenchLabel);
    o = PutStr(o, (iBenchSub == 1) ? " [WARM]" : " [RSK:Stop]");

    if (iFrameIs16)
        {
        // Partial-band 16-bit strip at bottom: ZERO Expand16To32(), keeps 16B Present16 active!
        const TInt scrH = (iRenderW < iRenderH) ? 30 : 26;
        const TInt scrY0 = iRenderH - scrH, n = iRenderW * scrH;
        TUint16* band16 = ((TUint16*)iFb) + scrY0 * iRenderW;
        TUint32* scratch = iFb + 38400;
        for (TInt i = 0; i < n; ++i)
            {
            TUint32 c = band16[i];
            scratch[i] = 0xFF000000u | ((c & 0xF800u) << 8) | ((c & 0x07E0u) << 5) | ((c & 0x001Fu) << 3);
            }
        const TInt savedVpY = iCanvas.vpY;
        BLC_BeginFrame(&iCanvas, (unsigned*)scratch);
        iCanvas.vpY = 0;
        iCanvas.clip[0].y1 = scrH;
        BLC_DrawRect(&iCanvas, 0, 0, 480, 44, 0, 0, 0, 195);
        BLC_DrawTextBox(&iCanvas, 0, msg, 8, 6, 464, 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 110, 255, 140, 255, 0, 0);
        iCanvas.vpY = savedVpY;
        for (TInt i = 0; i < n; ++i)
            {
            TUint32 p = scratch[i];
            band16[i] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
            }
        return;
        }
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    BLC_DrawRect(&iCanvas, 0, 286, 480, 34, 0, 0, 0, 195);
    BLC_DrawTextBox(&iCanvas, 0, msg, 8, 290, 464, 24, BLTXT_CENTER, BLTXT_SHADOW, 0, 110, 255, 140, 255, 0, 0);
    }

// =====================================================================================
//  Input (Customizable KeyMap + Nokia E72 QWERTY + D-pad + S60v3 Softkeys + * / #)
// =====================================================================================
static TInt ScanToKeyCode(TInt aSc)
    {
    if (aSc >= '0' && aSc <= '9') return aSc;
    if (aSc >= EStdKeyNkp0 && aSc <= EStdKeyNkp9) return '0' + (aSc - EStdKeyNkp0);
    if (aSc >= 'A' && aSc <= 'Z') return aSc;
    if (aSc >= 'a' && aSc <= 'z') return aSc - 32;
    switch (aSc)
        {
        case EStdKeyNkpAsterisk: case '*': return '*';
        case EStdKeyHash:        case '#': return '#';
        case EStdKeyUpArrow:               return BLKC_UP;
        case EStdKeyDownArrow:             return BLKC_DOWN;
        case EStdKeyLeftArrow:             return BLKC_LEFT;
        case EStdKeyRightArrow:            return BLKC_RIGHT;
        case EStdKeyDevice3: case EStdKeyEnter: return BLKC_OK;
        case EStdKeyDevice0:               return BLKC_LSK;
        case EStdKeySpace:                 return BLKC_SPACE;
        default: return BLKC_NONE;
        }
    }

// Nokia E72 hardware keypad overlay: QWERTY letters overlaid on numeric pad
static TInt QwertyAliasToDigit(TInt aKc)
    {
    switch (aKc)
        {
        case 'R': return '1';
        case 'T': return '2';
        case 'Y': return '3';
        case 'F': return '4';
        case 'G': return '5';
        case 'H': return '6';
        case 'V': return '7';
        case 'B': return '8';
        case 'N': return '9';
        case 'M': return '0';
        case 'U': return '*';
        case 'J': return '#';
        default: return BLKC_NONE;
        }
    }

static TBool IsBackScan(TInt aSc)
    {
    return (aSc == EStdKeyDevice1 || aSc == EStdKeyBackspace || aSc == EStdKeyEscape);
    }

static TBool IsDevHotkeyScan(TInt aSc)
    {
    return (aSc == EStdKeyYes || aSc == EStdKeyF1 || aSc == EStdKeyForwardSlash || aSc == '/');
    }

TInt CBruceContainer::MapKeyToFightPhys(TInt aKc) const
    {
    if (aKc == BLKC_NONE) return -1;
    static const TInt KActToPhys[BLACT_COUNT] = {
        BP_UP, BP_DOWN, BP_LEFT, BP_RIGHT, BP_A, BP_B
    };
    // 1. Direct match against player's custom keymap
    for (TInt i = 0; i < BLACT_COUNT; ++i)
        if (iApp.prof.keyMap[i] == aKc) return KActToPhys[i];

    // 2. Nokia E72 QWERTY numeric-pad overlay fallback (e.g. T->2, G->5, U->*, J->#)
    TInt alias = QwertyAliasToDigit(aKc);
    if (alias != BLKC_NONE)
        {
        for (TInt i = 0; i < BLACT_COUNT; ++i)
            if (iApp.prof.keyMap[i] == alias) return KActToPhys[i];
        }

    // 3. Always allow D-pad arrows for 4-way movement if not explicitly bound above
    if (aKc == BLKC_UP)    return BP_UP;
    if (aKc == BLKC_DOWN)  return BP_DOWN;
    if (aKc == BLKC_LEFT)  return BP_LEFT;
    if (aKc == BLKC_RIGHT) return BP_RIGHT;
    return -1;
    }

void CBruceContainer::GameKey(TInt aPhys, TBool aDown)
    {
    if (!iFightOk || !iFightActive || aPhys < 0 || aPhys >= 12) return;
    if (aDown)
        {
        iPhysPendRel[aPhys] = 0;
        if (iCtrlHeld[aPhys]) return;
        iCtrlHeld[aPhys] = 1;
        iPhysTouched[aPhys] = 1;
        BF_PhysKey(&iBF, iCtrl, aPhys, 1, (TUint32)iSimMs);
        }
    else
        {
        if (!iCtrlHeld[aPhys]) return;
        iPulseTimer[aPhys] = 0;
        if (iPhysTouched[aPhys])
            {
            // Defer key-up until at least one 16 ms BF_Update step has seen this press (fixes dropped quick taps at 12-20 FPS!)
            iPhysPendRel[aPhys] = 1;
            return;
            }
        iCtrlHeld[aPhys] = 0;
        BF_PhysKey(&iBF, iCtrl, aPhys, 0, (TUint32)iSimMs);
        }
    }

void CBruceContainer::PulseGameKey(TInt aPhys)
    {
    if (aPhys < 0 || aPhys >= 12) return;
    GameKey(aPhys, ETrue);
    iPulseTimer[aPhys] = 90; // release automatically after 90 ms
    }

void CBruceContainer::ReleaseGameKeys()
    {
    for (TInt p = 0; p < 12; ++p)
        {
        iPulseTimer[p] = 0;
        iPhysTouched[p] = 0;
        iPhysPendRel[p] = 0;
        if (iCtrlHeld[p]) GameKey(p, EFalse);
        }
    }

static BLNavKey KeyCodeToNav(TInt aKc, TInt aSc, TBool aZeroIsBack, TBool aFiveIsOk = ETrue)
    {
    if (IsBackScan(aSc)) return BLKEY_BACK;
    TInt al = QwertyAliasToDigit(aKc);
    if (aKc == BLKC_UP || aKc == '2' || al == '2') return BLKEY_UP;
    if (aKc == BLKC_DOWN || aKc == '8' || al == '8') return BLKEY_DOWN;
    if (aKc == BLKC_LEFT || aKc == '4' || al == '4') return BLKEY_LEFT;
    if (aKc == BLKC_RIGHT || aKc == '6' || al == '6') return BLKEY_RIGHT;
    if (aKc == BLKC_OK || aKc == BLKC_LSK || aKc == BLKC_SPACE) return BLKEY_OK;
    if (aFiveIsOk && (aKc == '5' || al == '5')) return BLKEY_OK;
    if (aZeroIsBack && (aKc == '0' || al == '0')) return BLKEY_BACK;
    return BLKEY_NONE;
    }

TKeyResponse CBruceContainer::OfferKeyEventL(const TKeyEvent& aKeyEvent, TEventCode aType)
    {
    if (iState != ERun) return EKeyWasNotConsumed;
    const TInt sc = aKeyEvent.iScanCode;
    const TInt ch = (TInt)aKeyEvent.iCode;

    // Direct hardware side volume key fallback (alongside RemCon target in CBruceAppUi)
    if (sc == EStdKeyIncVolume || ch == EKeyIncVolume)
        {
        if (aType == EEventKeyDown || (aType == EEventKey && aKeyEvent.iRepeats > 0)) AdjustMasterVolume(+1);
        return EKeyWasConsumed;
        }
    if (sc == EStdKeyDecVolume || ch == EKeyDecVolume)
        {
        if (aType == EEventKeyDown || (aType == EEventKey && aKeyEvent.iRepeats > 0)) AdjustMasterVolume(-1);
        return EKeyWasConsumed;
        }

    // 0. Key capture mode in Settings -> Controls
    if (iApp.waitingKey)
        {
        if (aType == EEventKeyDown)
            {
            if (IsBackScan(sc)) { BLApp_OnKey(&iApp, BLKEY_BACK); return EKeyWasConsumed; }
            TInt kc = ScanToKeyCode(sc);
            if (kc == '*' || kc == '#') iLastStarHashScanMs = iAppMs;
            if (kc != BLKC_NONE) BLApp_OnRawKey(&iApp, kc);
            return EKeyWasConsumed;
            }
        if (aType == EEventKey && (ch == '*' || ch == '#') && (iAppMs - iLastStarHashScanMs > 40u))
            {
            BLApp_OnRawKey(&iApp, ch);
            return EKeyWasConsumed;
            }
        return EKeyWasConsumed;
        }

    // Handle EEventKey fallback for '*', '#', '/', and consume RSK/Back/Escape so Avkon never leaks EAknSoftkeyBack -> Exit()!
    // NOTE: Do NOT call EnterFightPause() here — EEventKeyDown already handles RSK; triggering here double-fires right after CloseDevMenu()!
    if (aType == EEventKey)
        {
        const TBool isBackKey = (IsBackScan(sc) || ch == EKeyDevice1 || ch == EKeyBackspace || ch == EKeyEscape);
        if (iApp.screen == BLSCR_FIGHTING && iFightActive && !iFightPaused)
            {
            if (ch == '/' && (iAppMs - iLastDevScanMs > 40u))
                {
                iLastDevScanMs = iAppMs;
                if (iDev) CloseDevMenu(); else OpenDevMenu();
                return EKeyWasConsumed;
                }
            if (!iDev && !iFreeLook && aKeyEvent.iRepeats == 0 && (ch == '*' || ch == '#') && (iAppMs - iLastStarHashScanMs > 120u))
                {
                TInt ph = MapKeyToFightPhys(ch);
                if (ph >= 0) { PulseGameKey(ph); return EKeyWasConsumed; }
                }
            }
        if (isBackKey) return EKeyWasConsumed;
        return EKeyWasNotConsumed;
        }

    if (aType != EEventKeyDown && aType != EEventKeyUp) return EKeyWasNotConsumed;
    const TBool down = (aType == EEventKeyDown);
    const TInt kc = ScanToKeyCode(sc);
    const TInt kca = QwertyAliasToDigit(kc);
    if (down && (kc == '*' || kc == '#' || kca == '*' || kca == '#')) iLastStarHashScanMs = iAppMs;

    // 1. Active 3D fighting state (Auto Bench / Attract Mode / Dev Menu / Free Look / Normal Combat)
    if (iApp.screen == BLSCR_FIGHTING && iFightActive && !iFightPaused)
        {
        if (iBenchState != 0)
            {
            if (down)
                {
                if (iBenchState == 2)
                    {
                    if (IsBackScan(sc) || kc == BLKC_OK || kc == BLKC_LSK || kc == BLKC_SPACE || kc == '5' || kca == '5')
                        StopAutoBench(EFalse);
                    }
                else if (IsBackScan(sc))
                    {
                    StopAutoBench(ETrue);
                    }
                }
            return EKeyWasConsumed;
            }
        if (iActiveReq.isAttract)
            {
            if (down)
                {
                BLFightResult dummy;
                Mem::FillZ(&dummy, sizeof(dummy));
                AbortFightMatch();
                BLApp_OnMatchFinished(&iApp, &dummy);
                }
            return EKeyWasConsumed;
            }
        if (iDev)
            {
            if (!down) return EKeyWasConsumed;
            if (IsDevHotkeyScan(sc)) { iLastDevScanMs = iAppMs; CloseDevMenu(); return EKeyWasConsumed; }
            if (IsBackScan(sc)) { CloseDevMenu(); return EKeyWasConsumed; }
            BLNavKey nk = KeyCodeToNav(kc, sc, EFalse);
            if (nk != BLKEY_NONE) DevKey(nk);
            return EKeyWasConsumed;
            }

        if (iFreeLook)
            {
            if (down && IsDevHotkeyScan(sc)) { iLastDevScanMs = iAppMs; OpenDevMenu(); return EKeyWasConsumed; }
            if (down && IsBackScan(sc)) { iFreeLook = EFalse; iFreeKeys = 0; iHaveLast = EFalse; return EKeyWasConsumed; }
            TInt al = QwertyAliasToDigit(kc);
            TInt bit = 0;
            if (kc == BLKC_LEFT || kc == '4' || al == '4') bit = 1;
            else if (kc == BLKC_RIGHT || kc == '6' || al == '6') bit = 2;
            else if (kc == BLKC_UP || kc == '2' || al == '2') bit = 64;
            else if (kc == BLKC_DOWN || kc == '8' || al == '8') bit = 128;
            else if (kc == '1' || al == '1') bit = 4;
            else if (kc == '7' || al == '7') bit = 8;
            else if (kc == '3' || al == '3') bit = 16;
            else if (kc == '9' || al == '9') bit = 32;
            else if (down && (kc == BLKC_OK || kc == BLKC_LSK || kc == '0' || al == '0'))
                {
                // Lock current custom camera angle & return immediately to live gameplay!
                iLockYaw   = iCamYaw;
                iLockPitch = iCamPitch;
                iLockDist  = iFreeDist;
                iLockZ     = iFreeZ;
                if (iCamLockMode == 0) iCamLockMode = 1; // default FOLLOW so fighters stay framed while playing!
                iFreeLook = EFalse;
                iFreeKeys = 0;
                iBgValid = EFalse;
                iStable = 0;
                iHaveLast = EFalse;
                return EKeyWasConsumed;
                }
            else if (down && (kc == '5' || al == '5'))
                {
                // Reset Free Look angle AND clear any Camera Lock back to default dynamic camera
                iCamLockMode = 0;
                iCamYaw = iCamAng; iCamPitch = 0; iFreeDist = 275; iFreeZ = 112 * 65536;
                iBgValid = EFalse; iStable = 0;
                }
            if (bit) { if (down) iFreeKeys |= bit; else iFreeKeys &= ~bit; }
            return EKeyWasConsumed;
            }

        // Normal combat: Pause (RSK/Escape/Backspace) & Dev Menu (Call/F1/'/')
        if (IsBackScan(sc))
            {
            if (down) EnterFightPause();
            return EKeyWasConsumed;
            }
        if (IsDevHotkeyScan(sc))
            {
            if (down) { iLastDevScanMs = iAppMs; OpenDevMenu(); }
            return EKeyWasConsumed;
            }
        TInt ph = MapKeyToFightPhys(kc);
        // Exact ConsumeSkipEvent: allow OK/LSK/5 or any attack button to skip active Intro/Outro cinematics
        if (down && iFightOk && iBF.mActive &&
            (iBF.mState == BM_INTRO1 || iBF.mState == BM_INTRO2 || iBF.mState == BM_VICT1 || iBF.mState == BM_VICT2 || iBF.mState == BM_IDLE) &&
            (kc == BLKC_OK || kc == BLKC_LSK || kc == '5' || ph >= BP_A))
            {
            iBF.mSkip = 1;
            if (iAudio) iAudio->StopFightSfx();
            return EKeyWasConsumed;
            }
        if (ph >= 0) { GameKey(ph, down); return EKeyWasConsumed; }
        return EKeyWasNotConsumed;
        }

    // 2. Menu / Splash / Pause / Story / Profile / Style Editor navigation (KeyDown only)
    if (!down) return EKeyWasConsumed;
    // In Pause menu, disable combat attack keys '0' (LP) and '5' (HP) as Back/OK so mashing attacks while pausing NEVER insta-resumes!
    TBool zeroBack = (iApp.screen != BLSCR_SETTINGS_CONTROLS && iApp.screen != BLSCR_PAUSE);
    TBool fiveOk   = (iApp.screen != BLSCR_PAUSE);
    BLNavKey nk = KeyCodeToNav(kc, sc, zeroBack, fiveOk);
    if (iApp.screen == BLSCR_PAUSE && iAppMs < iPauseGuardUntilMs && (nk == BLKEY_OK || nk == BLKEY_BACK))
        return EKeyWasConsumed;
    if (nk != BLKEY_NONE)
        {
        BLApp_OnKey(&iApp, nk);
        if (iQuitRequested) PerformQuitL();
        return EKeyWasConsumed;
        }
    return EKeyWasNotConsumed;
    }

// =====================================================================================
//  Animation, Camera, HUD, and Frame Loop
// =====================================================================================
void CBruceContainer::ApplyAnimChanges()
    {
    if (!iFightOk || !iAnimOk) return;
    for (TInt s = 0; s < 2; ++s)
        {
        if (iManual[s]) continue;
        const BFFighter& f = iBF.f[s];
        if (f.animSeq != iSeenSeq[s])
            {
            iSeenSeq[s] = f.animSeq;
            const BFSet* cs = BF_ActiveSet(&f);
            TInt ci = (cs && f.anim >= 0 && f.anim < cs->nAnim) ? cs->clip[f.anim] : -1;
            if (ci >= 0)
                {
                const TInt pci = f.prevClip;
                if (f.blend > 0 && pci >= 0 && pci != ci && pci != iClipIdx[s])
                    {
                    // Multi-transition 65ms E72 frame or grab set-switch: load the TRUE f.prevClip before SelectClip
                    // so BL4_PoseFromBlendClips never blends from a stale 2-transitions-ago clip (fixes broken-arm snap!)
                    TInt perr = KErrNone;
                    TUint8* pd = GetCachedClip(pci, perr);
                    if (pd)
                        {
                        const TUint8* pe = BL4_AnimDir(&iPack, pci);
                        iClipBuf[s] = pd;
                        iClipIdx[s] = pci;
                        BL4_ClipFromData(pe, pd, &iClip[s]);
                        BL4_AnimBind(&iModel[s], &iClip[s], &iBind[s]);
                        }
                    else
                        {
                        iClipBuf[s] = NULL;
                        iClipIdx[s] = -1;
                        }
                    }
                if (ci != iClipIdx[s] || !iClipBuf[s]) SelectClip(s, ci);
                else iPrevHave[s] = 0;
                if (f.blend <= 0 || pci < 0 || pci == ci) iPrevHave[s] = 0;
                }
            iFrame16[s] = f.fp16;
            }
        }
    }

void CBruceContainer::MakePose(TInt aSlot)
    {
    static TInt loc[BL4_MAXBONES][12];
    const BL4Model* m = &iModel[aSlot];
    if (iAnimOk && iClipBuf[aSlot] && m->nSkel > 0)
        {
        TInt fr = iFrame16[aSlot], last = (iClip[aSlot].nFrames - 1) << 16;
        if (fr > last) fr = last;
        if (fr < 0) fr = 0;
        if (!iManual[aSlot] && iPrevHave[aSlot] && iPrevBuf[aSlot])
            {
            const BFFighter& f = iBF.f[aSlot];
            const TUint32 refMs = (iBF.mActive && iBF.mState == BM_REPLAY) ? iBF.now : (TUint32)iSimMs;
            TInt el = (TInt)(((TInt64)((TInt)refMs - (TInt)f.animT0) * 30 * 65536) / 1000);
            if (f.blend > 0 && el >= 0 && el < f.blend * 65536)
                {
                TInt pf = f.prevFp16 + el, plast = (iPrevClip[aSlot].nFrames - 1) << 16;
                if (pf < 0) pf = 0;
                if (pf > plast) pf = plast;
                // Local-space quaternion NLerp + single FK pass: 0.0 cm limb distortion (fixes broken-arm blend glitch!) & faster!
                BL4_PoseFromBlendClips(m, &iPrevClip[aSlot], &iPrevBind[aSlot], pf, 0,
                                       &iClip[aSlot], &iBind[aSlot], fr, 0, el / f.blend, &iPose[aSlot]);
                return;
                }
            }
        BL4_PoseFromClip(m, &iClip[aSlot], &iBind[aSlot], fr, 0, &iPose[aSlot]);
        return;
        }
    for (TInt b = 0; b < m->nBones; ++b)
        for (TInt k = 0; k < 12; ++k) loc[b][k] = m->local[b][k];
    BL4_PoseFromLocal(m, &iPose[aSlot], (const TInt (*)[12])loc);
    }

TBool CBruceContainer::AnimCamera(TInt aEye[3], TInt aTgt[3], TInt& aFocal)
    {
    const TBool devPrevCam = (iDev && iBF.devPreview);
    if (!iFightOk || !iCams || !iCamMap || !iBF.mActive || (!devPrevCam && (iFreeLook || iCamLockMode != 0))) { BCamDrv_Reset(&iAcDrv); return EFalse; }
    iAcSet[0] = SetIndex(KFightChars[KListIdx[iCharIdx[0]]].set);
    iAcSet[1] = SetIndex(KFightChars[KListIdx[iCharIdx[1]]].set);
    TInt foc16 = 0;
    if (!BCamDrv_Update(&iAcDrv, iCams, iCamMap, &iBF, iAcSet, aEye, aTgt, &foc16)) return EFalse;
    // Preserve original Android 480x320 (3:2) horizontal framing on E72 320x240 (4:3): scale focal by 8/9!
    aFocal = ((foc16 >> 16) * 8 + 4) / 9;
    return ETrue;
    }

void CBruceContainer::UpdateCamera(TInt aDt)
    {
    TInt p0x = iBF.f[0].pos[0], p0y = iBF.f[0].pos[1];
    TInt p1x = iBF.f[1].pos[0], p1y = iBF.f[1].pos[1];

    // Original CBeatEmUpCamera::Restart + Update (0.2/0.8 smoothing, 112 cm height, min 275 cm dist, 300 ms XYZ hit shake)
    if (iBF.mActive && iBF.mState != iCsState &&
        (iBF.mState == BM_READY || iBF.mState == BM_REPLAY || (iBF.mState == BM_FIGHT && iCsState != BM_READY)))
        { iCs[0] = p0x; iCs[1] = p0y; iCs[2] = p1x; iCs[3] = p1y; }
    iCsState = iBF.mState;
    TInt ae[3], at[3], af = 0;
    const TBool devPrevCam = (iDev && iBF.devPreview);
    const TBool isAnimCam = (devPrevCam || (!iFreeLook && iCamLockMode == 0)) && AnimCamera(ae, at, af);
    if (iWasAnimCam && !isAnimCam)
        {
        // Snap tracking camera anchor straight to fighters when leaving grab/finisher/intro camera (prevents empty-arena swing!)
        iCs[0] = p0x; iCs[1] = p0y; iCs[2] = p1x; iCs[3] = p1y;
        iCsAcc = 0;
        }
    iWasAnimCam = isAnimCam;
    // Continuous frame-rate-independent exponential smoothing matching exact original 30 Hz 0.2/0.8 curve:
    // alpha(dt) = round((1 - 0.8^(dt / 33.3333)) * 65536). Eliminates 1-step/2-step micro-stutter at 14-20 FPS!
    static const TUint16 KCamAlphaQ16[101] = {
            0,   437,   872,  1303,  1732,  2157,  2580,  3000,  3417,  3832,
         4244,  4652,  5059,  5462,  5863,  6261,  6657,  7049,  7440,  7827,
         8212,  8595,  8975,  9352,  9727, 10099, 10469, 10837, 11202, 11564,
        11924, 12282, 12637, 12990, 13341, 13689, 14035, 14378, 14720, 15059,
        15396, 15730, 16062, 16393, 16720, 17046, 17370, 17691, 18010, 18327,
        18642, 18955, 19266, 19575, 19881, 20186, 20488, 20789, 21088, 21384,
        21679, 21971, 22262, 22551, 22837, 23122, 23405, 23686, 23966, 24243,
        24519, 24792, 25064, 25334, 25602, 25869, 26133, 26396, 26657, 26917,
        27174, 27430, 27685, 27937, 28188, 28437, 28685, 28931, 29175, 29417,
        29658, 29898, 30136, 30372, 30606, 30839, 31071, 31301, 31529, 31756,
        31982
    };
    TInt dtCam = aDt;
    if (dtCam < 0) dtCam = 0; else if (dtCam > 100) dtCam = 100;
    const TInt alpha = (TInt)KCamAlphaQ16[dtCam];
    if (alpha > 0)
        {
        TInt d0 = p0x - iCs[0], d1 = p0y - iCs[1], d2 = p1x - iCs[2], d3 = p1y - iCs[3];
        iCs[0] = (d0 > -4096 && d0 < 4096) ? p0x : (iCs[0] + (TInt)(((TInt64)d0 * alpha) >> 16));
        iCs[1] = (d1 > -4096 && d1 < 4096) ? p0y : (iCs[1] + (TInt)(((TInt64)d1 * alpha) >> 16));
        iCs[2] = (d2 > -4096 && d2 < 4096) ? p1x : (iCs[2] + (TInt)(((TInt64)d2 * alpha) >> 16));
        iCs[3] = (d3 > -4096 && d3 < 4096) ? p1y : (iCs[3] + (TInt)(((TInt64)d3 * alpha) >> 16));
        }
    TInt midx = (iCs[0] >> 1) + (iCs[2] >> 1), midy = (iCs[1] >> 1) + (iCs[3] >> 1);
    TInt sep = 0, ux = iLastUx, uy = iLastUy;
    {
        // Zero-64bit-div fast integer distance (Q5 cm: max +-1448 cm fits in u32 without overflow!)
        TInt dx = (iCs[2] - iCs[0]) >> 11, dy = (iCs[3] - iCs[1]) >> 11;
        TUint32 q32 = (TUint32)(dx * dx + dy * dy);
        TUint32 r = 0, bit = 1u << 30;
        while (bit > q32) bit >>= 2;
        while (bit) { if (q32 >= r + bit) { q32 -= r + bit; r = (r >> 1) + bit; } else r >>= 1; bit >>= 2; }
        sep = (TInt)(r >> 5);
        if (r >= 32u)
            {
            ux = ((dx << 12) / (TInt)r) << 4;
            uy = ((dy << 12) / (TInt)r) << 4;
            iLastUx = ux;
            iLastUy = uy;
            }
        iCamAng = BF_Atan2(uy, ux) << 16;
    }
    // Authentic CBeatEmUpCamera::Update (libdefault.so L217448-217451): smooth max(sep, 275.0 cm), zero instant laydown zoom-pop!
    TInt dist = sep < 275 ? 275 : sep;
    if (iBF.nHits != iHitSeen) { iHitSeen = iBF.nHits; iShakeT0 = iSimMs; }
    TInt shake = 0, shakeRem = 0;
    {
        const TInt rem = 300 - (iSimMs - iShakeT0);
        if (rem > 0 && rem <= 300)
            {
            shakeRem = rem;
            shake = (TInt)(((TInt64)rem * BL4_Sin((rem * 652 / 100) & 1023)) / 60);
            }
    }

    const TInt floorZMid = BL4_SceneFloorAt(&iScene, midx, midy);
    TInt eye[3], tgt[3];
    // Original Android 480x320 (3:2) 55 deg VFOV = 76.0 deg HFOV; on E72 320x240 (4:3), focal=205 preserves the exact 76.0 deg HFOV!
    TInt focal = 205;
    if (devPrevCam)
        {
        if (isAnimCam)
            {
            const TInt animFz = BL4_SceneFloorAt(&iScene, iAcDrv.dx, iAcDrv.dy);
            for (TInt i = 0; i < 3; ++i) { eye[i] = ae[i]; tgt[i] = at[i]; }
            eye[2] += animFz; tgt[2] += animFz;
            focal = af;
            }
        else
            {
            // Clean front-facing studio fallback when a previewed cross-character outro has no camera track
            const TInt pSlot = (iBF.mVisible[1] && !iBF.mVisible[0]) ? 1 : 0;
            const TInt px = iBF.f[pSlot].pos[0], py = iBF.f[pSlot].pos[1];
            const TInt pFz = BL4_SceneFloorAt(&iScene, px, py);
            const TInt sy = BL4_Sin(iBF.f[pSlot].yaw & 1023), cy = BL4_Cos(iBF.f[pSlot].yaw & 1023);
            // Fighter faces (sin(yaw), -cos(yaw)); place camera 210 cm directly in front of the fighter!
            tgt[0] = px; tgt[1] = py; tgt[2] = pFz + 95 * 65536;
            eye[0] = px + 210 * sy;
            eye[1] = py - 210 * cy;
            eye[2] = pFz + 108 * 65536;
            }
        }
    else if (iFreeLook)
        {
        if (iFreeKeys & 1)   iCamYaw -= aDt * 16777;
        if (iFreeKeys & 2)   iCamYaw += aDt * 16777;
        if (iFreeKeys & 64)  iCamPitch += aDt * 9830;
        if (iFreeKeys & 128) iCamPitch -= aDt * 9830;
        if (iCamPitch > 230 * 65536) iCamPitch = 230 * 65536;
        if (iCamPitch < -60 * 65536) iCamPitch = -60 * 65536;
        if (iFreeKeys & 4)  { iFreeDist -= aDt / 5; if (iFreeDist < 40) iFreeDist = 40; }
        if (iFreeKeys & 8)  { iFreeDist += aDt / 5; if (iFreeDist > 800) iFreeDist = 800; }
        if (iFreeKeys & 16) { iFreeZ += aDt * 6554; if (iFreeZ > 260 * 65536) iFreeZ = 260 * 65536; }
        if (iFreeKeys & 32) { iFreeZ -= aDt * 6554; if (iFreeZ < 10 * 65536) iFreeZ = 10 * 65536; }
        TInt ay = (iCamYaw >> 16) & 1023;
        TInt ap = (iCamPitch >> 16) & 1023;
        TInt cp = BL4_Cos(ap), sp = BL4_Sin(ap);
        TInt cy = BL4_Cos(ay), sy = BL4_Sin(ay);
        TInt horiz = (TInt)(((TInt64)iFreeDist * cp) >> 16);
        tgt[0] = midx; tgt[1] = midy; tgt[2] = floorZMid + iFreeZ;
        eye[0] = midx + horiz * sy;
        eye[1] = midy - horiz * cy;
        eye[2] = floorZMid + iFreeZ + iFreeDist * sp;
        for (TInt i = 0; i < 3; ++i) { iLockEye[i] = eye[i]; iLockTgt[i] = tgt[i]; }
        }
    else if (iCamLockMode == 1)
        {
        // Locked custom camera (FOLLOW): keeps player's exact chosen yaw/pitch/zoom/height centered on fighters during live gameplay!
        TInt ay = (iLockYaw >> 16) & 1023;
        TInt ap = (iLockPitch >> 16) & 1023;
        TInt cp = BL4_Cos(ap), sp = BL4_Sin(ap);
        TInt cy = BL4_Cos(ay), sy = BL4_Sin(ay);
        TInt horiz = (TInt)(((TInt64)iLockDist * cp) >> 16);
        tgt[0] = midx; tgt[1] = midy; tgt[2] = floorZMid + iLockZ;
        eye[0] = midx + horiz * sy;
        eye[1] = midy - horiz * cy;
        eye[2] = floorZMid + iLockZ + iLockDist * sp;
        for (TInt i = 0; i < 3; ++i) { iLockEye[i] = eye[i]; iLockTgt[i] = tgt[i]; }
        }
    else if (iCamLockMode == 2)
        {
        // Locked custom camera (FIXED): frozen world eye & target from chosen Free Look angle!
        for (TInt i = 0; i < 3; ++i) { eye[i] = iLockEye[i]; tgt[i] = iLockTgt[i]; }
        }
    else
        {
        const TInt zc = floorZMid + 112 * 65536;
        tgt[0] = midx; tgt[1] = midy; tgt[2] = zc;
        eye[0] = midx + dist * uy;
        eye[1] = midy - dist * ux;
        eye[2] = zc;
        if (iBF.mActive && iBF.mState == BM_REPLAY)
            {
            // Exact CBeatEmUpCamera::Update (L217535): elevated +100 cm camera in BM_REPLAY
            eye[2] += 100 * 65536;
            }
        if (shake && !(iBF.mActive && iBF.mState == BM_REPLAY))
            {
            // Exact CBeatEmUpCamera::Update (L217484-217537): shake applies along fighter axis X/Y AND vertical Z (suppressed in BM_REPLAY)!
            const TInt sx = (TInt)(((TInt64)shake * ux) >> 16), sy = (TInt)(((TInt64)shake * uy) >> 16);
            eye[0] += sx; eye[1] += sy; eye[2] += shake;
            tgt[0] += sx; tgt[1] += sy; tgt[2] += shake;
            }
        if (isAnimCam)
            {
            const TInt animFz = BL4_SceneFloorAt(&iScene, iAcDrv.dx, iAcDrv.dy);
            for (TInt i = 0; i < 3; ++i) { eye[i] = ae[i]; tgt[i] = at[i]; }
            eye[2] += animFz; tgt[2] += animFz;
            focal = af;
            }
        for (TInt i = 0; i < 3; ++i) { iLockEye[i] = eye[i]; iLockTgt[i] = tgt[i]; }
        }
    // Preserve exact 76.0 deg HFOV on portrait 240x320 so far-apart fighters NEVER clip off left/right edges!
    if (iRenderW != 320)
        {
        focal = (focal * iRenderW + 160) / 320;
        if (focal < 80) focal = 80;
        }
    if (shakeRem > 0 && !iFreeLook && iCamLockMode == 0 && !isAnimCam && !(iBF.mActive && iBF.mState == BM_REPLAY))
        {
        // Exact CBeatEmUpCamera::Update (L217498-217532): subtle hit-impact roll (~0.01 rad * sin(rem)) around view axis!
        const TInt roll16 = BL4_Sin((shakeRem * 163) & 1023) / 100;
        const TInt up[3] = { (TInt)(((TInt64)ux * roll16) >> 16), (TInt)(((TInt64)uy * roll16) >> 16), 65536 };
        BL4_CamLookAtUp(&iCtx.cam, eye, tgt, up, focal);
        }
    else
        {
        BL4_CamLookAt(&iCtx.cam, eye, tgt, focal);
        }
    iCtx.cam.cx = (iRenderW >> 1) << 16;
    iCtx.cam.cy = (iRenderH >> 1) << 16;
    }

static TInt DiffMs(const TTime& aA, const TTime& aB) { return I64LOW(aA.MicroSecondsFrom(aB).Int64()) / 1000; }

void CBruceContainer::Render3dFightScene(TInt aDt, TBool aReplayMode)
    {
    MakePose(0);
    MakePose(1);

    s32 floorAt[2], tzPlace[2];
    TInt clampOn[2];
    for (TInt s = 0; s < 2; ++s)
        {
        floorAt[s] = BL4_SceneFloorAt(&iScene, iBF.f[s].pos[0], iBF.f[s].pos[1]);
        tzPlace[s] = BL4_ComputeFloorLift(&iModel[s], &iPose[s], floorAt[s]);
        TInt pb = (iModel[s].pelvisBone >= 0 && iModel[s].pelvisBone < iModel[s].nBones) ? (TInt)iModel[s].pelvisBone : 0;
        clampOn[s] = (iModel[s].nBones > 0 && iPose[s].W[pb][11] < (72 << 16)) ? 1 : 0;
        }

    // Authentic CConstrainedParticleSystem hair/sash/beard physics (Shen Lo, Chief V2, The Master)
    if (iCpsEnabled)
        {
        const TBool devCpsLive = (iDev && iDevPreviewLive && iBF.devPreview && !iSimPause);
        const TInt stepDt = aReplayMode ? (aDt >> 1) : ((iSimPause || (iDev && !devCpsLive)) ? 0 : (aDt > 65 ? 65 : aDt));
        for (TInt s = 0; s < 2; ++s)
            {
            if (iCps[s].active)
                {
                TInt pl[12];
                BL4_MatYaw(pl, iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tzPlace[s]);
                const float floorZf = (float)floorAt[s] * (1.0f / 65536.0f);
                BL4_CPS_Step(&iCps[s], &iModel[s], &iPose[s], pl, stepDt, floorZf);
                }
            }
        }

    UpdateCamera(aDt);

    const TBool wantProf = (iBenchState == 1) || (iShowInfo && ((iInfoProfFrame & 3u) == 0u));
    TTime t0; if (wantProf) t0.UniversalTime();
    const BLArenaDef& ar = KArenas[(iArena >= 0 && iArena < (TInt)BL_NUM_ARENAS) ? iArena : 0];
    for (TInt i = 0; i < 3; ++i) { iCtx.light.dir[i] = ar.lightDir[i]; iCtx.light.col[i] = ar.lightCol[i]; }
    iCtx.st.tris = iCtx.st.trisDrawn = iCtx.st.pixels = iCtx.st.spans = 0;

    // Static arena cache with sub-pixel deadzone (0.125 cm on L4-L6, 0.25 cm on L1-L3)
    const TInt eyeSh = (iGfxLevel <= 3) ? 14 : 13;
    const TInt rotSh = (iGfxLevel <= 3) ? 6 : 5;
    TInt key[14];
    TInt kn = 0;
    for (TInt i = 0; i < 3; ++i) key[kn++] = iCtx.cam.eye[i] >> eyeSh;
    for (TInt i = 0; i < 9; ++i) key[kn++] = iCtx.cam.rot[i] >> rotSh;
    key[kn++] = (iArena << 4) | (iGfxLevel & 15);
    TBool same = ETrue;
    for (TInt i = 0; i < kn; ++i) if (key[i] != iLastKey[i]) same = EFalse;
    for (TInt i = 0; i < kn; ++i) iLastKey[i] = key[i];
    iStable = same ? iStable + 1 : 0;

    const TInt npix = 320 * 240;
    // v0.49.0: Use fast native 16-bit RGB565 even during post-match BM_REPLAY (L1..L6) -> 2x faster post-fight stats/replay!
    const TBool use16 = (iGfxLevel <= 6);
    iCtx.fb16 = use16 ? (u16*)iFb : 0;
    iFrameIs16 = use16;
    const TInt fbBytes = npix * (use16 ? 2 : 4);
    const TInt clearCol = 1; // Always clear color buffer (0.3ms in RGB565, prevents stale pixels in Harbour skybox-horizon gap!)
    iScene.frame256 = iSceneAnim ? (TInt)(((TInt64)iSceneMs * 30 * 256 / 1000) & 0x7FFFFFFF) : 0;
    const TBool splitAnim = iHasAnim && iSceneAnim;

    if (iBgFb && iBgZb && iStable >= 1)
        {
        // Static camera: hit BG cache (~0.5ms in RGB565!) or populate clean scene-only cache once
        iLastBgHit = iBgValid;
        if (iBgValid)
            {
            BL4_BeginFrame(&iCtx);
            Mem::Copy(iFb, iBgFb, fbBytes);
            Mem::Copy(iZb, iBgZb, npix * 2);
            }
        else
            {
            BL4_ClearScene(&iCtx, 0, clearCol);
            BL4_DrawSceneMode(&iCtx, &iScene, splitAnim ? 1 : 0);
            if (iCtx.sceneScale > 0) BL4_ExpandScene(&iCtx);
            Mem::Copy(iBgFb, iFb, fbBytes);
            Mem::Copy(iBgZb, iZb, npix * 2);
            iBgValid = ETrue;
            }
        if (splitAnim)
            {
            TInt savedSc = iCtx.sceneScale;
            iCtx.sceneScale = 0;
            BL4_DrawSceneMode(&iCtx, &iScene, 2);
            iCtx.sceneScale = savedSc;
            }

        TTime t1;
        if (wantProf)
            {
            t1.UniversalTime();
            iTSceneUs = DiffUs(t1, t0);
            iTScene = iTSceneUs / 1000;
            }

        if (iShadows)
            {
            BL4_ShadowBegin(&iCtx);
            for (TInt s = 0; s < 2; ++s)
                {
                if (iBF.mActive && !iBF.mVisible[s]) continue;
                TInt pl[12];
                BL4_MatYaw(pl, iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tzPlace[s]);
                BL4_DrawShadow(&iCtx, &iModel[s], &iPose[s], pl, floorAt[s]);
                }
            }
        for (TInt s = 0; s < 2; ++s)
            {
            if (iBF.mActive && !iBF.mVisible[s]) continue;
            iCtx.floorClampOn = clampOn[s];
            iCtx.floorClampZ = floorAt[s] + 36045;
            TInt pl[12];
            BL4_MatYaw(pl, iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tzPlace[s]);
            TInt amb[3];
            BL4_StageAmbient(ar.amb, iBF.f[s].pos[0], iBF.f[s].pos[1], amb);
            for (TInt i = 0; i < 3; ++i) iCtx.light.amb[i] = amb[i];
            BL4_DrawModel(&iCtx, &iModel[s], &iPose[s], pl);
            }
        iCtx.floorClampOn = 0;
        if (wantProf)
            {
            TTime t2; t2.UniversalTime();
            iTCharsUs = DiffUs(t2, t1);
            iTChars = iTCharsUs / 1000;
            }
        }
    else if (iCtx.sceneScale > 0)
        {
        // Moving camera, Fast Half-Res Scene (160x240 or 160x120) + FULL 320x240 RAZOR-SHARP FIGHTERS!
        iLastBgHit = EFalse;
        iBgValid = EFalse;
        BL4_ClearScene(&iCtx, 0, clearCol);
        BL4_DrawScenePass(&iCtx, &iScene, 0, 3); // opaque + sky into half-res sub-buffer (2x-4x faster!)
        BL4_ExpandScene(&iCtx);                  // in-place backwards expand fb+zb -> full 320x240!
        TTime ts1; if (wantProf) ts1.UniversalTime();
        TInt pl[2][12];
        TInt amb[2][3];
        TBool vis[2];
        for (TInt s = 0; s < 2; ++s)
            {
            vis[s] = !(iBF.mActive && !iBF.mVisible[s]);
            if (!vis[s]) continue;
            BL4_MatYaw(pl[s], iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tzPlace[s]);
            BL4_StageAmbient(ar.amb, iBF.f[s].pos[0], iBF.f[s].pos[1], amb[s]);
            }
        if (iShadows)
            {
            BL4_ShadowBegin(&iCtx);
            for (TInt s = 0; s < 2; ++s)
                if (vis[s]) BL4_DrawShadow(&iCtx, &iModel[s], &iPose[s], pl[s], floorAt[s]);
            }
        for (TInt s = 0; s < 2; ++s)
            {
            if (!vis[s]) continue;
            iCtx.floorClampOn = clampOn[s];
            iCtx.floorClampZ = floorAt[s] + 36045;
            for (TInt i = 0; i < 3; ++i) iCtx.light.amb[i] = amb[s][i];
            BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 0);
            }
        iCtx.floorClampOn = 0;
        TTime tc1; if (wantProf) tc1.UniversalTime();
        // Draw alpha scene objects (passMask=4) at full 320x240 so foreground transparencies sort cleanly
        TInt savedSc = iCtx.sceneScale;
        iCtx.sceneScale = 0;
        BL4_DrawScenePass(&iCtx, &iScene, 0, 4);
        iCtx.sceneScale = savedSc;
        TTime ts2; if (wantProf) ts2.UniversalTime();
        for (TInt s = 0; s < 2; ++s)
            {
            if (!vis[s]) continue;
            iCtx.floorClampOn = clampOn[s];
            iCtx.floorClampZ = floorAt[s] + 36045;
            for (TInt i = 0; i < 3; ++i) iCtx.light.amb[i] = amb[s][i];
            BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 1);
            }
        iCtx.floorClampOn = 0;
        if (wantProf)
            {
            TTime tc2; tc2.UniversalTime();
            iTSceneUs = DiffUs(ts1, t0) + DiffUs(ts2, tc1);
            iTCharsUs = DiffUs(tc1, ts1) + DiffUs(tc2, ts2);
            iTScene = iTSceneUs / 1000;
            iTChars = iTCharsUs / 1000;
            }
        }
    else
        {
        // Moving camera, Full 320x240 Front-to-Back Early-Z + Closeup 8x8 Hi-Z!
        iLastBgHit = EFalse;
        iBgValid = EFalse;
        BL4_ClearScene(&iCtx, 0, clearCol);
        TInt pl[2][12];
        TInt amb[2][3];
        TBool vis[2];
        for (TInt s = 0; s < 2; ++s)
            {
            vis[s] = !(iBF.mActive && !iBF.mVisible[s]);
            if (!vis[s]) continue;
            iCtx.floorClampOn = clampOn[s];
            iCtx.floorClampZ = floorAt[s] + 36045;
            BL4_MatYaw(pl[s], iBF.f[s].yaw, iBF.f[s].pos[0], iBF.f[s].pos[1], tzPlace[s]);
            BL4_StageAmbient(ar.amb, iBF.f[s].pos[0], iBF.f[s].pos[1], amb[s]);
            for (TInt i = 0; i < 3; ++i) iCtx.light.amb[i] = amb[s][i];
            BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 0);
            }
        iCtx.floorClampOn = 0;
        TTime tc1; if (wantProf) tc1.UniversalTime();
        BL4_UpdateHiZ(&iCtx);
        BL4_DrawScenePass(&iCtx, &iScene, 0, 3); // opaque + sky (front-to-back minCamZ early-Z!)
        TTime ts1; if (wantProf) ts1.UniversalTime();
        if (iShadows)
            {
            BL4_ShadowBegin(&iCtx);
            for (TInt s = 0; s < 2; ++s)
                if (vis[s]) BL4_DrawShadow(&iCtx, &iModel[s], &iPose[s], pl[s], floorAt[s]);
            }
        TTime tc2; if (wantProf) tc2.UniversalTime();
        BL4_DrawScenePass(&iCtx, &iScene, 0, 4); // alpha scene
        TTime ts2; if (wantProf) ts2.UniversalTime();
        for (TInt s = 0; s < 2; ++s)
            {
            if (!vis[s]) continue;
            iCtx.floorClampOn = clampOn[s];
            iCtx.floorClampZ = floorAt[s] + 36045;
            for (TInt i = 0; i < 3; ++i) iCtx.light.amb[i] = amb[s][i];
            BL4_DrawModelPass(&iCtx, &iModel[s], &iPose[s], pl[s], 1);
            }
        iCtx.floorClampOn = 0;
        if (wantProf)
            {
            TTime tc3; tc3.UniversalTime();
            iTSceneUs = DiffUs(ts1, tc1) + DiffUs(ts2, tc2);
            iTCharsUs = DiffUs(tc1, t0) + DiffUs(tc2, ts1) + DiffUs(tc3, ts2);
            iTScene = iTSceneUs / 1000;
            iTChars = iTCharsUs / 1000;
            }
        }
    }

void CBruceContainer::PerformQuitL()
    {
    if (iExiting) return;
    iExiting = ETrue;
    iQuitRequested = EFalse;
    StopLoop();
    if (iAudio) { iAudio->StopAll(); iAudio->SetPaused(ETrue); }
    if (iScreen) { delete iScreen; iScreen = NULL; }
    // CRITICAL Symbian OS rule: CEikAppUi::Exit() terminates via CBaActiveScheduler::Exit() -> User::Leave(KLeaveExit) (-1003).
    // NEVER wrap HandleCommandL(EEikCmdExit) inside TRAPD — let KLeaveExit unwind cleanly to CBaActiveScheduler!
    iEikonEnv->EikAppUi()->HandleCommandL(EEikCmdExit);
    }

TInt CBruceContainer::TickCb(TAny* aPtr)
    {
    CBruceContainer* c = static_cast<CBruceContainer*>(aPtr);
    if (c->iExiting || c->iPaused) return EFalse;
    c->TickL();
    return (c->iExiting || c->iPaused) ? EFalse : ETrue;
    }

void CBruceContainer::TickL()
    {
    if (iExiting || iPaused) return;
    if (iQuitRequested)
        {
        PerformQuitL();
        return;
        }
    if (iState == ELoading)
        {
        TInt r = LoadGuiResources();
        if (r == KErrNone) iState = ERun;
        else { iState = EError; iErr = r; DrawNow(); iEikonEnv->WsSession().Flush(); }
        iHaveLast = EFalse;
        return;
        }
    if (iState != ERun) { User::After(100000); return; }
    if (iAudio) iAudio->Pump();

    // Deferred fight launch requested by BLApp
    if (iHasPendingReq)
        {
        BLMatchReq req = iPendingReq;
        iHasPendingReq = EFalse;
        StartFightMatch(req);
        return;
        }

    TTime now;
    now.UniversalTime();
    TInt dt = iHaveLast ? DiffMs(now, iLastT) : 33;
    iLastT = now;
    iHaveLast = ETrue;
    const TInt gameDt = (dt < 1 ? 0 : (dt > 65 ? 65 : dt)); // exact CBeatEmUpMatch::Update 65 ms clamp
    if (dt < 1) dt = 1;
    if (dt > 200) dt = 33;
    iAppMs += (TUint32)dt;
    if (iAppMs - iLastInactMs >= 2000u)
        {
        iLastInactMs = iAppMs;
        User::ResetInactivityTime();
        }

    // =========================================================================
    //  MODE A: Active 3D Fight (BLSCR_FIGHTING)
    // =========================================================================
    TInt benchFrameOhUs = 0;
    TBool benchMeasThisFrame = EFalse;
    if (iApp.screen == BLSCR_FIGHTING && iFightActive && !iFightPaused)
        {
        // Hands-free AUTO BENCH step scheduler
        if (iBenchState == 1)
            {
            if (iBenchStep == 0)
                {
                if (iBenchSub == 0)
                    {
                    // Render 1 frame with banner first so screen shows progress before synchronous microbench
                    iBenchSub = 1;
                    }
                else
                    {
                    RunBenchMicro();
                    iBenchStep = 1;
                    iBenchSub = 0;
                    iHaveLast = EFalse;
                    return;
                    }
                }
            else if (iBenchSub == 0)
                {
                BeginBenchStep(iBenchStep);
                return;
                }
            else
                {
                TTime btNow; btNow.UniversalTime();
                TInt phaseMs = DiffUs(btNow, iBenchPhaseT0) / 1000;
                if (iBenchSub == 1 && phaseMs >= 500)
                    {
                    iBenchSub = 2;
                    iBenchPhaseT0 = btNow;
                    iBenchUsTot = iBenchUsScene = iBenchUsChars = iBenchUsHud = iBenchUsPres = 0u;
                    iBenchTris = iBenchKpix = iBenchSpans = 0u;
                    iBenchBgHits = 0;
                    iBenchFrames = 0;
                    }
                if (iBenchSub == 2) benchMeasThisFrame = ETrue;
                }
            }

        // Process Dev Menu pending live reloads (arena / characters / manual clip browser)
        if (iPendingArena >= 0)
            {
            TInt arIdx = iPendingArena;
            iPendingArena = -1;
            if (LoadArena(arIdx) == KErrNone && iAudio) iAudio->PlayMusic(KArenas[iArena].music);
            iHaveLast = EFalse;
            }
        TBool charSwapped = EFalse;
        TInt swappedSlot = -1;
        for (TInt s = 0; s < 2; ++s)
            {
            if (iPendingChar[s] >= 0)
                {
                TInt cIdx = iPendingChar[s];
                iPendingChar[s] = -1;
                if (LoadFighter(s, cIdx) == KErrNone) { charSwapped = ETrue; swappedSlot = s; }
                }
            }
        if (charSwapped)
            {
            iDevPreviewLive = EFalse;
            SetupFighters();
            // Focus camera directly on the newly changed fighter (P2 when P2 CHAR changes, P1 when P1 CHAR changes!) behind transparent Dev Menu
            if (iDev && swappedSlot >= 0) StartDevPreview(swappedSlot, 0, ETrue);
            iHaveLast = EFalse;
            }
        for (TInt s = 0; s < 2; ++s)
            {
            if (iPendingClip[s] != 0)
                {
                TInt dir = iPendingClip[s];
                iPendingClip[s] = 0;
                SelectClip(s, (iClipIdx[s] < 0 ? 0 : iClipIdx[s]) + dir);
                }
            }

        // Auto-release pulsed EEventKey ('*'/'#') inputs
        for (TInt p = 0; p < 9; ++p)
            {
            if (iPulseTimer[p] > 0)
                {
                iPulseTimer[p] -= dt;
                if (iPulseTimer[p] <= 0) GameKey(p, EFalse);
                }
            }

        if (iDev && iBenchState == 0 && !iSimPause)
            {
            if (iSceneAnim) iSceneMs += gameDt;
            if (iDevPreviewLive && iBF.devPreview)
                {
                iSimMs += gameDt;
                BF_Update(&iBF, (TUint32)iSimMs);
                ApplyAnimChanges();
                for (TInt sl = 0; sl < 2; ++sl)
                    if (iClipBuf[sl] && !iManual[sl]) iFrame16[sl] = iBF.f[sl].fp16;
                }
            }

        if (!iSimPause && !iDev && iBenchState != 2)
            {
            if (iSceneAnim) iSceneMs += gameDt;
            iSimMs += gameDt;

            TBool hasPendRel = EFalse;
            for (TInt p = 0; p < 12; ++p) if (iPhysPendRel[p]) { hasPendRel = ETrue; break; }
            if (hasPendRel)
                {
                TUint32 t1 = iBF.lastNow + 16u;
                if (t1 > (TUint32)iSimMs) t1 = (TUint32)iSimMs;
                BF_Update(&iBF, t1);
                for (TInt p = 0; p < 12; ++p)
                    {
                    if (iPhysPendRel[p])
                        {
                        iPhysPendRel[p] = 0;
                        iPhysTouched[p] = 0;
                        if (iCtrlHeld[p])
                            {
                            iCtrlHeld[p] = 0;
                            BF_PhysKey(&iBF, iCtrl, p, 0, t1);
                            }
                        }
                    }
                }
            BF_Update(&iBF, (TUint32)iSimMs);
            for (TInt p = 0; p < 12; ++p) iPhysTouched[p] = 0;
            // Cut lingering scream/shout immediately if a fighter is KO'd or interrupted by a hit
            // (preserves frame-0 hurt grunts since SoundCb updates iVoicePlaySeq[s] to the new hurt animSeq!)
            if (iAudio && iFightOk)
                {
                for (TInt s = 0; s < 2; ++s)
                    {
                    const TBool dead = (iBF.f[s].health <= 0);
                    if (dead && !iKoVoiceCut[s]) { iAudio->StopFighterVoice(s); iKoVoiceCut[s] = ETrue; }
                    else if (!dead) iKoVoiceCut[s] = EFalse;
                    if (iBF.f[s].hitFlag && iVoicePlaySeq[s] != iBF.f[s].animSeq)
                        iAudio->StopFighterVoice(s);
                    }
                }
            ApplyAnimChanges();
            HudUpdate(gameDt);
            if (iTrainLesson >= 1)
                {
                UpdateTrainingLesson(gameDt);
                if (!iFightActive) return;
                }

            for (TInt q = 0; q < iBF.nTxt; ++q)
                {
                if (iNTxt >= 6)
                    {
                    for (TInt k = 1; k < 6; ++k) { iTxtId[k - 1] = iTxtId[k]; iTxtT[k - 1] = iTxtT[k]; iTxtSnd[k - 1] = iTxtSnd[k]; }
                    iNTxt = 5;
                    }
                iTxtId[iNTxt] = iBF.txt[q];
                iTxtT[iNTxt] = (TInt)iBF.txtT[q];
                iTxtSnd[iNTxt] = 0;
                ++iNTxt;
                }
            iBF.nTxt = 0;
            UpdateTexts();

            if (BF_MatchRoundOver(&iBF))
                {
                TInt winner = BF_MatchWinner(&iBF);
                if (winner < 0)
                    {
                    if (iAudio) iAudio->StopFightSfx();
                    iKoVoiceCut[0] = iKoVoiceCut[1] = EFalse;
                    BF_MatchNextRound(&iBF, (TUint32)iSimMs);
                    HudReset(100);
                    BL4_CPS_Reset(&iCps[0]);
                    BL4_CPS_Reset(&iCps[1]);
                    }
                else
                    {
                    BLFightResult res;
                    res.playerWon       = (winner == 0) ? 1 : 0;
                    res.healthRemaining = iBF.f[0].health;
                    res.counters        = iBF.f[0].statCounters;
                    res.specialMoves    = iBF.f[0].statSpecials;
                    res.endingMoves     = iBF.f[0].statEndMoves;
                    res.grabs           = iBF.f[0].statGrabs;
                    res.perfects        = iBF.mPerfects[0];
                    res.greats          = iBF.mGreats[0];
                    res.draws           = iBF.mDraws;
                    res.attacks         = iBF.f[0].statAttacks;
                    res.blocks          = iBF.f[0].statBlocks;
                    res.stuns           = iBF.f[0].statStuns;
                    res.matchMillis     = iSimMs - iMatchStartMs;
                    // In Story Time Attack, running out of cumulative time_limit counts as loss
                    if (iActiveReq.timeAttackLimitSec > 0 &&
                        (iActiveReq.timeAttackElapsedMs + res.matchMillis) >= iActiveReq.timeAttackLimitSec * 1000 &&
                        iBF.f[1].health > 0)
                        {
                        res.playerWon = 0;
                        }
                    if (iActiveReq.isAttract || iActiveReq.isTraining)
                        {
                        AbortFightMatch();
                        BLApp_Update(&iApp, iAppMs);
                        BLApp_OnMatchFinished(&iApp, &res);
                        }
                    else
                        {
                        ReleaseGameKeys();
                        iFightActive = EFalse;
                        iFightPaused = EFalse;
                        iDev = EFalse;
                        iFreeLook = EFalse;
                        iFreeKeys = 0;
                        iSimPause = EFalse;
                        iTrainLesson = 0;
                        BLApp_Update(&iApp, iAppMs);
                        BLApp_OnMatchFinished(&iApp, &res);
                        if (BLApp_WantsReplayBg(&iApp) && iFightOk && iModelData[0] && iModelData[1] &&
                            (iBF.f[0].nRep > 0 || iBF.f[1].nRep > 0))
                            {
                            // Exact CBeatEmUpGame::SetState(6): live 0.5x slow-motion 3D fight replay behind stats/results
                            if (iAudio) iAudio->StopFightSfx();
                            BF_StartReplay(&iBF, (TUint32)iSimMs);
                            BCamDrv_Reset(&iAcDrv);
                            ApplyAnimChanges();
                            BL4_CPS_Reset(&iCps[0]);
                            BL4_CPS_Reset(&iCps[1]);
                            iReplayBgActive = ETrue;
                            }
                        else
                            {
                            AbortFightMatch();
                            }
                        }
                    return;
                    }
                }

            for (TInt sl = 0; sl < 2; ++sl)
                {
                if (!iClipBuf[sl]) continue;
                if (iManual[sl])
                    {
                    TInt last = (iClip[sl].nFrames > 1) ? ((iClip[sl].nFrames - 1) << 16) : 0;
                    iFrame16[sl] += (TInt)(((TInt64)gameDt * 30 * 65536) / 1000);
                    if (last > 0 && iFrame16[sl] > last) iFrame16[sl] %= last;
                    }
                else
                    {
                    iFrame16[sl] = iBF.f[sl].fp16;
                    }
                }
            }

        iInfoProfFrame++;
        Render3dFightScene(gameDt, EFalse);
        iBF.f[0].hitFlag = 0;
        iBF.f[1].hitFlag = 0;

        if (iFrameIs16) DrawHud16((TUint16*)iFb);
        else DrawHud(iFb);
        if (iTrainLesson >= 1 && !iDev && !iFreeLook) DrawTrainingBanner();
        else if (!iDev && !iFreeLook) DrawModeHudText();
        if (iBenchState == 1 || (iShowInfo && ((iInfoProfFrame & 3u) == 0u)))
            {
            TTime th1; th1.UniversalTime();
            // iTOther = total non-3D-render overhead (Sim + Pose + CPS + Cam + HUD) in ms
            TInt totBeforeInfoUs = DiffUs(th1, now);
            TInt ohUs = totBeforeInfoUs - iTSceneUs - iTCharsUs;
            benchFrameOhUs = (ohUs >= 0) ? ohUs : 0;
            iTOther = benchFrameOhUs / 1000;
            }
        if (iShowInfo && iBenchState == 0) DrawInfoOverlay();
        if (iFreeLook && !iDev && iBenchState == 0) DrawFreeLookHint();
        if (iDev) DrawDevMenu();
        if (iBenchState != 0) DrawBenchOverlay();

        // Update FPS counter once per second
        iFpsFrames++;
        if (iAppMs - iFpsT0 >= 1000u)
            {
            iFps = iFpsFrames;
            iFpsFrames = 0;
            iFpsT0 = iAppMs;
            }
        }
    else
        {
        // =========================================================================
        //  MODE B: Authentic GUI / Menus / Story / Style 3D Bruce / Post-Fight Replay
        // =========================================================================
        iFrameIs16 = EFalse;
        iCtx.fb16 = 0;
        BLApp_Update(&iApp, iAppMs);
        if (iHasPendingReq) return;

        iApp.hasLive3dBg = 0;
        char styleAnim[40];
        const TBool wantStyle3d = BLApp_GetStylePreviewAnim(&iApp, styleAnim, (int)sizeof(styleAnim)) != 0;
        const TBool wantReplay  = iReplayBgActive && (BLApp_WantsReplayBg(&iApp) != 0);

        if (iReplayBgActive && !wantReplay) AbortFightMatch();
        if (iStyle3dActive && !wantStyle3d) UnloadStyle3d();
        // Guarantee full 8 MB GUI texture cache & zero lingering 3D RAM on menus / VS Loading Screen
        if (!iFightPaused && !wantReplay && !wantStyle3d &&
            (iFightActive || iReplayBgActive || iSceneData || iModelData[0] || iModelData[1] ||
             iGuiTex.maxCacheBytes < 6u * 1024u * 1024u))
            {
            AbortFightMatch();
            }

        if (wantReplay && iFightOk && iModelData[0] && iModelData[1])
            {
            iSimMs += gameDt;
            if (iSceneAnim) iSceneMs += (gameDt >> 1);
            BF_UpdateReplay(&iBF, (TUint32)iSimMs);
            ApplyAnimChanges();
            for (TInt sl = 0; sl < 2; ++sl) if (iClipBuf[sl]) iFrame16[sl] = iBF.f[sl].fp16;
            Render3dFightScene(gameDt, ETrue);
            if (iFrameIs16) Expand16To32();
            iApp.hasLive3dBg = 1;
            BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
            }
        else if (wantStyle3d && EnsureStyle3dLoaded() == KErrNone)
            {
            BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
            RenderStyle3d(styleAnim, gameDt);
            iApp.hasLive3dBg = 1;
            }
        else
            {
            BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
            if (iFightPaused && iPauseFb &&
                (iApp.screen == BLSCR_PAUSE || iApp.screen == BLSCR_COMMAND_LIST ||
                 iApp.screen == BLSCR_SETTINGS || iApp.screen == BLSCR_SETTINGS_AUDIO ||
                 iApp.screen == BLSCR_SETTINGS_GRAPHICS || iApp.screen == BLSCR_SETTINGS_LANG ||
                 iApp.screen == BLSCR_SETTINGS_CONTROLS || iApp.screen == BLSCR_CONFIRM_MAINMENU))
                {
                Mem::Copy(iFb, iPauseFb, 320 * 240 * 4);
                }
            else if (iFightPaused || iApp.screen == BLSCR_PAUSE || iApp.screen == BLSCR_COMMAND_LIST ||
                     iApp.screen == BLSCR_CONFIRM_MAINMENU || iApp.screen == BLSCR_CONFIRM_RESET_STYLE)
                {
                Mem::FillZ(iFb, 320 * 240 * 4);
                }
            // Full-screen menu screens paint 100% of 320x240 opaquely: skip redundant 307KB Mem::FillZ!
            }
        BLApp_Render(&iApp);
        }

    // Hardware volume rocker OSD overlay (shown for 1.8s on top of both Menus & 3D Fight)
    if (iVolOsdUntilMs > iAppMs) DrawVolumeOsd();

    // Present 320x240 framebuffer via DSA double buffer
    const TBool profPres = ((benchMeasThisFrame && iBenchState == 1 && iBenchStep >= 1) ||
                            (iShowInfo && ((iInfoProfFrame & 3u) == 0u)));
    TTime tp0; if (profPres) tp0.UniversalTime();
    TInt mode = 0, pitch = 0;
    TUint8* dst = iScreen->BeginUpdate(mode, pitch);
    if (dst)
        {
        iLastDispMode = mode;
        if (iFrameIs16)
            {
            Present16(dst, mode, pitch);
            }
        else
            {
            iPresentSrc = iFb;
            Present(dst, mode, pitch);
            }
        iScreen->EndUpdate();
        }
    TTime tp1;
    TInt presUs = 0;
    if (profPres)
        {
        tp1.UniversalTime();
        presUs = DiffUs(tp1, tp0);
        iTPresent = presUs / 1000;
        }

    // Accumulate real-hardware AUTO BENCH stats for this measured frame
    if (benchMeasThisFrame && iBenchState == 1 && iBenchStep >= 1)
        {
        TUint32 fUs = (TUint32)DiffUs(tp1, now);
        iBenchUsTot   += fUs;
        iBenchUsScene += (TUint32)iTSceneUs;
        iBenchUsChars += (TUint32)iTCharsUs;
        iBenchUsHud   += (TUint32)benchFrameOhUs;
        iBenchUsPres  += (TUint32)presUs;
        iBenchTris    += (TUint32)iCtx.st.trisDrawn;
        iBenchKpix    += (TUint32)(iCtx.st.pixels >> 10);
        iBenchSpans   += (TUint32)iCtx.st.spans;
        if (iLastBgHit) iBenchBgHits++;
        if (iBenchFrames < 256)
            {
            TUint32 ms10 = fUs / 100u;
            iBenchFrameMs10[iBenchFrames] = (TUint16)(ms10 > 65535u ? 65535u : ms10);
            }
        iBenchFrames++;

        TInt measMs = DiffUs(tp1, iBenchPhaseT0) / 1000;
        if ((measMs >= 5000 && iBenchFrames >= 25) || measMs >= 7000)
            {
            FinishBenchStep();
            iBenchStep++;
            iBenchSub = 0;
            if (iBenchStep > KBenchCombatCount)
                {
                BenchWriteText("========================================================================\r\n# AUTO BENCH COMPLETE (27/27)\r\n", EFalse);
                if (iAudio) iAudio->SetPaused(EFalse);
                iBenchState = 2;
                }
            }
        }

    // Pace static menu frames to ~30 fps so E72 battery / audio thread stays smooth
    if (iApp.screen != BLSCR_FIGHTING)
        {
        TTime after;
        after.UniversalTime();
        TInt took = DiffMs(after, now);
        if (took < 28) User::After((28 - took) * 1000);
        }
    }

// =====================================================================================
//  Original Fighting HUD (hud.bin + gtext.bin)
// =====================================================================================
struct THudImg { TInt x, y, w, h; const TUint32* px; };

static TBool HudImage(const TUint8* aHud, TInt aK, THudImg& aOut)
    {
    if (!aHud || aHud[0] != 'B') return EFalse;
    TInt n = aHud[4] | (aHud[5] << 8);
    if (aK >= n) return EFalse;
    const TUint8* p = aHud + 8;
    for (TInt i = 0; i <= aK; ++i)
        {
        TInt x = (short)(p[0] | (p[1] << 8));
        TInt y = (short)(p[2] | (p[3] << 8));
        TInt w = p[4] | (p[5] << 8);
        TInt h = p[6] | (p[7] << 8);
        if (i == aK) { aOut.x = x; aOut.y = y; aOut.w = w; aOut.h = h; aOut.px = (const TUint32*)(p + 8); return ETrue; }
        p += 8 + w * h * 4;
        }
    return EFalse;
    }

static void BlitHudRow(TUint32* aFb, TInt aFbW, TInt aFbH, const TUint32* aSrc, TInt aDstX, TInt aDstY, TInt aX0, TInt aX1)
    {
    if (aDstY < 0 || aDstY >= aFbH) return;
    TInt x0 = aX0, x1 = aX1;
    if (aDstX + x0 < 0) x0 = -aDstX;
    if (aDstX + x1 > aFbW) x1 = aFbW - aDstX;
    if (x0 >= x1) return;
    TUint32* dst = aFb + aDstY * aFbW + aDstX + x0;
    const TUint32* s = aSrc + x0;
    for (TInt n = x1 - x0; n > 0; --n, ++s, ++dst)
        {
        TUint32 c = *s;
        TUint32 a = c >> 24;
        if (!a) continue;
        if (a == 255u) { *dst = c | 0xFF000000u; continue; }
        TUint32 d = *dst;
        TUint32 ia = 255u - a;
        TUint32 tr = ((c >> 16) & 255u) * a + ((d >> 16) & 255u) * ia + 128u;
        TUint32 tg = ((c >> 8)  & 255u) * a + ((d >> 8)  & 255u) * ia + 128u;
        TUint32 tb = ( c        & 255u) * a + ( d        & 255u) * ia + 128u;
        TUint32 r = (tr + (tr >> 8)) >> 8;
        TUint32 g = (tg + (tg >> 8)) >> 8;
        TUint32 b = (tb + (tb >> 8)) >> 8;
        *dst = 0xFF000000u | (r << 16) | (g << 8) | b;
        }
    }

static void BlitHud(TUint32* aFb, TInt aFbW, TInt aFbH, const THudImg& aI, TInt aC0, TInt aC1)
    {
    if (aC0 < 0) aC0 = 0;
    if (aC1 > aI.w) aC1 = aI.w;
    if (aC0 >= aC1) return;
    for (TInt y = 0; y < aI.h; ++y)
        BlitHudRow(aFb, aFbW, aFbH, aI.px + y * aI.w, aI.x, aI.y + y, aC0, aC1);
    }

void CBruceContainer::UpdateTexts()
    {
    if (!iGTok) return;
    for (TInt q = 0; q < iNTxt; )
        {
        const TInt id = iTxtId[q], el = iSimMs - iTxtT[q];
        if (id >= 0 && id < iGT.nAnim)
            {
            const BGAnim& a = iGT.anim[id];
            for (TInt k = 0; k < a.nSnd && k < 8; ++k)
                if (!(iTxtSnd[q] & (1 << k)) && el >= a.snd[k].timeMs)
                    { iTxtSnd[q] |= (1 << k); if (iAudio) iAudio->Play(a.snd[k].sid, 256); }
            if (el > BG_Length(&iGT, id) + 100)
                {
                for (TInt k = q + 1; k < iNTxt; ++k) { iTxtId[k - 1] = iTxtId[k]; iTxtT[k - 1] = iTxtT[k]; iTxtSnd[k - 1] = iTxtSnd[k]; }
                --iNTxt;
                continue;
                }
            }
        ++q;
        }
    }

void CBruceContainer::HudReset(TInt aP1Health)
    {
    iHudLife[0] = iHudOr[0] = aP1Health * 256; iHudRage[0] = 0; iHudLast[0] = aP1Health; iHudOrT[0] = 0;
    iHudLife[1] = iHudOr[1] = 100 * 256;       iHudRage[1] = 0; iHudLast[1] = 100;       iHudOrT[1] = 0;
    iNTxt = 0;
    }

void CBruceContainer::HudUpdate(TInt aDt)
    {
    if (!iFightOk) return;
    for (TInt p = 0; p < 2; ++p)
        {
        // Exact CBruceLeeHUD::Update (L128523): target rage is 100 when infRage is active
        const TInt hp = iBF.f[p].health, tl = hp * 256, rg = (iBF.f[p].infRage ? 100 : iBF.f[p].rage) * 256;
        const TInt step = (aDt * 50 * 256) / 1000;
        if (iHudLast[p] == hp)
            {
            iHudOrT[p] += aDt;
            if (iHudOrT[p] > 1000)
                {
                if (iHudOr[p] >= tl) { iHudOr[p] -= (aDt * 25 * 256) / 1000; if (iHudOr[p] < tl) iHudOr[p] = tl; }
                else iHudOr[p] = tl;
                }
            }
        else iHudOrT[p] = 0;
        iHudLast[p] = hp;
        if (iHudLife[p] < tl) { iHudLife[p] += step; if (iHudLife[p] > tl) iHudLife[p] = tl; }
        else if (iHudLife[p] > tl) { iHudLife[p] -= step; if (iHudLife[p] < tl) iHudLife[p] = tl; }
        if (iHudRage[p] < rg) { iHudRage[p] += step; if (iHudRage[p] > rg) iHudRage[p] = rg; }
        else if (iHudRage[p] > rg) { iHudRage[p] -= step; if (iHudRage[p] < rg) iHudRage[p] = rg; }
        }
    }

static void BlitScaled(TUint32* aFb, TInt aFbW, TInt aFbH, const BGImg& aI, TInt aCx, TInt aCy, TInt aScale, TInt aAlpha)
    {
    if (aScale <= 0 || aAlpha <= 0) return;
    const TInt dw = (TInt)(((s64)aI.w * aScale) >> 16), dh = (TInt)(((s64)aI.h * aScale) >> 16);
    TInt x0 = aCx - dw / 2, y0 = aCy - dh / 2, x1 = x0 + dw, y1 = y0 + dh;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > aFbW) x1 = aFbW; if (y1 > aFbH) y1 = aFbH;
    if (x0 >= x1 || y0 >= y1) return;
    const TInt inv = (TInt)(0xFFFFFFFFu / (TUint32)aScale);
    const TInt A = aAlpha > 65536 ? 256 : (aAlpha >> 8);
    const TInt ox = aCx - dw / 2, oy = aCy - dh / 2;
    for (TInt y = y0; y < y1; ++y)
        {
        TInt v = (TInt)(((s64)(y - oy) * inv));
        TInt vy = v >> 16, fy = (v >> 8) & 255;
        if (vy < 0 || vy >= aI.h) continue;
        const TInt vy1 = vy + 1 < aI.h ? vy + 1 : vy;
        const TInt ify = 256 - fy;
        const TUint32* r0 = aI.argb + vy * aI.w;
        const TUint32* r1 = aI.argb + vy1 * aI.w;
        TUint32* d = aFb + y * aFbW + x0;
        for (TInt x = x0; x < x1; ++x, ++d)
            {
            TInt u = (TInt)(((s64)(x - ox) * inv));
            TInt ux = u >> 16;
            if (ux < 0 || ux >= aI.w) continue;
            const TInt ux1 = ux + 1 < aI.w ? ux + 1 : ux;
            const TUint32 p00 = r0[ux], p10 = r0[ux1], p01 = r1[ux], p11 = r1[ux1];
            if (((p00 | p10 | p01 | p11) & 0xFF000000u) == 0u) continue;
            const TInt fx = (u >> 8) & 255, ifx = 256 - fx;
            const TInt topA = (TInt)(p00 >> 24) * ifx + (TInt)(p10 >> 24) * fx;
            const TInt botA = (TInt)(p01 >> 24) * ifx + (TInt)(p11 >> 24) * fx;
            const TInt sa = (topA * ify + botA * fy) >> 16;
            const TInt a = (sa * A) >> 8;
            if (a <= 0) continue;
            const TInt sr = (((TInt)((p00 >> 16) & 255) * ifx + (TInt)((p10 >> 16) & 255) * fx) * ify +
                             ((TInt)((p01 >> 16) & 255) * ifx + (TInt)((p11 >> 16) & 255) * fx) * fy) >> 16;
            const TInt sg = (((TInt)((p00 >> 8) & 255)  * ifx + (TInt)((p10 >> 8) & 255)  * fx) * ify +
                             ((TInt)((p01 >> 8) & 255)  * ifx + (TInt)((p11 >> 8) & 255)  * fx) * fy) >> 16;
            const TInt sb = (((TInt)(p00 & 255)         * ifx + (TInt)(p10 & 255)         * fx) * ify +
                             ((TInt)(p01 & 255)         * ifx + (TInt)(p11 & 255)         * fx) * fy) >> 16;
            const TUint32 dp = *d;
            const TInt dr = (dp >> 16) & 255, dg = (dp >> 8) & 255, db = dp & 255;
            const TInt r = dr + (((sr - dr) * a) >> 8);
            const TInt g = dg + (((sg - dg) * a) >> 8);
            const TInt b = db + (((sb - db) * a) >> 8);
            *d = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }

void CBruceContainer::DrawTexts(TUint32* aFb)
    {
    if (!iGTok) return;
    const TBool isPort = (iRenderW < 320);
    const TInt scMul = (iRenderW == 320) ? 43691 : ((43691 * iRenderW) / 320);
    for (TInt q = 0; q < iNTxt; ++q)
        {
        const TInt id = iTxtId[q];
        if (id < 0 || id >= iGT.nAnim) continue;
        TInt img, size, x, y, al;
        if (!BG_Eval(&iGT, id, iSimMs - iTxtT[q], &img, &size, &x, &y, &al)) continue;
        TInt cx = (TInt)(((s64)x * iRenderW) >> 16);
        const TInt cy = (TInt)(((s64)y * iRenderH) >> 16);
        const TInt sc = (TInt)(((s64)size * scMul) >> 16);
        if (isPort && sc > 0 && img >= 0 && img < iGT.nImg)
            {
            const TInt dw = (TInt)(((s64)iGT.img[img].w * sc) >> 16);
            if (dw + 4 <= iRenderW)
                {
                const TInt minCx = (dw >> 1) + 2, maxCx = iRenderW - (dw >> 1) - 2;
                if (cx < minCx) cx = minCx;
                else if (cx > maxCx) cx = maxCx;
                }
            }
        BlitScaled(aFb, iRenderW, iRenderH, iGT.img[img], cx, cy, sc, al);
        }
    }

static TBool IsFightHudVisible(const BFWorld& aBF)
    {
    // Exact CBeatEmUpGame::IsHUDVisible (L108238): hidden in INTRO1(1), INTRO2(2), REPLAY(6), VICT1(12), VICT2(13), IDLE(14), DONE(15)
    if (!aBF.mActive) return ETrue;
    const TInt st = aBF.mState;
    return !(st == BM_INTRO1 || st == BM_INTRO2 || st == BM_REPLAY || st == BM_VICT1 || st == BM_VICT2 || st == BM_IDLE || st == BM_DONE);
    }

void CBruceContainer::DrawHud(TUint32* aFb)
    {
    if (iActiveReq.isAttract || !IsFightHudVisible(iBF)) return;
    if (!iFightOk || iHudCount < 7) return;

    const TBool isPort = (iRenderW < 320);
    THudImg im[7];
    for (TInt k = 0; k < 7; ++k)
        {
        const TBool useSc = (isPort && iHudScaled32 && iHudScaled32Off[k] >= 0);
        im[k].x = useSc ? iHudDrawX[k] : iHudTab[k].x;
        im[k].y = iHudTab[k].y;
        im[k].w = useSc ? iHudDrawW[k] : iHudTab[k].w;
        im[k].h = iHudTab[k].h;
        im[k].px = useSc ? (iHudScaled32 + iHudScaled32Off[k]) : iHudTab[k].px;
        }
    THudImg& orL = im[5];
    THudImg& orR = im[6];

    // Fast pre-trimmed per-row alpha spans for hud[0] (skips 49% empty pixels, 100% bit-identical!)
    if (im[0].h <= 64)
        {
        for (TInt y = 0; y < im[0].h; ++y)
            {
            TInt x0 = iHud0Span0[y], x1 = iHud0Span1[y];
            if (x0 < x1) BlitHudRow(aFb, iRenderW, iRenderH, im[0].px + y * im[0].w, im[0].x, im[0].y + y, x0, x1);
            }
        }
    else BlitHud(aFb, iRenderW, iRenderH, im[0], 0, im[0].w);

    TInt v = orL.w * iHudOr[0] / (100 * 256);   BlitHud(aFb, iRenderW, iRenderH, orL, orL.w - v, orL.w);
    v = orR.w * iHudOr[1] / (100 * 256);        BlitHud(aFb, iRenderW, iRenderH, orR, 0, v);
    v = im[1].w * iHudLife[0] / (100 * 256);    BlitHud(aFb, iRenderW, iRenderH, im[1], im[1].w - v, im[1].w);
    v = im[2].w * iHudLife[1] / (100 * 256);    BlitHud(aFb, iRenderW, iRenderH, im[2], 0, v);
    v = im[3].w * iHudRage[0] / (100 * 256);    BlitHud(aFb, iRenderW, iRenderH, im[3], 0, v);
    v = im[4].w * iHudRage[1] / (100 * 256);    BlitHud(aFb, iRenderW, iRenderH, im[4], im[4].w - v, im[4].w);

    if (!iBF.mCfg.infinite && iHudCount > 8)
        {
        THudImg dotRed, dotYel;
        dotRed.x = iHudTab[7].x; dotRed.y = iHudTab[7].y; dotRed.w = iHudTab[7].w; dotRed.h = iHudTab[7].h; dotRed.px = iHudTab[7].px;
        dotYel.x = iHudTab[8].x; dotYel.y = iHudTab[8].y; dotYel.w = iHudTab[8].w; dotYel.h = iHudTab[8].h; dotYel.px = iHudTab[8].px;
        for (TInt p = 0; p < 2; ++p)
            for (TInt k = 0; k < iBF.mCfg.toWin; ++k)
                {
                THudImg d = (iBF.mWins[p] > k) ? dotYel : dotRed;
                d.y = 32 * 2 / 3;
                TInt dx320 = ((p ? 280 + 20 * k : 185 - 20 * k) * 2) / 3;
                d.x = isPort ? (p ? (137 + 12 * k) : (92 - 12 * k)) : dx320;
                BlitHud(aFb, iRenderW, iRenderH, d, 0, d.w);
                }
        }
    for (TInt p = 0; p < 2; ++p)
        {
        TInt ni = 118 + 15 * p + KListIdx[iCharIdx[p]];
        THudImg nm;
        TBool ok = EFalse;
        if (ni >= 0 && ni < iHudCount)
            { nm.x = iHudTab[ni].x; nm.y = iHudTab[ni].y; nm.w = iHudTab[ni].w; nm.h = iHudTab[ni].h; nm.px = iHudTab[ni].px; ok = ETrue; }
        else ok = HudImage(iHud, ni, nm);
        if (ok)
            {
            if (isPort) nm.x = (p == 0) ? 5 : (iRenderW - nm.w - 5);
            BlitHud(aFb, iRenderW, iRenderH, nm, 0, nm.w);
            }
        }
    if (iBF.mActive && iBF.mState >= BM_READY)
        {
        const TInt sec = iBF.mState >= BM_FIGHT ? iBF.mTimeLeft : iBF.mCfg.timeSec;
        THudImg ck;
        TInt k = iBF.mCfg.timeSec == 0 ? 117 : 17 + (sec < 0 ? 0 : sec > 99 ? 99 : sec);
        TBool ok = EFalse;
        if (k >= 0 && k < iHudCount)
            { ck.x = iHudTab[k].x; ck.y = iHudTab[k].y; ck.w = iHudTab[k].w; ck.h = iHudTab[k].h; ck.px = iHudTab[k].px; ok = ETrue; }
        else ok = HudImage(iHud, k, ck);
        if (ok)
            {
            if (isPort) ck.x = (iRenderW - ck.w) >> 1;
            BlitHud(aFb, iRenderW, iRenderH, ck, 0, ck.w);
            }
        }
    DrawTexts(aFb);
    }

static void BlitHud16PackedSpan(TUint16* aFb16, TInt aFbW, TInt aFbH, const TUint32* aPack,
                                const TInt16* aS0, const TInt16* aS1,
                                TInt aDstX, TInt aDstY, TInt aW, TInt aH, TInt aC0, TInt aC1);

void CBruceContainer::DrawModeHudText()
    {
    // Original CBruceLeeArcadeMode/SurvivalMode/TimeAttackMode/StoryMode::Render bottom HUD line
    if (iActiveReq.isAttract || !IsFightHudVisible(iBF)) return;
    char buf[64];
    buf[0] = 0;
    if (iActiveReq.hudStageNum > 0)
        {
        const char* st = BLLang_Get(&iLang, "stage");
        char* o = PutStr(buf, st ? st : "STAGE");
        o = PutStr(o, " ");
        PutNum(o, iActiveReq.hudStageNum);
        }
    else if (iActiveReq.hudSurvivalWins >= 0)
        {
        const char* wn = BLLang_Get(&iLang, "wins");
        char* o = PutStr(buf, wn ? wn : "WINS");
        o = PutStr(o, ": ");
        PutNum(o, iActiveReq.hudSurvivalWins);
        }
    else if (iActiveReq.hudShowTimer)
        {
        TInt ms = iActiveReq.timeAttackElapsedMs + (iSimMs - iMatchStartMs);
        if (ms < 0) ms = 0;
        TInt totSec = ms / 1000, cs = (ms % 1000) / 10;
        TInt mm = totSec / 60, ss = totSec % 60;
        buf[0] = (char)('0' + (mm / 10) % 10);
        buf[1] = (char)('0' + mm % 10);
        buf[2] = ':';
        buf[3] = (char)('0' + (ss / 10) % 10);
        buf[4] = (char)('0' + ss % 10);
        buf[5] = '.';
        buf[6] = (char)('0' + (cs / 10) % 10);
        buf[7] = (char)('0' + cs % 10);
        buf[8] = 0;
        }
    else if (iActiveReq.isTraining && iTrainLesson == 0)
        {
        // Free Training live pressed-input strip: dynamic remapped color-coded keycap badges!
        char pua[48];
        char* o = pua;
        *o = 0;
        if (iCtrlHeld[BP_UP])    o = PutStr(o, "\356\200\200");
        if (iCtrlHeld[BP_DOWN])  o = PutStr(o, "\356\200\201");
        if (iCtrlHeld[BP_LEFT])  o = PutStr(o, "\356\200\202");
        if (iCtrlHeld[BP_RIGHT]) o = PutStr(o, "\356\200\203");
        if (iCtrlHeld[BP_A])     o = PutStr(o, "\356\200\204");
        if (iCtrlHeld[BP_B])     o = PutStr(o, "\356\200\205");
        if (!pua[0]) return;
        if (iFrameIs16)
            {
            const TInt scrH = 33, scrY0 = iRenderH - scrH, n = iRenderW * scrH;
            TUint16* band16 = ((TUint16*)iFb) + scrY0 * iRenderW;
            TUint32* scratch = iFb + 38400;
            for (TInt i = 0; i < n; ++i)
                {
                TUint32 c = band16[i];
                scratch[i] = 0xFF000000u | ((c & 0xF800u) << 8) | ((c & 0x07E0u) << 5) | ((c & 0x001Fu) << 3);
                }
            const TInt savedVpY = iCanvas.vpY;
            BLC_BeginFrame(&iCanvas, (unsigned*)scratch);
            iCanvas.vpY = 0;
            iCanvas.clip[0].y1 = scrH;
            BLApp_DrawKeySeq(&iCanvas, &iApp.prof, pua, 0, 0, 0, 40.0f, 6.0f, 400.0f, 34.0f, BLTXT_CENTER);
            iCanvas.vpY = savedVpY;
            for (TInt i = 0; i < n; ++i)
                {
                TUint32 p = scratch[i];
                band16[i] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
                }
            return;
            }
        BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
        const float ky32 = (iRenderW < iRenderH) ? 286.0f : 282.0f;
        BLApp_DrawKeySeq(&iCanvas, &iApp.prof, pua, 0, 0, 0, 40.0f, ky32, 400.0f, 34.0f, BLTXT_CENTER);
        return;
        }
    if (!buf[0]) return;
    if (iFrameIs16)
        {
        const TInt scrH = KModeHudH, scrY0 = iRenderH - scrH, n = iRenderW * scrH;
        // Cached 16-bit packed bottom HUD ("STAGE 1" / "WINS: 0") (v0.43.0):
        // Renders Candara + drop shadow ONCE per text change via 2-bg alpha recovery -> 0.04 ms/frame (~80x faster)!
        if (!iActiveReq.hudShowTimer)
            {
            if (!iModeHudPack) iModeHudPack = (TUint32*)User::Alloc(320 * KModeHudH * 4);
            if (iModeHudPack)
                {
                TBool same = (iModeHudLang == iCurLangId);
                if (same)
                    {
                    TInt k = 0;
                    for (; k < 63 && buf[k] && iModeHudKey[k]; ++k)
                        if (buf[k] != iModeHudKey[k]) { same = EFalse; break; }
                    if (same && buf[k] != iModeHudKey[k]) same = EFalse;
                    }
                if (!same)
                    {
                    TUint32* scratchB = iFb + 38400;         // <=10,560 words in upper free half of iFb
                    TUint32* scratchW = iFb + 38400 + n;     // <=10,560 words (<=21,120 < 38,400 words free!)
                    const TInt savedVpY = iCanvas.vpY;
                    Mem::FillZ(scratchB, n * 4);
                    BLC_BeginFrame(&iCanvas, (unsigned*)scratchB);
                    iCanvas.vpY = 0;
                    iCanvas.clip[0].y1 = scrH;
                    BLC_DrawTextBox(&iCanvas, 0, buf, 40, 4, 400, 38, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 240, 0, 0);
                    Mem::Fill(scratchW, n * 4, 0xFF);
                    BLC_BeginFrame(&iCanvas, (unsigned*)scratchW);
                    iCanvas.vpY = 0;
                    iCanvas.clip[0].y1 = scrH;
                    BLC_DrawTextBox(&iCanvas, 0, buf, 40, 4, 400, 38, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 240, 0, 0);
                    iCanvas.vpY = savedVpY;
                    for (TInt y = 0; y < scrH; ++y)
                        {
                        TInt s0 = iRenderW, s1 = 0;
                        const TUint32* rB = scratchB + y * iRenderW;
                        const TUint32* rW = scratchW + y * iRenderW;
                        TUint32* dstP = iModeHudPack + y * iRenderW;
                        for (TInt x = 0; x < iRenderW; ++x)
                            {
                            TUint32 pb = rB[x], pw = rW[x];
                            TInt br = (TInt)((pb >> 16) & 255u), bg = (TInt)((pb >> 8) & 255u), bb = (TInt)(pb & 255u);
                            TInt wg = (TInt)((pw >> 8) & 255u);
                            TInt invA = wg - bg;
                            if (invA < 0) invA = 0; else if (invA > 255) invA = 255;
                            TInt fa = 255 - invA;
                            if (fa < 4) { dstP[x] = 0u; continue; }
                            TInt r = (br * 255 + (fa >> 1)) / fa; if (r > 255) r = 255;
                            TInt g = (bg * 255 + (fa >> 1)) / fa; if (g > 255) g = 255;
                            TInt b = (bb * 255 + (fa >> 1)) / fa; if (b > 255) b = 255;
                            TUint32 a5 = (TUint32)(fa >> 3);
                            if (a5 == 0u) a5 = 1u;
                            else if (fa >= 248) a5 = 31u;
                            TUint32 c565 = ((TUint32)(r & 0xF8) << 8) | ((TUint32)(g & 0xFC) << 3) | ((TUint32)b >> 3);
                            dstP[x] = (a5 << 16) | c565;
                            if (x < s0) s0 = x;
                            s1 = x + 1;
                            }
                        iModeHudSpan0[y] = (TInt16)s0;
                        iModeHudSpan1[y] = (TInt16)s1;
                        }
                    TInt k = 0;
                    for (; k < 63 && buf[k]; ++k) iModeHudKey[k] = buf[k];
                    iModeHudKey[k] = 0;
                    iModeHudLang = iCurLangId;
                    }
                BlitHud16PackedSpan((TUint16*)iFb, iRenderW, iRenderH, iModeHudPack, iModeHudSpan0, iModeHudSpan1, 0, scrY0, iRenderW, scrH, 0, iRenderW);
                return;
                }
            }
        // Fallback / Time Attack live centisecond timer: partial-band 16-bit bottom HUD
        TUint16* band16 = ((TUint16*)iFb) + scrY0 * iRenderW;
        TUint32* scratch = iFb + 38400;
        for (TInt i = 0; i < n; ++i)
            {
            TUint32 c = band16[i];
            scratch[i] = 0xFF000000u | ((c & 0xF800u) << 8) | ((c & 0x07E0u) << 5) | ((c & 0x001Fu) << 3);
            }
        const TInt savedVpY = iCanvas.vpY;
        BLC_BeginFrame(&iCanvas, (unsigned*)scratch);
        iCanvas.vpY = 0;
        iCanvas.clip[0].y1 = scrH;
        BLC_DrawTextBox(&iCanvas, 0, buf, 40, 4, 400, 38, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 240, 0, 0);
        iCanvas.vpY = savedVpY;
        for (TInt i = 0; i < n; ++i)
            {
            TUint32 p = scratch[i];
            band16[i] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
            }
        return;
        }
    BLC_BeginFrame(&iCanvas, (unsigned*)iFb);
    const float ty32 = (iRenderW < iRenderH) ? 286.0f : 280.0f;
    BLC_DrawTextBox(&iCanvas, 0, buf, 40, ty32, 400, 38, BLTXT_CENTER, BLTXT_SHADOW, 0, 255, 255, 255, 240, 0, 0);
    }

void CBruceContainer::Present(TUint8* aDst, TInt aMode, TInt aPitch)
    {
    const TUint32* src = iPresentSrc;
    const TBool is32 = (aMode == EColor16MU || aMode == EColor16MA || aMode == EColor16MAP);
    const TBool needA = (aMode == EColor16MA || aMode == EColor16MAP);
    const TInt dstH = (iDispH > 0) ? iDispH : iRenderH;
    const TInt dstW = (iDispW > 0) ? iDispW : iRenderW;

    if (iBlitMode == EBlit1to1)
        {
        TInt maxH = dstH;
        if (maxH > iRenderH) maxH = iRenderH;
        if (is32)
            {
            TInt maxW = aPitch >> 2;
            if (maxW > iRenderW) maxW = iRenderW;
            if (!needA && aPitch == iRenderW * 4 && maxW == iRenderW)
                {
                Mem::Copy(aDst, src, iRenderW * maxH * 4);
                }
            else if (!needA)
                {
                for (TInt y = 0; y < maxH; ++y)
                    {
                    Mem::Copy(aDst + y * aPitch, src, maxW * 4);
                    src += iRenderW;
                    }
                }
            else
                {
                for (TInt y = 0; y < maxH; ++y)
                    {
                    TUint32* d = (TUint32*)(aDst + y * aPitch);
                    for (TInt x = 0; x < maxW; ++x) d[x] = src[x] | 0xFF000000u;
                    src += iRenderW;
                    }
                }
            }
        else if (aMode == EColor64K)
            {
            TInt maxW = aPitch >> 1;
            if (maxW > iRenderW) maxW = iRenderW;
            const TBool aligned = ((((unsigned long)aDst) & 3u) == 0u) && ((aPitch & 3) == 0);
            for (TInt y = 0; y < maxH; ++y)
                {
                TUint16* d = (TUint16*)(aDst + y * aPitch);
                if (aligned)
                    {
                    TUint32* d32 = (TUint32*)d;
                    TInt pairs = maxW >> 1;
                    for (TInt i = 0; i < pairs; ++i)
                        {
                        TUint32 p0 = src[i * 2], p1 = src[i * 2 + 1];
                        TUint32 c0 = ((p0 >> 8) & 0xF800u) | ((p0 >> 5) & 0x07E0u) | ((p0 >> 3) & 0x001Fu);
                        TUint32 c1 = ((p1 >> 8) & 0xF800u) | ((p1 >> 5) & 0x07E0u) | ((p1 >> 3) & 0x001Fu);
                        d32[i] = c0 | (c1 << 16);
                        }
                    if (maxW & 1)
                        {
                        TUint32 p = src[maxW - 1];
                        d[maxW - 1] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
                        }
                    }
                else
                    {
                    for (TInt i = 0; i < maxW; ++i)
                        { TUint32 p = src[i]; d[i] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu)); }
                    }
                src += iRenderW;
                }
            }
        return;
        }

    if (iBlitMode == EBlit2x)
        {
        const TInt srcH = iRenderH, srcW = iRenderW;
        if (is32)
            {
            TInt maxSW = (aPitch >> 2) >> 1;
            if (maxSW > srcW) maxSW = srcW;
            for (TInt y = 0; y < srcH; ++y)
                {
                TUint32* d0 = (TUint32*)(aDst + (y * 2) * aPitch);
                TUint32* d1 = (TUint32*)(aDst + (y * 2 + 1) * aPitch);
                const TUint32* s = src + y * srcW;
                TInt x = 0;
                for (; x + 1 < maxSW; x += 2)
                    {
                    TUint32 p0 = s[x] | 0xFF000000u;
                    TUint32 p1 = s[x + 1] | 0xFF000000u;
                    d0[0] = p0; d0[1] = p0; d0[2] = p1; d0[3] = p1; d0 += 4;
                    d1[0] = p0; d1[1] = p0; d1[2] = p1; d1[3] = p1; d1 += 4;
                    }
                if (x < maxSW)
                    {
                    TUint32 p0 = s[x] | 0xFF000000u;
                    d0[0] = p0; d0[1] = p0;
                    d1[0] = p0; d1[1] = p0;
                    }
                }
            }
        else if (aMode == EColor64K)
            {
            TInt maxSW = (aPitch >> 1) >> 1;
            if (maxSW > srcW) maxSW = srcW;
            const TBool aligned = ((((unsigned long)aDst) & 3u) == 0u) && ((aPitch & 3) == 0);
            for (TInt y = 0; y < srcH; ++y)
                {
                const TUint32* s = src + y * srcW;
                if (aligned)
                    {
                    TUint32* d0 = (TUint32*)(aDst + (y * 2) * aPitch);
                    TUint32* d1 = (TUint32*)(aDst + (y * 2 + 1) * aPitch);
                    for (TInt x = 0; x < maxSW; ++x)
                        {
                        TUint32 p = s[x];
                        TUint32 c = ((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu);
                        TUint32 cc = c | (c << 16);
                        d0[x] = cc; d1[x] = cc;
                        }
                    }
                else
                    {
                    TUint16* d0 = (TUint16*)(aDst + (y * 2) * aPitch);
                    TUint16* d1 = (TUint16*)(aDst + (y * 2 + 1) * aPitch);
                    for (TInt x = 0; x < maxSW; ++x)
                        {
                        TUint32 p = s[x];
                        TUint16 c = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
                        d0[x * 2] = c; d0[x * 2 + 1] = c;
                        d1[x * 2] = c; d1[x * 2 + 1] = c;
                        }
                    }
                }
            }
        return;
        }

    // EBlitLut: zero-division precomputed xMap/yMap upscale for any screen geometry (360x640, 640x360, etc.)
    if (!iBlitXMap || !iBlitYMap) return;
    if (is32)
        {
        TInt maxW = aPitch >> 2;
        if (maxW > dstW) maxW = dstW;
        for (TInt y = 0; y < dstH; ++y)
            {
            const TUint32* srow = src + (TInt)iBlitYMap[y] * iRenderW;
            TUint32* d = (TUint32*)(aDst + y * aPitch);
            for (TInt x = 0; x < maxW; ++x) d[x] = srow[iBlitXMap[x]] | 0xFF000000u;
            }
        }
    else if (aMode == EColor64K)
        {
        TInt maxW = aPitch >> 1;
        if (maxW > dstW) maxW = dstW;
        for (TInt y = 0; y < dstH; ++y)
            {
            const TUint32* srow = src + (TInt)iBlitYMap[y] * iRenderW;
            TUint16* d = (TUint16*)(aDst + y * aPitch);
            for (TInt x = 0; x < maxW; ++x)
                {
                TUint32 p = srow[iBlitXMap[x]];
                d[x] = (TUint16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
                }
            }
        }
    }

// =====================================================================================
//  Native 16-bit RGB565 HUD, Texts, In-Place Expand & Fast Present (L1..L6 E72 DRAM Win!)
// =====================================================================================
static TUint32 g_lut565[512]; // [0..255]=lo byte, [256..511]=hi byte (2 KB L1D, 100% bit-exact to Unpack565!)
static TBool   g_lut565Ready = EFalse;

static void InitLut565()
    {
    if (g_lut565Ready) return;
    for (TUint32 i = 0; i < 256u; ++i)
        {
        g_lut565[i]        = (((i & 0xE0u) >> 3) << 8) | ((i & 0x1Fu) << 3) | ((i & 0x1Cu) >> 2);
        g_lut565[256u + i] = 0xFF000000u | (((i & 0xF8u) | (i >> 5)) << 16) | ((((i & 7u) << 5) | ((i & 6u) >> 1)) << 8);
        }
    g_lut565Ready = ETrue;
    }

#if defined(__GNUC__) && !defined(__thumb__) && \
    (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || \
     defined(__ARM_ARCH_6ZK__) || defined(__ARM_ARCH_7A__) || (defined(__ARM_ARCH) && __ARM_ARCH >= 6))
/* ZERO-LUT pure-register 8-pixel (32-byte) burst RGB565 -> 16MU VRAM blitter (v0.38.0):
 * Real Nokia E72-1 E72HwProbe proved L1D = 16 KB (4-way) and physical LCD = 16-bit RGB565 (drops low 3/2/3 bits).
 * Pure-register interleaved ARMv6 ALU (5 insns/px, 0 LUT loads, 0 uxtb, 0 spills, 2x 4-word STMIA bursts). */
static __attribute__((noinline)) void BlitFrame565To16MU_ARM(
    TUint32* aDst, const TUint16* aSrc, TInt aOctets)
    {
    register TUint32*       rDst __asm__("r0") = aDst;
    register const TUint16* rSrc __asm__("r1") = aSrc;
    register TInt           rCnt __asm__("r2") = aOctets;
    __asm__ __volatile__(
        "mov    r3,  #0xF80000\n\t"
        "mov    r10, #0xFC00\n\t"
        "mov    r11, #0xF8\n\t"
        "ldmia  r1!, {r8, r9}\n\t"
        "1:\n\t"
        "pld    [r1, #64]\n\t"
        "and    r4,  r3,  r8, lsl #8\n\t"
        "and    r12, r10, r8, lsl #5\n\t"
        "and    r6,  r11, r8, lsl #3\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r5,  r3,  r8, lsr #8\n\t"
        "orr    r4,  r4,  r6\n\t"
        "and    r12, r10, r8, lsr #11\n\t"
        "and    r7,  r11, r8, lsr #13\n\t"
        "orr    r5,  r5,  r12\n\t"
        "orr    r5,  r5,  r7\n\t"
        "and    r6,  r3,  r9, lsl #8\n\t"
        "and    r12, r10, r9, lsl #5\n\t"
        "and    r8,  r11, r9, lsl #3\n\t"
        "orr    r6,  r6,  r12\n\t"
        "and    r7,  r3,  r9, lsr #8\n\t"
        "orr    r6,  r6,  r8\n\t"
        "and    r12, r10, r9, lsr #11\n\t"
        "and    r8,  r11, r9, lsr #13\n\t"
        "orr    r7,  r7,  r12\n\t"
        "orr    r7,  r7,  r8\n\t"
        "ldmia  r1!, {r8, r9}\n\t"
        "stmia  r0!, {r4, r5, r6, r7}\n\t"
        "and    r4,  r3,  r8, lsl #8\n\t"
        "and    r12, r10, r8, lsl #5\n\t"
        "and    r6,  r11, r8, lsl #3\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r5,  r3,  r8, lsr #8\n\t"
        "orr    r4,  r4,  r6\n\t"
        "and    r12, r10, r8, lsr #11\n\t"
        "and    r7,  r11, r8, lsr #13\n\t"
        "orr    r5,  r5,  r12\n\t"
        "orr    r5,  r5,  r7\n\t"
        "and    r6,  r3,  r9, lsl #8\n\t"
        "and    r12, r10, r9, lsl #5\n\t"
        "and    r8,  r11, r9, lsl #3\n\t"
        "orr    r6,  r6,  r12\n\t"
        "and    r7,  r3,  r9, lsr #8\n\t"
        "orr    r6,  r6,  r8\n\t"
        "and    r12, r10, r9, lsr #11\n\t"
        "and    r8,  r11, r9, lsr #13\n\t"
        "orr    r7,  r7,  r12\n\t"
        "subs   r2,  r2,  #1\n\t"
        "orr    r7,  r7,  r8\n\t"
        "ldmgtia r1!, {r8, r9}\n\t"
        "stmia  r0!, {r4, r5, r6, r7}\n\t"
        "bgt    1b\n\t"
        : "+r"(rDst), "+r"(rSrc), "+r"(rCnt)
        :
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "cc", "memory"
    );
    }

static __attribute__((noinline)) void BlitRow565To16MU_ARM(
    TUint32* aDst, const TUint16* aSrc, TInt aQuads)
    {
    register TUint32*       rDst __asm__("r0") = aDst;
    register const TUint16* rSrc __asm__("r1") = aSrc;
    register TInt           rCnt __asm__("r2") = aQuads;
    __asm__ __volatile__(
        "mov    r3,  #0xF80000\n\t"
        "mov    r10, #0xFC00\n\t"
        "mov    r11, #0xF8\n\t"
        "1:\n\t"
        "pld    [r1, #64]\n\t"
        "ldmia  r1!, {r8, r9}\n\t"
        "and    r4,  r3,  r8, lsl #8\n\t"
        "and    r12, r10, r8, lsl #5\n\t"
        "and    r6,  r11, r8, lsl #3\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r5,  r3,  r8, lsr #8\n\t"
        "orr    r4,  r4,  r6\n\t"
        "and    r12, r10, r8, lsr #11\n\t"
        "and    r7,  r11, r8, lsr #13\n\t"
        "orr    r5,  r5,  r12\n\t"
        "orr    r5,  r5,  r7\n\t"
        "and    r6,  r3,  r9, lsl #8\n\t"
        "and    r12, r10, r9, lsl #5\n\t"
        "and    r8,  r11, r9, lsl #3\n\t"
        "orr    r6,  r6,  r12\n\t"
        "and    r7,  r3,  r9, lsr #8\n\t"
        "orr    r6,  r6,  r8\n\t"
        "and    r12, r10, r9, lsr #11\n\t"
        "and    r8,  r11, r9, lsr #13\n\t"
        "orr    r7,  r7,  r12\n\t"
        "subs   r2,  r2,  #1\n\t"
        "orr    r7,  r7,  r8\n\t"
        "stmia  r0!, {r4, r5, r6, r7}\n\t"
        "bne    1b\n\t"
        : "+r"(rDst), "+r"(rSrc), "+r"(rCnt)
        :
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "cc", "memory"
    );
    }

/* Zero-LUT pure-register 2x integer ARMv6 upscaler for Nokia E6-00 (640x480 VGA 4:3) & 480x640:
 * Converts 2 RGB565 source pixels into 8 opaque XRGB8888 (0xFFRRGGBB -> safe for 16MU/16MA/16MAP!)
 * destination pixels across 2 consecutive rows (y*2, y*2+1) with 2x 4-word STMIA bursts!
 * 100% pure ARMv6 (0 ARMv6K instructions, 0 LUT loads, handles arbitrary line pitch). */
static __attribute__((noinline)) void BlitRow565To16MU_2x_ARM(
    TUint32* aDst0, TUint32* aDst1, const TUint16* aSrc, TInt aPairs)
    {
    register TUint32*       rDst0 __asm__("r0") = aDst0;
    register TUint32*       rDst1 __asm__("r1") = aDst1;
    register const TUint16* rSrc  __asm__("r2") = aSrc;
    register TInt           rCnt  __asm__("r3") = aPairs;
    __asm__ __volatile__(
        "mov    r8,  #0xF80000\n\t"
        "mov    r9,  #0xFC00\n\t"
        "mov    r10, #0xF8\n\t"
        "1:\n\t"
        "ldr    r11, [r2], #4\n\t"
        "pld    [r2, #64]\n\t"
        "and    r4,  r8,  r11, lsl #8\n\t"
        "and    r12, r9,  r11, lsl #5\n\t"
        "and    r5,  r10, r11, lsl #3\n\t"
        "orr    r4,  r4,  #0xFF000000\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r6,  r8,  r11, lsr #8\n\t"
        "orr    r4,  r4,  r5\n\t"
        "and    r12, r9,  r11, lsr #11\n\t"
        "mov    r5,  r4\n\t"
        "and    r7,  r10, r11, lsr #13\n\t"
        "orr    r6,  r6,  #0xFF000000\n\t"
        "orr    r6,  r6,  r12\n\t"
        "subs   r3,  r3,  #1\n\t"
        "orr    r6,  r6,  r7\n\t"
        "mov    r7,  r6\n\t"
        "stmia  r0!, {r4, r5, r6, r7}\n\t"
        "stmia  r1!, {r4, r5, r6, r7}\n\t"
        "bne    1b\n\t"
        : "+r"(rDst0), "+r"(rDst1), "+r"(rSrc), "+r"(rCnt)
        :
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "cc", "memory"
    );
    }
#define BL_HAS_ARMV6_PRESENT16 1
#endif

static inline TUint32 Unpack565(TUint32 aC)
    {
    return 0xFF000000u
         | ((aC & 0xF800u) << 8) | ((aC & 0xE000u) << 3)
         | ((aC & 0x07E0u) << 5) | ((aC & 0x0600u) >> 1)
         | ((aC & 0x001Fu) << 3) | ((aC & 0x001Cu) >> 2);
    }

static inline TUint16 Pack565(TUint32 aR, TUint32 aG, TUint32 aB)
    {
    return (TUint16)(((aR & 0xF8u) << 8) | ((aG & 0xFCu) << 3) | (aB >> 3));
    }

#ifdef BL_HAS_ARMV6_PRESENT16
// Zero-LUT pure-register 4-pixel backward in-place RGB565 -> XRGB8888 expander (v0.49.0):
// Expands 320x240 RGB565 framebuffer in-place in ~1.1ms for ultra-fast post-match BM_REPLAY + overlays!
static __attribute__((noinline)) void Expand16To32_ARM(TUint32* aDstEnd, const TUint16* aSrcEnd, TInt aQuads)
    {
    register TUint32*       rDst __asm__("r0") = aDstEnd;
    register const TUint16* rSrc __asm__("r1") = aSrcEnd;
    register TInt           rCnt __asm__("r2") = aQuads;
    __asm__ __volatile__(
        "mov    r3,  #0xF80000\n\t"
        "mov    r10, #0xFC00\n\t"
        "mov    r11, #0xF8\n\t"
        "1:\n\t"
        "pld    [r1, #-64]\n\t"
        "ldmdb  r1!, {r8, r9}\n\t"
        "and    r4,  r3,  r8, lsl #8\n\t"
        "and    r12, r10, r8, lsl #5\n\t"
        "orr    r4,  r4,  #0xFF000000\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r12, r11, r8, lsl #3\n\t"
        "orr    r4,  r4,  r12\n\t"
        "and    r5,  r3,  r8, lsr #8\n\t"
        "and    r12, r10, r8, lsr #11\n\t"
        "orr    r5,  r5,  #0xFF000000\n\t"
        "orr    r5,  r5,  r12\n\t"
        "and    r12, r11, r8, lsr #13\n\t"
        "orr    r5,  r5,  r12\n\t"
        "and    r6,  r3,  r9, lsl #8\n\t"
        "and    r12, r10, r9, lsl #5\n\t"
        "orr    r6,  r6,  #0xFF000000\n\t"
        "orr    r6,  r6,  r12\n\t"
        "and    r12, r11, r9, lsl #3\n\t"
        "orr    r6,  r6,  r12\n\t"
        "and    r7,  r3,  r9, lsr #8\n\t"
        "and    r12, r10, r9, lsr #11\n\t"
        "orr    r7,  r7,  #0xFF000000\n\t"
        "orr    r7,  r7,  r12\n\t"
        "and    r12, r11, r9, lsr #13\n\t"
        "subs   r2,  r2,  #1\n\t"
        "orr    r7,  r7,  r12\n\t"
        "stmdb  r0!, {r4, r5, r6, r7}\n\t"
        "bne    1b\n\t"
        : "+r"(rDst), "+r"(rSrc), "+r"(rCnt)
        :
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "cc", "memory"
    );
    }
#endif

void CBruceContainer::Expand16To32()
    {
    if (!iFrameIs16 || !iFb) return;
    const TInt nPx = iRenderW * iRenderH;
#ifdef BL_HAS_ARMV6_PRESENT16
    Expand16To32_ARM(iFb + nPx, ((const TUint16*)iFb) + nPx, nPx >> 2);
#else
    InitLut565();
    const TUint16* s = (const TUint16*)iFb;
    TUint32* d = iFb;
    const TUint32* lo = g_lut565;
    const TUint32* hi = g_lut565 + 256;
    for (TInt i = nPx - 1; i >= 0; --i)
        {
        TUint32 c = s[i];
        d[i] = lo[c & 255u] | hi[c >> 8];
        }
#endif
    iFrameIs16 = EFalse;
    iCtx.fb16 = 0;
    }

static void BlitHudRow16Fast(TUint16* aFb16, TInt aFbW, TInt aFbH, const TUint32* aPack,
                             TInt aDstX, TInt aDstY, TInt aX0, TInt aX1)
    {
    if (aDstY < 0 || aDstY >= aFbH) return;
    TInt x0 = aX0, x1 = aX1;
    if (aDstX + x0 < 0) x0 = -aDstX;
    if (aDstX + x1 > aFbW) x1 = aFbW - aDstX;
    if (x0 >= x1) return;
    TUint16* dst = aFb16 + aDstY * aFbW + aDstX + x0;
    const TUint32* s = aPack + x0;
    for (TInt n = x1 - x0; n > 0; --n, ++s, ++dst)
        {
        TUint32 p = *s;
        if (!p) continue;
        TUint32 a5 = p >> 16;
        if (a5 == 31u) { *dst = (TUint16)p; continue; }
        TUint32 s565 = p & 0xFFFFu;
        TUint32 d565 = *dst;
        TUint32 s32 = (s565 | (s565 << 16)) & 0x07E0F81Fu;
        TUint32 d32 = (d565 | (d565 << 16)) & 0x07E0F81Fu;
        TUint32 m = ((s32 * a5 + d32 * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
        *dst = (TUint16)(m | (m >> 16));
        }
    }

static void BlitHud16PackedSpan(TUint16* aFb16, TInt aFbW, TInt aFbH, const TUint32* aPack,
                                const TInt16* aS0, const TInt16* aS1,
                                TInt aDstX, TInt aDstY, TInt aW, TInt aH, TInt aC0, TInt aC1)
    {
    if (aC0 < 0) aC0 = 0;
    if (aC1 > aW) aC1 = aW;
    if (aC0 >= aC1) return;
    for (TInt y = 0; y < aH; ++y)
        {
        TInt x0 = (y < 64 && aS0[y] > aC0) ? (TInt)aS0[y] : aC0;
        TInt x1 = (y < 64 && aS1[y] < aC1) ? (TInt)aS1[y] : aC1;
        if (x0 < x1) BlitHudRow16Fast(aFb16, aFbW, aFbH, aPack + y * aW, aDstX, aDstY + y, x0, x1);
        }
    }

static void BlitHudRow16(TUint16* aFb16, TInt aFbW, TInt aFbH, const TUint32* aSrc, TInt aDstX, TInt aDstY, TInt aX0, TInt aX1)
    {
    if (aDstY < 0 || aDstY >= aFbH) return;
    TInt x0 = aX0, x1 = aX1;
    if (aDstX + x0 < 0) x0 = -aDstX;
    if (aDstX + x1 > aFbW) x1 = aFbW - aDstX;
    if (x0 >= x1) return;
    TUint16* dst = aFb16 + aDstY * aFbW + aDstX + x0;
    const TUint32* s = aSrc + x0;
    for (TInt n = x1 - x0; n > 0; --n, ++s, ++dst)
        {
        TUint32 c = *s;
        TUint32 a5 = c >> 27;
        if (!a5) continue;
        TUint32 s565 = ((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu);
        if (a5 == 31u)
            {
            *dst = (TUint16)s565;
            continue;
            }
        TUint32 d565 = *dst;
        TUint32 s32 = (s565 | (s565 << 16)) & 0x07E0F81Fu;
        TUint32 d32 = (d565 | (d565 << 16)) & 0x07E0F81Fu;
        TUint32 m = ((s32 * a5 + d32 * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
        *dst = (TUint16)(m | (m >> 16));
        }
    }

static void BlitHud16(TUint16* aFb16, TInt aFbW, TInt aFbH, const THudImg& aI, TInt aC0, TInt aC1)
    {
    if (aC0 < 0) aC0 = 0;
    if (aC1 > aI.w) aC1 = aI.w;
    if (aC0 >= aC1) return;
    for (TInt y = 0; y < aI.h; ++y)
        BlitHudRow16(aFb16, aFbW, aFbH, aI.px + y * aI.w, aI.x, aI.y + y, aC0, aC1);
    }

static void BlitScaled16(TUint16* aFb16, TInt aFbW, TInt aFbH, const BGImg& aI, TInt aCx, TInt aCy, TInt aScale, TInt aAlpha)
    {
    if (aScale <= 0 || aAlpha <= 0) return;
    const TInt dw = (TInt)(((s64)aI.w * aScale) >> 16), dh = (TInt)(((s64)aI.h * aScale) >> 16);
    TInt x0 = aCx - dw / 2, y0 = aCy - dh / 2, x1 = x0 + dw, y1 = y0 + dh;
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > aFbW) x1 = aFbW; if (y1 > aFbH) y1 = aFbH;
    if (x0 >= x1 || y0 >= y1) return;
    const TInt inv = (TInt)(0xFFFFFFFFu / (TUint32)aScale);
    const TInt A = aAlpha > 65536 ? 256 : (aAlpha >> 8);
    const TInt ox = aCx - dw / 2, oy = aCy - dh / 2;
    for (TInt y = y0; y < y1; ++y)
        {
        TInt v = (TInt)(((s64)(y - oy) * inv));
        TInt vy = v >> 16, fy = (v >> 8) & 255;
        if (vy < 0 || vy >= aI.h) continue;
        const TInt vy1 = vy + 1 < aI.h ? vy + 1 : vy;
        const TInt ify = 256 - fy;
        const TUint32* r0 = aI.argb + vy * aI.w;
        const TUint32* r1 = aI.argb + vy1 * aI.w;
        TUint16* d = aFb16 + y * aFbW + x0;
        for (TInt x = x0; x < x1; ++x, ++d)
            {
            TInt u = (TInt)(((s64)(x - ox) * inv));
            TInt ux = u >> 16;
            if (ux < 0 || ux >= aI.w) continue;
            const TInt ux1 = ux + 1 < aI.w ? ux + 1 : ux;
            const TUint32 p00 = r0[ux], p10 = r0[ux1], p01 = r1[ux], p11 = r1[ux1];
            if (((p00 | p10 | p01 | p11) & 0xFF000000u) == 0u) continue;
            const TInt fx = (u >> 8) & 255, ifx = 256 - fx;
            const TInt topA = (TInt)(p00 >> 24) * ifx + (TInt)(p10 >> 24) * fx;
            const TInt botA = (TInt)(p01 >> 24) * ifx + (TInt)(p11 >> 24) * fx;
            const TInt sa = (topA * ify + botA * fy) >> 16;
            const TInt a = (sa * A) >> 8;
            if (a <= 0) continue;
            const TInt sr = (((TInt)((p00 >> 16) & 255) * ifx + (TInt)((p10 >> 16) & 255) * fx) * ify +
                             ((TInt)((p01 >> 16) & 255) * ifx + (TInt)((p11 >> 16) & 255) * fx) * fy) >> 16;
            const TInt sg = (((TInt)((p00 >> 8) & 255)  * ifx + (TInt)((p10 >> 8) & 255)  * fx) * ify +
                             ((TInt)((p01 >> 8) & 255)  * ifx + (TInt)((p11 >> 8) & 255)  * fx) * fy) >> 16;
            const TInt sb = (((TInt)(p00 & 255)         * ifx + (TInt)(p10 & 255)         * fx) * ify +
                             ((TInt)(p01 & 255)         * ifx + (TInt)(p11 & 255)         * fx) * fy) >> 16;
            const TUint32 dp = *d;
            TInt dr = (TInt)((dp >> 8) & 0xF8u); dr |= (dr >> 5);
            TInt dg = (TInt)((dp >> 3) & 0xFCu); dg |= (dg >> 6);
            TInt db = (TInt)((dp << 3) & 0xF8u); db |= (db >> 5);
            const TInt r = dr + (((sr - dr) * a) >> 8);
            const TInt g = dg + (((sg - dg) * a) >> 8);
            const TInt b = db + (((sb - db) * a) >> 8);
            *d = Pack565((TUint32)r, (TUint32)g, (TUint32)b);
            }
        }
    }

void CBruceContainer::DrawTexts16(TUint16* aFb16)
    {
    if (!iGTok) return;
    const TBool isPort = (iRenderW < 320);
    const TInt scMul = (iRenderW == 320) ? 43691 : ((43691 * iRenderW) / 320);
    for (TInt q = 0; q < iNTxt; ++q)
        {
        const TInt id = iTxtId[q];
        if (id < 0 || id >= iGT.nAnim) continue;
        TInt img, size, x, y, al;
        if (!BG_Eval(&iGT, id, iSimMs - iTxtT[q], &img, &size, &x, &y, &al)) continue;
        TInt cx = (TInt)(((s64)x * iRenderW) >> 16);
        const TInt cy = (TInt)(((s64)y * iRenderH) >> 16);
        const TInt sc = (TInt)(((s64)size * scMul) >> 16);
        if (isPort && sc > 0 && img >= 0 && img < iGT.nImg)
            {
            const TInt dw = (TInt)(((s64)iGT.img[img].w * sc) >> 16);
            if (dw + 4 <= iRenderW)
                {
                const TInt minCx = (dw >> 1) + 2, maxCx = iRenderW - (dw >> 1) - 2;
                if (cx < minCx) cx = minCx;
                else if (cx > maxCx) cx = maxCx;
                }
            }
        BlitScaled16(aFb16, iRenderW, iRenderH, iGT.img[img], cx, cy, sc, al);
        }
    }

void CBruceContainer::DrawHud16(TUint16* aFb16)
    {
    if (iActiveReq.isAttract || !IsFightHudVisible(iBF)) return;
    if (!iFightOk || iHudCount < 7) return;

    const TBool isPort = (iRenderW < 320);
    const TBool hasPack = (iHudPack != NULL);
    THudImg im[7];
    for (TInt k = 0; k < 7; ++k)
        {
        const TBool hasSc = (iHudDrawW[k] > 0);
        im[k].x = hasSc ? iHudDrawX[k] : iHudTab[k].x;
        im[k].y = iHudTab[k].y;
        im[k].w = hasSc ? iHudDrawW[k] : iHudTab[k].w;
        im[k].h = iHudTab[k].h;
        im[k].px = (isPort && iHudScaled32 && iHudScaled32Off[k] >= 0) ? (iHudScaled32 + iHudScaled32Off[k]) : iHudTab[k].px;
        }
    THudImg& orL = im[5];
    THudImg& orR = im[6];

    if (hasPack && iHudPackOff[0] >= 0)
        {
        BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[0], iHudSpan0[0], iHudSpan1[0],
                            im[0].x, im[0].y, im[0].w, im[0].h, 0, im[0].w);
        }
    else if (im[0].h <= 64)
        {
        for (TInt y = 0; y < im[0].h; ++y)
            {
            TInt x0 = iHud0Span0[y], x1 = iHud0Span1[y];
            if (x0 < x1) BlitHudRow16(aFb16, iRenderW, iRenderH, im[0].px + y * im[0].w, im[0].x, im[0].y + y, x0, x1);
            }
        }
    else BlitHud16(aFb16, iRenderW, iRenderH, im[0], 0, im[0].w);

    TInt v = orL.w * iHudOr[0] / (100 * 256);
    if (hasPack && iHudPackOff[5] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[5], iHudSpan0[5], iHudSpan1[5], orL.x, orL.y, orL.w, orL.h, orL.w - v, orL.w);
    else BlitHud16(aFb16, iRenderW, iRenderH, orL, orL.w - v, orL.w);
    v = orR.w * iHudOr[1] / (100 * 256);
    if (hasPack && iHudPackOff[6] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[6], iHudSpan0[6], iHudSpan1[6], orR.x, orR.y, orR.w, orR.h, 0, v);
    else BlitHud16(aFb16, iRenderW, iRenderH, orR, 0, v);
    v = im[1].w * iHudLife[0] / (100 * 256);
    if (hasPack && iHudPackOff[1] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[1], iHudSpan0[1], iHudSpan1[1], im[1].x, im[1].y, im[1].w, im[1].h, im[1].w - v, im[1].w);
    else BlitHud16(aFb16, iRenderW, iRenderH, im[1], im[1].w - v, im[1].w);
    v = im[2].w * iHudLife[1] / (100 * 256);
    if (hasPack && iHudPackOff[2] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[2], iHudSpan0[2], iHudSpan1[2], im[2].x, im[2].y, im[2].w, im[2].h, 0, v);
    else BlitHud16(aFb16, iRenderW, iRenderH, im[2], 0, v);
    v = im[3].w * iHudRage[0] / (100 * 256);
    if (hasPack && iHudPackOff[3] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[3], iHudSpan0[3], iHudSpan1[3], im[3].x, im[3].y, im[3].w, im[3].h, 0, v);
    else BlitHud16(aFb16, iRenderW, iRenderH, im[3], 0, v);
    v = im[4].w * iHudRage[1] / (100 * 256);
    if (hasPack && iHudPackOff[4] >= 0) BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[4], iHudSpan0[4], iHudSpan1[4], im[4].x, im[4].y, im[4].w, im[4].h, im[4].w - v, im[4].w);
    else BlitHud16(aFb16, iRenderW, iRenderH, im[4], im[4].w - v, im[4].w);

    if (!iBF.mCfg.infinite && iHudCount > 8)
        {
        THudImg dotRed, dotYel;
        dotRed.x = iHudTab[7].x; dotRed.y = iHudTab[7].y; dotRed.w = iHudTab[7].w; dotRed.h = iHudTab[7].h; dotRed.px = iHudTab[7].px;
        dotYel.x = iHudTab[8].x; dotYel.y = iHudTab[8].y; dotYel.w = iHudTab[8].w; dotYel.h = iHudTab[8].h; dotYel.px = iHudTab[8].px;
        for (TInt p = 0; p < 2; ++p)
            for (TInt k = 0; k < iBF.mCfg.toWin; ++k)
                {
                const TInt di = (iBF.mWins[p] > k) ? 8 : 7;
                const TInt dy = 32 * 2 / 3;
                const TInt dx320 = ((p ? 280 + 20 * k : 185 - 20 * k) * 2) / 3;
                const TInt dx = isPort ? (p ? (137 + 12 * k) : (92 - 12 * k)) : dx320;
                if (hasPack && iHudPackOff[di] >= 0)
                    BlitHud16PackedSpan(aFb16, iRenderW, iRenderH, iHudPack + iHudPackOff[di], iHudSpan0[di], iHudSpan1[di], dx, dy, iHudTab[di].w, iHudTab[di].h, 0, iHudTab[di].w);
                else
                    { THudImg d = (di == 8) ? dotYel : dotRed; d.y = dy; d.x = dx; BlitHud16(aFb16, iRenderW, iRenderH, d, 0, d.w); }
                }
        }
    // Dynamic 3-slot single-word packed HUD cache for P1/P2 nameplates (slots 0,1) and clock (slot 2) -> 1 LDR/px!
    const TBool hasDyn = (iHudDynPack != NULL);
    TInt dynIds[3] = { -1, -1, -1 };
    dynIds[0] = 118 + KListIdx[iCharIdx[0]];
    dynIds[1] = 118 + 15 + KListIdx[iCharIdx[1]];
    if (iBF.mActive && iBF.mState >= BM_READY)
        {
        const TInt sec = iBF.mState >= BM_FIGHT ? iBF.mTimeLeft : iBF.mCfg.timeSec;
        dynIds[2] = iBF.mCfg.timeSec == 0 ? 117 : 17 + (sec < 0 ? 0 : sec > 99 ? 99 : sec);
        }
    for (TInt sl = 0; sl < 3; ++sl)
        {
        const TInt id = dynIds[sl];
        if (id < 0) continue;
        THudImg imd;
        TBool ok = EFalse;
        if (id < iHudCount)
            { imd.x = iHudTab[id].x; imd.y = iHudTab[id].y; imd.w = iHudTab[id].w; imd.h = iHudTab[id].h; imd.px = iHudTab[id].px; ok = ETrue; }
        else ok = HudImage(iHud, id, imd);
        if (!ok) continue;
        if (isPort)
            {
            if (sl == 0)      imd.x = 5;
            else if (sl == 1) imd.x = iRenderW - imd.w - 5;
            else              imd.x = (iRenderW - imd.w) >> 1;
            }
        if (hasDyn && imd.h <= 48 && (imd.w * imd.h) <= KHudDynMaxPx)
            {
            TUint32* pk = iHudDynPack + sl * KHudDynMaxPx;
            if (iHudDynId[sl] != id)
                {
                for (TInt y = 0; y < imd.h; ++y)
                    {
                    const TUint32* row = imd.px + y * imd.w;
                    TUint32* dst = pk + y * imd.w;
                    TInt x0 = imd.w, x1 = 0;
                    for (TInt x = 0; x < imd.w; ++x)
                        {
                        TUint32 c = row[x];
                        TUint32 a5 = c >> 27;
                        if (a5)
                            {
                            TUint32 c565 = ((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu);
                            dst[x] = (a5 << 16) | c565;
                            if (x < x0) x0 = x;
                            x1 = x + 1;
                            }
                        else dst[x] = 0u;
                        }
                    iHudDynSpan0[sl][y] = (TInt16)x0;
                    iHudDynSpan1[sl][y] = (TInt16)x1;
                    }
                iHudDynId[sl] = id;
                }
            for (TInt y = 0; y < imd.h; ++y)
                {
                TInt x0 = iHudDynSpan0[sl][y], x1 = iHudDynSpan1[sl][y];
                if (x0 < x1) BlitHudRow16Fast(aFb16, iRenderW, iRenderH, pk + y * imd.w, imd.x, imd.y + y, x0, x1);
                }
            }
        else
            {
            BlitHud16(aFb16, iRenderW, iRenderH, imd, 0, imd.w);
            }
        }
    DrawTexts16(aFb16);
    }

void CBruceContainer::Present16(TUint8* aDst, TInt aMode, TInt aPitch)
    {
    const TUint16* src = (const TUint16*)iFb;
    const TBool is32 = (aMode == EColor16MU || aMode == EColor16MA || aMode == EColor16MAP);
    const TInt dstH = (iDispH > 0) ? iDispH : iRenderH;
    const TInt dstW = (iDispW > 0) ? iDispW : iRenderW;

    if (iBlitMode == EBlit1to1)
        {
        TInt maxH = dstH;
        if (maxH > iRenderH) maxH = iRenderH;
        if (aMode == EColor64K)
            {
            TInt maxW = aPitch >> 1;
            if (maxW > iRenderW) maxW = iRenderW;
            if (aPitch == iRenderW * 2 && maxW == iRenderW)
                {
                Mem::Copy(aDst, src, iRenderW * maxH * 2);
                }
            else
                {
                for (TInt y = 0; y < maxH; ++y)
                    {
                    Mem::Copy(aDst + y * aPitch, src, maxW * 2);
                    src += iRenderW;
                    }
                }
            }
        else if (is32)
            {
            TInt maxW = aPitch >> 2;
            if (maxW > iRenderW) maxW = iRenderW;
#ifdef BL_HAS_ARMV6_PRESENT16
            if (aMode == EColor16MU && aPitch == iRenderW * 4 && maxW == iRenderW && maxH > 0 && ((iRenderW & 7) == 0) &&
                ((((unsigned long)aDst) & 3u) == 0u) && ((((unsigned long)src) & 3u) == 0u))
                {
                BlitFrame565To16MU_ARM((TUint32*)aDst, src, (maxH * iRenderW) >> 3);
                return;
                }
#endif
            InitLut565();
            const TUint32* lo = g_lut565;
            const TUint32* hi = g_lut565 + 256;
            const TInt quads = maxW >> 2;
            for (TInt y = 0; y < maxH; ++y)
                {
                TUint32* d = (TUint32*)(aDst + y * aPitch);
                TInt x = 0;
#ifdef BL_HAS_ARMV6_PRESENT16
                if (aMode == EColor16MU && quads > 0 && ((((unsigned long)d) & 3u) == 0u) && ((((unsigned long)src) & 3u) == 0u))
                    {
                    BlitRow565To16MU_ARM(d, src, quads);
                    x = quads << 2;
                    d += x;
                    }
                else
#endif
                    {
                    const TUint32* s32 = (const TUint32*)src;
                    for (TInt i = 0; i < quads; ++i)
                        {
                        TUint32 p0 = s32[0], p1 = s32[1];
                        s32 += 2;
                        d[0] = lo[p0 & 255u] | hi[(p0 >> 8) & 255u];
                        d[1] = lo[(p0 >> 16) & 255u] | hi[p0 >> 24];
                        d[2] = lo[p1 & 255u] | hi[(p1 >> 8) & 255u];
                        d[3] = lo[(p1 >> 16) & 255u] | hi[p1 >> 24];
                        d += 4;
                        }
                    x = quads << 2;
                    }
                for (; x < maxW; ++x)
                    {
                    TUint32 c = src[x];
                    *d++ = lo[c & 255u] | hi[c >> 8];
                    }
                src += iRenderW;
                }
            }
        return;
        }

    if (iBlitMode == EBlit2x)
        {
        const TInt srcH = iRenderH, srcW = iRenderW;
        if (is32)
            {
            TInt maxSW = (aPitch >> 2) >> 1;
            if (maxSW > srcW) maxSW = srcW;
            const TInt pairs = maxSW >> 1;
#ifdef BL_HAS_ARMV6_PRESENT16
            const TBool canArm = (pairs > 0 && ((((unsigned long)aDst) & 3u) == 0u) && ((aPitch & 3) == 0) && ((((unsigned long)src) & 3u) == 0u));
            if (canArm)
                {
                for (TInt y = 0; y < srcH; ++y)
                    {
                    TUint32* d0 = (TUint32*)(aDst + (y * 2) * aPitch);
                    TUint32* d1 = (TUint32*)(aDst + (y * 2 + 1) * aPitch);
                    BlitRow565To16MU_2x_ARM(d0, d1, src + y * srcW, pairs);
                    if (maxSW & 1)
                        {
                        TUint32 p = Unpack565(src[y * srcW + maxSW - 1]);
                        d0[(maxSW - 1) * 2] = p; d0[(maxSW - 1) * 2 + 1] = p;
                        d1[(maxSW - 1) * 2] = p; d1[(maxSW - 1) * 2 + 1] = p;
                        }
                    }
                return;
                }
#endif
            InitLut565();
            const TUint32* lo = g_lut565;
            const TUint32* hi = g_lut565 + 256;
            for (TInt y = 0; y < srcH; ++y)
                {
                TUint32* d0 = (TUint32*)(aDst + (y * 2) * aPitch);
                TUint32* d1 = (TUint32*)(aDst + (y * 2 + 1) * aPitch);
                const TUint16* s = src + y * srcW;
                for (TInt x = 0; x < maxSW; ++x)
                    {
                    TUint32 c = s[x];
                    TUint32 p = lo[c & 255u] | hi[c >> 8];
                    d0[0] = p; d0[1] = p; d0 += 2;
                    d1[0] = p; d1[1] = p; d1 += 2;
                    }
                }
            }
        else if (aMode == EColor64K)
            {
            TInt maxSW = (aPitch >> 1) >> 1;
            if (maxSW > srcW) maxSW = srcW;
            const TBool aligned = ((((unsigned long)aDst) & 3u) == 0u) && ((aPitch & 3) == 0);
            for (TInt y = 0; y < srcH; ++y)
                {
                const TUint16* s = src + y * srcW;
                if (aligned)
                    {
                    TUint32* d0 = (TUint32*)(aDst + (y * 2) * aPitch);
                    TUint32* d1 = (TUint32*)(aDst + (y * 2 + 1) * aPitch);
                    for (TInt x = 0; x < maxSW; ++x)
                        {
                        TUint32 c = s[x];
                        TUint32 cc = c | (c << 16);
                        d0[x] = cc; d1[x] = cc;
                        }
                    }
                else
                    {
                    TUint16* d0 = (TUint16*)(aDst + (y * 2) * aPitch);
                    TUint16* d1 = (TUint16*)(aDst + (y * 2 + 1) * aPitch);
                    for (TInt x = 0; x < maxSW; ++x)
                        {
                        TUint16 c = s[x];
                        d0[x * 2] = c; d0[x * 2 + 1] = c;
                        d1[x * 2] = c; d1[x * 2 + 1] = c;
                        }
                    }
                }
            }
        return;
        }

    // EBlitLut: zero-division precomputed xMap/yMap upscale for any screen geometry
    if (!iBlitXMap || !iBlitYMap) return;
    if (aMode == EColor64K)
        {
        TInt maxW = aPitch >> 1;
        if (maxW > dstW) maxW = dstW;
        for (TInt y = 0; y < dstH; ++y)
            {
            const TUint16* srow = src + (TInt)iBlitYMap[y] * iRenderW;
            TUint16* d = (TUint16*)(aDst + y * aPitch);
            for (TInt x = 0; x < maxW; ++x) d[x] = srow[iBlitXMap[x]];
            }
        }
    else if (is32)
        {
        InitLut565();
        const TUint32* lo = g_lut565;
        const TUint32* hi = g_lut565 + 256;
        TInt maxW = aPitch >> 2;
        if (maxW > dstW) maxW = dstW;
        for (TInt y = 0; y < dstH; ++y)
            {
            const TUint16* srow = src + (TInt)iBlitYMap[y] * iRenderW;
            TUint32* d = (TUint32*)(aDst + y * aPitch);
            for (TInt x = 0; x < maxW; ++x)
                {
                TUint32 c = srow[iBlitXMap[x]];
                d[x] = lo[c & 255u] | hi[c >> 8];
                }
            }
        }
    }
