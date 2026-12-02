/* bl4audio - portable software mixer (C++98, integer only, no heap, no libc).  The app owns the PCM memory and the output device
   (Symbian: src/BruceAudio.cpp, PC test: test/bl4audio_test.cpp).  Voices are one-shot mono s16 buffers at any source rate (linear resampling);
   one streamed music track (8/16-bit mono wav, read through callbacks) loops forever. */
#ifndef BL4AUDIO_H
#define BL4AUDIO_H
#include "bl4.h"
#define BA_VOICES 12
#define BA_MBUF 16384
/* Split idx (whole samples) + frac (0..65535) eliminates 16.16 u32 overflow at 65536 samples (2.048s @ 32kHz)! */
struct BAVoice { const s16* pcm; int n; u32 idx, frac, step; int vol, active, isFight; s8 voiceSlot; u32 seq; };
struct BAMusic {
    int active, bits8, loaded; u32 pos, step; int vol;                   /* pos/step 16.16 in source samples inside buf */
    s16 buf[BA_MBUF + 1]; int bufLen;                                    /* buf[0] = previous sample; 16-bit WAV reads directly into buf[1..] (zero raw[] copy!) */
    void* user; int (*read)(void* user, u8* dst, int bytes); void (*rewind)(void* user);
};
struct BAMixer { int outRate, sfxVol, musVol, paused, fightSfxPaused; BAVoice v[BA_VOICES]; BAMusic mus; u32 seq; u32 played, stolen; s32 acc[256]; };
void BA_Init(BAMixer* m, int outRate, int sfxVol256, int musVol256);
void BA_SetRate(BAMixer* m, int outRate);
void BA_PlayVoice(BAMixer* m, const s16* pcm, int nSamples, int srcRate, int vol256, int isFight, int voiceSlot); /* voiceSlot>=0 cuts prior voice on that fighter slot */
void BA_PlayEx(BAMixer* m, const s16* pcm, int nSamples, int srcRate, int vol256, int isFight); /* isFight: 1 = paused/stopped with fight, 0 = UI/menu SFX */
void BA_Play(BAMixer* m, const s16* pcm, int nSamples, int srcRate, int vol256);       /* shorthand for BA_PlayEx(..., 1) */
void BA_StopSlot(BAMixer* m, int voiceSlot);
void BA_SetFightSfxPaused(BAMixer* m, int paused);
void BA_StopFightSfx(BAMixer* m);
void BA_StopAll(BAMixer* m);
void BA_MusicStart(BAMixer* m, int srcRate, int bits8, void* user, int (*read)(void*, u8*, int), void (*rewind)(void*));   /* read returns bytes (0 = end -> rewind + loop) */
void BA_MusicStop(BAMixer* m);
void BA_Render(BAMixer* m, s16* out, int n);                                           /* n output samples (mono) */
/* BSND bank (tools/snd_export.py) + wav header helpers */
struct BASndDir { char name[64]; u32 off, n; };
int  BA_BankInfo(const u8* hdr32, int* n, int* rate, u32* offDir, u32* offPcm);        /* 0 = ok */
int  BA_WavInfo(const u8* d, int len, int* rate, int* bits, int* dataOff, int* dataLen);   /* 0 = ok, mono PCM only */
#endif
