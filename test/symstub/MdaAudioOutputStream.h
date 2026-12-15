#include "symstub.h"
struct TFourCC { TFourCC(TUint32=0){} TFourCC(TUint8,TUint8,TUint8,TUint8){} };
#define KMMFFourCCCodePCM16 0x36315020u
#define KMMFBalanceCenter 0
struct TMdaAudioDataSettings {
    enum {
        ESampleRateFixed=1, ERealTime=0x10000000,
        ESampleRate8000Hz=0x10, ESampleRate16000Hz=0x100, ESampleRate22050Hz=0x400,
        ESampleRate32000Hz=0x1000, ESampleRate44100Hz=0x4000, ESampleRate48000Hz=0x10000,
        EChannelsMono=0x02000000, EChannelsStereo=0x04000000
    };
    TInt iCaps, iMaxVolume, iSampleRate, iChannels, iVolume, iFlags;
    void Query() { iChannels = -1; iSampleRate = -1; iVolume = -1; }
};
enum { EMdaPriorityNormal=0, EMdaPriorityPreferenceTime=1, EMdaPriorityPreferenceTimeAndQuality=3 };
struct MMdaAudioOutputStreamCallback { virtual void MaoscOpenComplete(TInt)=0; virtual void MaoscBufferCopied(TInt, const TDesC8&)=0; virtual void MaoscPlayComplete(TInt)=0; };
struct CMdaAudioOutputStream : CBase {
    static CMdaAudioOutputStream* NewL(MMdaAudioOutputStreamCallback&, TInt=0, TInt=0);
    void Open(TMdaAudioDataSettings*);
    void SetDataTypeL(TFourCC);
    void SetAudioPropertiesL(TInt,TInt);
    void SetBalanceL(TInt=0);
    void SetVolume(TInt);
    TInt MaxVolume();
    void SetPriority(TInt,TInt);
    void WriteL(const TDesC8&);
    void Stop();
};
