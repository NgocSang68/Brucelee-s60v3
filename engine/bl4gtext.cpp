#include "bl4gtext.h"
static s32 r32(const u8* p) { return (s32)((u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24)); }
int BG_Load(BGText* t, const u8* d, int len)
{
    if (len < 12 || d[0] != 'B' || d[1] != 'G' || d[2] != 'T' || d[3] != 'X') return -1;
    t->nImg = r32(d + 4); t->nAnim = r32(d + 8); if (t->nImg > BG_MAXIMG || t->nAnim > BG_MAXANIM) return -2;
    int p = 12;
    for (int i = 0; i < t->nImg; ++i) { t->img[i].w = r32(d + p); t->img[i].h = r32(d + p + 4); t->img[i].argb = (const u32*)(d + p + 8); p += 8 + 4 * t->img[i].w * t->img[i].h; }
    for (int i = 0; i < t->nAnim; ++i)
        {
        if (p + 12 > len) return -3;
        BGAnim* a = &t->anim[i]; a->img = r32(d + p); a->nSteps = r32(d + p + 4); a->nSnd = r32(d + p + 8); p += 12;
        a->step = (const BGStep*)(d + p); p += 20 * a->nSteps; a->snd = (const BGSnd*)(d + p); p += 8 * a->nSnd; if (p > len) return -4;
        }
    return 0;
}
int BG_Length(const BGText* t, int anim)
{
    const BGAnim* a = &t->anim[anim]; int s = 0; for (int i = 0; i + 1 < a->nSteps; ++i) s += a->step[i].durMs; return s;
}
int BG_Eval(const BGText* t, int anim, int el, int* img, s32* size, s32* x, s32* y, s32* alpha)
{
    const BGAnim* a = &t->anim[anim]; if (el < 0) return 0;
    int i = 0; while (i + 1 < a->nSteps - 0 && el >= a->step[i].durMs) { el -= a->step[i].durMs; ++i; if (i >= a->nSteps - 1) return 0; }
    if (a->nSteps < 2) return 0;
    const BGStep* s0 = &a->step[i]; const BGStep* s1 = &a->step[i + 1];
    s32 f = s0->durMs > 0 ? (((s32)(el > 30000 ? 30000 : el)) << 16) / s0->durMs : 0;     /* 32-bit division only (no libgcc __aeabi_ldivmod on Symbian) */                         /* InterpolateValue: (1-t)*from + t*to */
    *img = a->img; *size = (s32)(s0->size + (((s64)(s1->size - s0->size) * f) >> 16)); *x = (s32)(s0->x + (((s64)(s1->x - s0->x) * f) >> 16));
    *y = (s32)(s0->y + (((s64)(s1->y - s0->y) * f) >> 16)); *alpha = (s32)(s0->alpha + (((s64)(s1->alpha - s0->alpha) * f) >> 16));
    return 1;
}
