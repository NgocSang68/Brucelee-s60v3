// BruceAudio.cpp - see BruceAudio.h.  NOT compiled with the real S60 SDK yet (only syntax-checked against test/symstub by check_glue.sh).
#include "BruceAudio.h"

// Native 16 kHz output: exact 1:1 with all 16 kHz music WAVs + exact 2:1 with 32 kHz SFX (zero resampling, -27.5% samples & >2x fewer DevSound IRQs!)
static TInt KRates[3] = { 16000, 22050, 32000 };
static TInt RateConst(TInt aRate)
    {
    switch (aRate) { case 32000: return TMdaAudioDataSettings::ESampleRate32000Hz; case 22050: return TMdaAudioDataSettings::ESampleRate22050Hz; default: return TMdaAudioDataSettings::ESampleRate16000Hz; }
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
    iStream = NULL; iReady = EFalse; iOpening = EFalse; iPaused = EFalse; iRateTry = 0; iRate = KRates[0]; iOut = 0; iUnder = 0; iNeedPump = 0; iHwVolStep = 10; iBankOk = EFalse; iNSnd = 0; iDir = NULL; iMusOk = EFalse; iMusPos = iMusStart = iMusLen = 0;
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
    TRAPD(err, iStream = CMdaAudioOutputStream::NewL(*this));
    if (err != KErrNone) { iStream = NULL; return; }
    iOpening = ETrue; iStream->Open(&iSettings);
    }
void CBruceAudio::ApplyHwVolume()
    {
    if (!iStream || !iReady) return;
    TInt mv = iStream->MaxVolume();
    if (mv < 0) mv = 0;
    TInt v = (iHwVolStep <= 0) ? 0 : ((iHwVolStep >= 10) ? mv : ((mv * iHwVolStep + 5) / 10));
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
    if (aError == KErrNone)
        {
        TRAPD(e, iStream->SetAudioPropertiesL(RateConst(iRate), TMdaAudioDataSettings::EChannelsMono));
        if (e == KErrNone) { iReady = ETrue; ApplyHwVolume(); iStream->SetPriority(EMdaPriorityNormal, EMdaPriorityPreferenceTime); BA_SetRate(&iMix, iRate); Feed(); return; }
        }
    if (iRateTry < 2) { ++iRateTry; iRate = KRates[iRateTry]; iNeedPump = 1; }      // rate not supported: retry the stream with a lower one (re-opened from Pump)
    }
void CBruceAudio::MaoscBufferCopied(TInt aError, const TDesC8& aBuffer)
    {
    for (TInt i = 0; i < KBufs; ++i) if (iBuf[i] == aBuffer.Ptr()) { iBufBusy[i] = EFalse; if (iOut > 0) --iOut; }
    if (aError == KErrNone && !iPaused) { if (iOut == 0) ++iUnder; Feed(); }
    }
void CBruceAudio::MaoscPlayComplete(TInt)
    {
    iReady = EFalse;
    iOut = 0;
    for (TInt i = 0; i < KBufs; ++i) iBufBusy[i] = EFalse;
    if (!iPaused) iNeedPump = 1;
    }
void CBruceAudio::Feed()
    {
    if (!iReady || iPaused) return;
    while (iOut < KBufs)
        {
        TInt k = -1; for (TInt i = 0; i < KBufs; ++i) if (!iBufBusy[i]) { k = i; break; }
        if (k < 0) return;
        BA_Render(&iMix, (s16*)iBuf[k], KChunk);
        iBufPtr[k]->SetLength(KChunk * 2);
        TRAPD(e, iStream->WriteL(*iBufPtr[k]));
        if (e != KErrNone) return;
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
