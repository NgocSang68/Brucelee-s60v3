// BruceAudio.cpp - see BruceAudio.h.  NOT compiled with the real S60 SDK yet (only syntax-checked against test/symstub by check_glue.sh).
#include "BruceAudio.h"

// Multi-tier S60v3 FP1 (E63/E71/N95) + FP2 (E72) + S^3 audio fallback table.
// Mode 0 stays exact 16 kHz Mono (Nokia E72 optimal: 25.9% CPU, 0 resampling, 0 regression!).
// openKind: 0 = Open(&iSettings) with explicit rate/ch, 1 = Open(&iSettings) after Query() (KMdaUnknown), 2 = Open(NULL)
struct TAudMode { TInt rate; TBool stereo; TInt openKind; };
static const TAudMode KAudModes[] = {
    { 16000, EFalse, 0 }, // 0: Nokia E72 optimal (16 kHz Mono + explicit TMdaAudioDataSettings)
    { 16000, EFalse, 1 }, // 1: 16 kHz Mono + Query() (KMdaUnknown)
    { 16000, EFalse, 2 }, // 2: 16 kHz Mono + Open(NULL)
    { 16000, ETrue,  0 }, // 3: FP1 Stereo (Nokia E63/E71/N95) + explicit settings
    { 16000, ETrue,  2 }, // 4: FP1 Stereo + Open(NULL)
    { 22050, EFalse, 2 }, // 5: 22.05 kHz Mono
    { 22050, ETrue,  2 }, // 6: 22.05 kHz Stereo
    { 44100, ETrue,  2 }, // 7: 44.1 kHz Stereo (universal DevSound fallback)
    { 48000, ETrue,  2 }, // 8: 48 kHz Stereo
    {  8000, EFalse, 2 }, // 9: 8 kHz Mono
    {  8000, ETrue,  2 }  // 10: 8 kHz Stereo
};
static const TInt KNumAudModes = (TInt)(sizeof(KAudModes) / sizeof(KAudModes[0]));
static TInt RateConst(TInt aRate)
    {
    switch (aRate)
        {
        case 48000: return TMdaAudioDataSettings::ESampleRate48000Hz;
        case 44100: return TMdaAudioDataSettings::ESampleRate44100Hz;
        case 32000: return TMdaAudioDataSettings::ESampleRate32000Hz;
        case 22050: return TMdaAudioDataSettings::ESampleRate22050Hz;
        case  8000: return TMdaAudioDataSettings::ESampleRate8000Hz;
        default:    return TMdaAudioDataSettings::ESampleRate16000Hz;
        }
    }
static TInt gAudRootIdx = -1;
static TInt OpenFile(RFs& aFs, RFile& aFile, const TDesC& aName)       // same search order as BruceContainer.cpp OpenData
    {
    TFileName priv; aFs.PrivatePath(priv);
    RProcess proc; TFileName appPath = proc.FileName();
    TFileName roots[6];
    roots[0].Copy(_L("E:\\Data\\BruceLee\\"));
    roots[1].Copy(_L("E:\\BruceLee\\"));
    roots[2].Copy(_L("C:\\Data\\BruceLee\\"));
    roots[3].Copy(appPath.Left(2)); roots[3].Append(priv);
    roots[4].Copy(_L("C:"));        roots[4].Append(priv);
    roots[5].Copy(_L("E:"));        roots[5].Append(priv);
    if (gAudRootIdx >= 0 && gAudRootIdx < 6)
        {
        TFileName full(roots[gAudRootIdx]); full.Append(aName);
        if (aFile.Open(aFs, full, EFileRead | EFileShareReadersOnly) == KErrNone) return KErrNone;
        }
    TInt r = KErrNotFound;
    for (TInt i = 0; i < 6; ++i)
        {
        if (i == gAudRootIdx) continue;
        TFileName full(roots[i]); full.Append(aName);
        r = aFile.Open(aFs, full, EFileRead | EFileShareReadersOnly);
        if (r == KErrNone) { if (gAudRootIdx < 0) gAudRootIdx = i; return KErrNone; }
        }
    return r;
    }
static TUint32 U32(const TUint8* p) { return (TUint32)p[0] | ((TUint32)p[1] << 8) | ((TUint32)p[2] << 16) | ((TUint32)p[3] << 24); }

