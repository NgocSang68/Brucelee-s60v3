/* bl4gtext - the ORIGINAL in-game text animations (krm::CSpriteAnimator + ingamesprites.list, data/gtext.bin from tools/gtext_export.py).
   Linear interpolation between consecutive steps (duration belongs to the first step of the pair); an animation ends when it reaches its last step. */
#ifndef BL4GTEXT_H
#define BL4GTEXT_H
#include "bl4.h"
struct BGStep { s32 durMs, size, x, y, alpha; };            /* 16.16 except durMs */
struct BGSnd  { s32 sid, timeMs; };
struct BGAnim { int img, nSteps, nSnd; const BGStep* step; const BGSnd* snd; };
struct BGImg  { int w, h; const u32* argb; };
#define BG_MAXIMG 12
#define BG_MAXANIM 16
struct BGText { int nImg, nAnim; BGImg img[BG_MAXIMG]; BGAnim anim[BG_MAXANIM]; };
int  BG_Load(BGText* t, const u8* data, int len);                                  /* 0 = ok; data 4-aligned, must stay alive */
int  BG_Length(const BGText* t, int anim);                                         /* lifetime in ms (sum of the durations of all steps but the last) */
/* state at elapsed ms: returns 0 when finished; out: image index, size/x/y/alpha 16.16 */
int  BG_Eval(const BGText* t, int anim, int elapsedMs, int* img, s32* size, s32* x, s32* y, s32* alpha);
#endif
