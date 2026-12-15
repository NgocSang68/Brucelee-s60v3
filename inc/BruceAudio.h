// BruceAudio.h - sound output (v0.10): software mixer engine/bl4audio + CMdaAudioOutputStream.  Mono 16-bit PCM, mixed at KRate.
#ifndef BRUCEAUDIO_H
#define BRUCEAUDIO_H
#include <e32base.h>
#include <f32file.h>
#include <MdaAudioOutputStream.h>
#if defined(__has_include)
# if __has_include(<mda/common/audio.h>)
#  include <mda/common/audio.h>     // TMdaAudioDataSettings (the S60 3rd FP2 build log showed MdaAudioOutputStream.h alone does not declare it)
# endif
# if __has_include(<mmf/common/mmffourcc.h>)
#  include <mmf/common/mmffourcc.h> // KMMFFourCCCodePCM16
# endif
#endif
#include "bl4audio.h"

class CBruceAudio : public CBase, public MMdaAudioOutputStreamCallback
    {
public:
    static CBruceAudio* NewL();
    ~CBruceAudio();
    TInt LoadBank();                                       // data\sfx.bsnd: directory only (PCM is read per sound)
    void SetNeeded(const TUint8* aMask, TInt aBytes);      // keep exactly these sounds in memory (+ the permanent menu ones); loads/frees as needed
    void SetVolumes(TInt aSfxVol256, TInt aMusVol256);     // live mixer volume (0..256 each)
    void SetMasterVolumeStep(TInt aStep0to10);             // hardware output stream volume (0..10, side rocker)
    TInt MasterVolumeStep() const { return iHwVolStep; }
    void Play(TInt aSid, TInt aVol256);                    // one-shot (commentator / non-slot fight sounds)
    void PlayFighter(TInt aSlot, TInt aSid, TInt aVol256); // fighter SFX/voice (cuts prior vocal track on same fighter slot!)
    void StopFighterVoice(TInt aSlot);                     // stops lingering vocal shout when fighter is KO'd or interrupted
    static TBool IsVoiceSid(TInt aSid);                    // authentic KDF1 is_voice table (used for hit-interrupt voice cutting)
    void PlayMenuSfx(TInt aSid);                           // lazy-loads & plays a GUI menu SFX (kept pinned)
    void SetFightSfxPaused(TBool aPaused);                 // CFXManager::PauseSounds/ResumeSounds for Pause & Dev Menu (keeps UI SFX alive!)
    void StopFightSfx();                                   // stops lingering combat/voice SFX on round/match reset or abort
    void PlayMusic(const char* aFile);                     // looped stream from mus\<file>[.wav]; NULL stops
    void StopAll();
    void Pump();                                           // call every frame: keeps the output stream fed
    void SetPaused(TBool aPaused);
    TBool Ready() const { return iReady; }
    TBool Stereo() const { return iStereo; }
    TBool BankOk() const { return iBankOk; }
    TBool MusOk() const { return iMusOk; }
    TInt  Underruns() const { return iUnder; }
    TInt  Rate() const { return iRate; }
    TInt  LastErr() const { return iLastErr; }
    TInt  ModeIdx() const { return iModeTry; }
    // MMdaAudioOutputStreamCallback
    void MaoscOpenComplete(TInt aError);
    void MaoscBufferCopied(TInt aError, const TDesC8& aBuffer);
    void MaoscPlayComplete(TInt aError);
private:
    CBruceAudio() : iStream(NULL) {}
    void ConstructL();
    void OpenStream();
    void ApplyHwVolume();
    void Feed();
    TInt LoadSound(TInt aSid);
    static TInt MusRead(void* aUser, TUint8* aDst, TInt aBytes);
    static void MusRewind(void* aUser);
private:
    enum { KChunk = 2048, KBufs = 3, KMaxSnd = 256 };      // 3 x 2048 = 4096 B exact DevSound-aligned buffers (384 ms @ 16 kHz, 128 ms crisp SFX latency, 0 split IPC copies!)
    CMdaAudioOutputStream* iStream;
    TMdaAudioDataSettings iSettings;
    BAMixer iMix;
    TBool iReady, iOpening, iPaused, iStereo;
    TInt iRate, iModeTry, iOpenKind, iLastErr, iOut, iUnder, iNeedPump, iHwVolStep;
    TUint8* iBuf[KBufs]; TBool iBufBusy[KBufs]; TPtr8* iBufPtr[KBufs];     // TPtr8 has no default constructor: allocated in ConstructL
    RFs iFs; RFile iBankF; TBool iBankOk;
    TInt iNSnd, iBankRate; TUint32 iOffDir, iOffPcm;
    TUint8* iDir;                                          // BSND directory (n x 72 bytes)
    TInt16* iPcm[KMaxSnd];
    TUint8 iKeep[KMaxSnd / 8 + 1];
    RFile iMusF; TBool iMusOk; TInt iMusPos, iMusStart, iMusLen;
    };
#endif