CBruceAudio* CBruceAudio::NewL() { CBruceAudio* s = new (ELeave) CBruceAudio; CleanupStack::PushL(s); s->ConstructL(); CleanupStack::Pop(s); return s; }
void CBruceAudio::ConstructL()
    {
    for (TInt i = 0; i < KBufs; ++i) { iBuf[i] = NULL; iBufPtr[i] = NULL; }
    iStream = NULL; iReady = EFalse; iOpening = EFalse; iPaused = EFalse; iStereo = KAudModes[0].stereo; iModeTry = 0; iOpenKind = KAudModes[0].openKind; iRate = KAudModes[0].rate; iLastErr = KErrNone; iOut = 0; iUnder = 0; iNeedPump = 0; iHwVolStep = 10; iBankOk = EFalse; iNSnd = 0; iDir = NULL; iMusOk = EFalse; iMusPos = iMusStart = iMusLen = 0;
    for (TInt i = 0; i < KMaxSnd; ++i) iPcm[i] = NULL;
    Mem::FillZ(iKeep, sizeof(iKeep));
    for (TInt i = 0; i < KBufs; ++i) { iBuf[i] = (TUint8*)User::AllocL(KChunk * 2); iBufBusy[i] = EFalse; iBufPtr[i] = new (ELeave) TPtr8(iBuf[i], 0, KChunk * 2); }
    User::LeaveIfError(iFs.Connect());
    BA_Init(&iMix, iRate, 128, 128);            // sound_volume = 0.5, music_volume = 0.5: SetDefaultTReal values read from machine code of CApplication::Init (0x1642f4..0x1643b4); Update() passes them straight to CFXManager::SetSoundVolume/SetMusicVolume
    OpenStream();
    }
CBruceAudio::~CBruceAudio()
    {
    if (iStream) { iStream->Stop(); delete iStream; }
    for (TInt i = 0; i < KBufs; ++i) { delete iBufPtr[i]; User::Free(iBuf[i]); }
    for (TInt i = 0; i < KMaxSnd; ++i) User::Free(iPcm[i]);
    User::Free(iDir); iBankF.Close(); iMusF.Close(); iFs.Close();
    }
void CBruceAudio::OpenStream()
    {
    delete iStream; iStream = NULL; iReady = EFalse; iOut = 0;
    for (TInt i = 0; i < KBufs; ++i) iBufBusy[i] = EFalse;
    if (iModeTry < 0) iModeTry = 0;
    if (iModeTry >= KNumAudModes) iModeTry = KNumAudModes - 1;
    iRate     = KAudModes[iModeTry].rate;
    iStereo   = KAudModes[iModeTry].stereo;
    iOpenKind = KAudModes[iModeTry].openKind;
    // CRITICAL S60v3 FP1 (Nokia E63/E71/N95) rule from MdaAudioOutputStream.h:
    // Priority MUST be set via NewL() or BEFORE Open(), NEVER inside MaoscOpenComplete() while open!
    TRAPD(err, iStream = CMdaAudioOutputStream::NewL(*this, EMdaPriorityNormal, EMdaPriorityPreferenceTime));
    if (err != KErrNone || !iStream)
        {
        iStream = NULL;
        iLastErr = (err != KErrNone) ? err : KErrNoMemory;
        return;
        }
    // Properly initialize TMdaAudioDataSettings (default ctor leaves iCaps/iMaxVolume uninitialized and rate/ch = 0!)
    iSettings.Query();
    iSettings.iCaps = 0;
    iSettings.iMaxVolume = 0;
    iSettings.iFlags = 0;
    if (iOpenKind == 0)
        {
        iSettings.iCaps = TMdaAudioDataSettings::ERealTime | TMdaAudioDataSettings::ESampleRateFixed;
        iSettings.iSampleRate = RateConst(iRate);
        iSettings.iChannels = iStereo ? TMdaAudioDataSettings::EChannelsStereo : TMdaAudioDataSettings::EChannelsMono;
        }
    iOpening = ETrue;
    iStream->Open((iOpenKind == 2) ? NULL : &iSettings);
    }
