#include "symstub.h"
struct TMdaAudioDataSettings { enum { ESampleRate8000Hz=1, ESampleRate16000Hz=4, ESampleRate22050Hz=8, ESampleRate32000Hz=16, EChannelsMono=1 }; };
enum { EMdaPriorityNormal=0, EMdaPriorityPreferenceTime=1 };
struct MMdaAudioOutputStreamCallback { virtual void MaoscOpenComplete(TInt)=0; virtual void MaoscBufferCopied(TInt, const TDesC8&)=0; virtual void MaoscPlayComplete(TInt)=0; };
struct CMdaAudioOutputStream : CBase { static CMdaAudioOutputStream* NewL(MMdaAudioOutputStreamCallback&); void Open(TMdaAudioDataSettings*); void SetAudioPropertiesL(TInt,TInt); void SetVolume(TInt); TInt MaxVolume(); void SetPriority(TInt,TInt); void WriteL(const TDesC8&); void Stop(); };