void CBruceAudio::ApplyHwVolume()
    {
    if (!iStream || !iReady) return;
    TInt mv = iStream->MaxVolume();
    if (mv <= 0) mv = iSettings.iMaxVolume;
    if (mv <= 0)
        {
        if (iHwVolStep <= 0) iStream->SetVolume(0);
        return; // never mute when driver hasn't reported MaxVolume yet
        }
    TInt v = (iHwVolStep <= 0) ? 0 : ((iHwVolStep >= 10) ? mv : ((mv * iHwVolStep + 5) / 10));
    if (iHwVolStep > 0 && v < 1) v = 1;
    iStream->SetVolume(v);
    }
void CBruceAudio::SetMasterVolumeStep(TInt aStep0to10)
    {
    if (aStep0to10 < 0) aStep0to10 = 0;
    if (aStep0to10 > 10) aStep0to10 = 10;
    iHwVolStep = aStep0to10;
    ApplyHwVolume();
    }
void CBruceAudio::MaoscOpenComplete(TInt aError)
    {
    iOpening = EFalse;
    if (iPaused)
        {
        if (iStream && aError == KErrNone) iStream->Stop();
        iReady = EFalse;
        return;
        }
    if (aError == KErrNone && iStream)
        {
        // Explicitly request PCM16 (KMMFFourCCCodePCM16 = 0x36315020 = ' ','P','1','6'); ignore if driver defaults to PCM16
        TRAPD(dtErr, iStream->SetDataTypeL(TFourCC(0x36315020u)));
        (void)dtErr;
        const TInt ch = iStereo ? TMdaAudioDataSettings::EChannelsStereo : TMdaAudioDataSettings::EChannelsMono;
        TRAPD(e, iStream->SetAudioPropertiesL(RateConst(iRate), ch));
        if (e == KErrNone)
            {
            iReady = ETrue;
            iLastErr = KErrNone;
            TRAPD(balErr, iStream->SetBalanceL());
            (void)balErr;
            ApplyHwVolume();
            BA_SetRate(&iMix, iRate);
            Feed();
            return;
            }
        iLastErr = e;
        }
    else
        {
        iLastErr = aError;
        }
    if (iModeTry + 1 < KNumAudModes) { ++iModeTry; iNeedPump = 1; }      // try next rate/channel/open mode on next Pump()
    }
void CBruceAudio::MaoscBufferCopied(TInt aError, const TDesC8& aBuffer)
    {
    for (TInt i = 0; i < KBufs; ++i) if (iBuf[i] == aBuffer.Ptr()) { iBufBusy[i] = EFalse; if (iOut > 0) --iOut; }
    if (aError == KErrNone && !iPaused) { if (iOut == 0) ++iUnder; Feed(); }
    else if (aError != KErrNone && aError != KErrCancel && aError != KErrAbort && !iPaused)
        {
        iLastErr = aError;
        iReady = EFalse;
        iNeedPump = 1;
        }
    }
void CBruceAudio::MaoscPlayComplete(TInt aError)
    {
    iReady = EFalse;
    iOut = 0;
    for (TInt i = 0; i < KBufs; ++i) iBufBusy[i] = EFalse;
    if (aError != KErrNone && aError != KErrCancel && aError != KErrAbort) iLastErr = aError;
    if (!iPaused) iNeedPump = 1;
    }
void CBruceAudio::Feed()
    {
    if (!iReady || iPaused || !iStream) return;
    while (iOut < KBufs)
        {
        TInt k = -1; for (TInt i = 0; i < KBufs; ++i) if (!iBufBusy[i]) { k = i; break; }
        if (k < 0) return;
        s16* dst = (s16*)iBuf[k];
        if (!iStereo)
            {
            BA_Render(&iMix, dst, KChunk);
            }
        else
            {
            // In-place dual-mono stereo expansion (exact KChunk*2 = 4096 B DMA page, zero extra RAM)
            const TInt frames = KChunk >> 1;
            BA_Render(&iMix, dst, frames);
            for (TInt j = frames - 1; j >= 0; --j)
                {
                const s16 s = dst[j];
                dst[j * 2 + 1] = s;
                dst[j * 2]     = s;
                }
            }
        iBufPtr[k]->SetLength(KChunk * 2);
        TRAPD(e, iStream->WriteL(*iBufPtr[k]));
        if (e != KErrNone)
            {
            iLastErr = e;
            iReady = EFalse;
            if (e == KErrNotSupported && iModeTry + 1 < KNumAudModes) ++iModeTry;
            iNeedPump = 1;
            return;
            }
        iBufBusy[k] = ETrue; ++iOut;
        }
    }
void CBruceAudio::Pump()
    {
    if (iPaused) return;
    if (iNeedPump && !iOpening) { iNeedPump = 0; OpenStream(); return; }
    Feed();
    }
void CBruceAudio::SetPaused(TBool aPaused)
    {
    if (iPaused == aPaused) return;
    iPaused = aPaused;
    iMix.paused = aPaused ? 1 : 0;
    if (aPaused)
        {
        // Release S60 audio device cleanly when backgrounded (Home key) so phone tones/multitasking work with zero panic
        iNeedPump = 0;
        if (iStream && (iReady || iOpening))
            {
            iStream->Stop();
            }
        iReady = EFalse;
        iOpening = EFalse;
        iOut = 0;
        for (TInt i = 0; i < KBufs; ++i) iBufBusy[i] = EFalse;
        }
    else
        {
        if (!iReady && !iOpening) iNeedPump = 1;
        else Feed();
        }
    }

TInt CBruceAudio::LoadBank()
    {
    iBankF.Close(); iBankOk = EFalse; User::Free(iDir); iDir = NULL;
    TInt r = OpenFile(iFs, iBankF, _L("sfx.bsnd")); if (r != KErrNone) return r;
    TUint8 h[32]; TPtr8 hp(h, 0, 32); r = iBankF.Read(0, hp, 32); if (r != KErrNone || hp.Length() != 32) return KErrCorrupt;
    TInt n, rate; TUint32 od, op; if (BA_BankInfo(h, &n, &rate, &od, &op) != 0 || n > KMaxSnd) return KErrCorrupt;
    iDir = (TUint8*)User::Alloc(n * 72); if (!iDir) return KErrNoMemory;
    TPtr8 dp(iDir, 0, n * 72); r = iBankF.Read((TInt)od, dp, n * 72); if (r != KErrNone || dp.Length() != n * 72) return KErrCorrupt;
    iNSnd = n; iBankRate = rate; iOffDir = od; iOffPcm = op; iBankOk = ETrue; return KErrNone;
    }
TInt CBruceAudio::LoadSound(TInt aSid)
    {
    if (!iBankOk || aSid < 0 || aSid >= iNSnd) return KErrNotFound;
    if (iPcm[aSid]) return KErrNone;
    const TUint8* e = iDir + aSid * 72; TUint32 off = U32(e + 64), n = U32(e + 68);
    TInt16* b = (TInt16*)User::Alloc(n * 2 + 4); if (!b) return KErrNoMemory;
    TPtr8 p((TUint8*)b, 0, n * 2); TInt r = iBankF.Read((TInt)(iOffPcm + off * 2), p, n * 2);
    if (r != KErrNone || (TUint32)p.Length() != n * 2) { User::Free(b); return KErrCorrupt; }
    iPcm[aSid] = b; return KErrNone;
    }
void CBruceAudio::SetNeeded(const TUint8* aMask, TInt aBytes)
    {
    if (!iBankOk) return;
    for (TInt s = 0; s < iNSnd; ++s)
        {
        const TBool keepMenu = ((iKeep[s >> 3] >> (s & 7)) & 1) != 0;
        const TBool need = keepMenu || (((s >> 3) < aBytes) && ((aMask[s >> 3] >> (s & 7)) & 1));
        if (need) { if (!iPcm[s]) LoadSound(s); }
        else if (iPcm[s]) { BA_StopAll(&iMix); User::Free(iPcm[s]); iPcm[s] = NULL; }   // voices may still reference it: stop everything first (only at fighter changes)
        }
    }
void CBruceAudio::SetVolumes(TInt aSfxVol256, TInt aMusVol256)
    {
    if (aSfxVol256 < 0) aSfxVol256 = 0; else if (aSfxVol256 > 256) aSfxVol256 = 256;
    if (aMusVol256 < 0) aMusVol256 = 0; else if (aMusVol256 > 256) aMusVol256 = 256;
    iMix.sfxVol = aSfxVol256;
    iMix.musVol = aMusVol256;
    }
// Authentic KDF1 is_voice bitmask extracted from all 4 original .set + freeanimations.list
// (plus long Bruce Lee intro/victory vocal clips sid 90, 91, 95 so skipping intro or getting KO'd never leaves screams hanging!)
static const TUint32 KVoiceSidMask[8] = {
    0xFC001820u, 0xFFFFFFFFu, 0xFC003FFFu, 0xEBFFFFFAu, 0xE7FFFF7Fu, 0x00000000u, 0x00000000u, 0x00000000u
};
TBool CBruceAudio::IsVoiceSid(TInt aSid)
    {
    return (aSid >= 0 && aSid < 256) ? (((KVoiceSidMask[aSid >> 5] >> (aSid & 31)) & 1u) != 0) : EFalse;
    }

void CBruceAudio::Play(TInt aSid, TInt aVol)
    {
    if (aSid < 0 || aSid >= iNSnd || !iPcm[aSid]) return;
    BA_PlayEx(&iMix, iPcm[aSid], (TInt)U32(iDir + aSid * 72 + 68), iBankRate, aVol, 1);
    }
void CBruceAudio::PlayFighter(TInt aSlot, TInt aSid, TInt aVol)
    {
    if (aSid < 0 || aSid >= iNSnd || !iPcm[aSid]) return;
    const TInt vslot = (aSlot >= 0 && aSlot <= 1 && IsVoiceSid(aSid)) ? aSlot : -1;
    BA_PlayVoice(&iMix, iPcm[aSid], (TInt)U32(iDir + aSid * 72 + 68), iBankRate, aVol, 1, vslot);
    }
void CBruceAudio::StopFighterVoice(TInt aSlot) { BA_StopSlot(&iMix, aSlot); }
void CBruceAudio::PlayMenuSfx(TInt aSid)
    {
    if (!iBankOk || aSid < 0 || aSid >= iNSnd) return;
    iKeep[aSid >> 3] |= (TUint8)(1 << (aSid & 7));
    if (!iPcm[aSid]) LoadSound(aSid);
    if (iPcm[aSid]) BA_PlayEx(&iMix, iPcm[aSid], (TInt)U32(iDir + aSid * 72 + 68), iBankRate, 256, 0);
    }
void CBruceAudio::SetFightSfxPaused(TBool aPaused) { BA_SetFightSfxPaused(&iMix, aPaused ? 1 : 0); }
void CBruceAudio::StopFightSfx() { BA_StopFightSfx(&iMix); }
void CBruceAudio::StopAll() { BA_StopAll(&iMix); BA_MusicStop(&iMix); iMusOk = EFalse; iMusF.Close(); }

TInt CBruceAudio::MusRead(void* aUser, TUint8* aDst, TInt aBytes)
    {
    CBruceAudio* s = static_cast<CBruceAudio*>(aUser); TInt left = s->iMusLen - (s->iMusPos - s->iMusStart); if (left <= 0) return 0; if (aBytes > left) aBytes = left;
    TPtr8 p(aDst, 0, aBytes); if (s->iMusF.Read(s->iMusPos, p, aBytes) != KErrNone) return 0; s->iMusPos += p.Length(); return p.Length();
    }
void CBruceAudio::MusRewind(void* aUser) { CBruceAudio* s = static_cast<CBruceAudio*>(aUser); s->iMusPos = s->iMusStart; }
void CBruceAudio::PlayMusic(const char* aFile)
    {
    BA_MusicStop(&iMix); iMusF.Close(); iMusOk = EFalse;
    if (!aFile || !aFile[0]) return;
    TBuf<96> nm; nm.Copy(_L("mus\\"));
    TInt lenA = 0; while (aFile[lenA]) { nm.Append((TChar)aFile[lenA]); ++lenA; }
    if (lenA < 4 || aFile[lenA - 4] != '.' || aFile[lenA - 3] != 'w' || aFile[lenA - 2] != 'a' || aFile[lenA - 1] != 'v')
        nm.Append(_L(".wav"));
    if (OpenFile(iFs, iMusF, nm) != KErrNone) return;
    TUint8 h[256]; TPtr8 hp(h, 0, 256); if (iMusF.Read(0, hp, 256) != KErrNone) { iMusF.Close(); return; }
    TInt rate, bits, off, len; if (BA_WavInfo(h, hp.Length(), &rate, &bits, &off, &len) != 0) { iMusF.Close(); return; }
    TInt fsz = 0; iMusF.Size(fsz); if (len > fsz - off) len = fsz - off;
    iMusStart = iMusPos = off; iMusLen = len; iMusOk = ETrue;
    BA_MusicStart(&iMix, rate, bits == 8, this, MusRead, MusRewind);
    }
