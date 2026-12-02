/* PC test: COUNTER text. SetAnimation(parry*) (category 'counter') must raise CFighter[0x176]; the match launches text 7 (P1) / 8 (P2) once, only in a fight state. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/bl4fight.cpp"
#include "fight_chars.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot) { *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return; BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } } }

static BFSet S[4]; static BFWorld W;
int main()
{
    int n; u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    u8* d = slurp("data/brucelee.bset", &n); int wb = BF_SetWorkBytes(d, n); if (BF_SetLoad(&S[0], d, n, malloc(wb), wb)) return 1; for (int k = 0; k < S[0].nAnim; ++k) S[0].clip[k] = FindClip(S[0].anim[k].clip);
    BFHooks h = { 0, ClipInfo, 0 }; BF_Init(&W, 1, &h);
    for (int s = 0; s < 2; ++s) { const FightCharDef& cd = KFightChars[s]; BF_SetFighter(&W, s, &S[0], cd.uniques, cd.nUniques); BF_SetFree(&W, s, cd.intro, cd.nIntro, cd.victory, cd.nVictory, cd.defeat); }
    BFMatchCfg cfg = { 2, 60, 1, 1, 1, 1, 1, 1, 0 }; u32 t = 1000; BF_MatchStart(&W, t, &cfg, 0); int bad = 0, c7 = 0, c8 = 0, early = 0;
    int pi = BF_FindAnim(&S[0], "parryhigh"), pl = BF_FindAnim(&S[0], "parrylow"); printf("parryhigh=%d parrylow=%d cats %d %d\n", pi, pl, S[0].anim[pi].cats, S[0].anim[pl].cats);
    SetAnimation(&W, &W.f[0], pi, t, 1, 0);                       /* during START/INTRO: must NOT launch a text */
    for (int i = 0; i < 20; ++i) { t += 33; BF_Update(&W, t); for (int q = 0; q < W.nTxt; ++q) if (W.txt[q] >= 7) early++; W.nTxt = 0; if (W.mState >= BM_READY) break; }
    while (W.mState != BM_FIGHT && t < 20000) { t += 33; BF_Update(&W, t); for (int q = 0; q < W.nTxt; ++q) if (W.txt[q] >= 7) early++; W.nTxt = 0; }
    printf("state %d, counter texts before the fight: %d (the intro-time flag is reset by PlaceIdle at round start: expect 0)\n", W.mState, early); if (early) bad = 1;
    SetAnimation(&W, &W.f[0], pi, t, 1, 0); SetAnimation(&W, &W.f[1], pl, t, 1, 0);
    for (int i = 0; i < 5; ++i) { t += 33; BF_Update(&W, t); for (int q = 0; q < W.nTxt; ++q) { if (W.txt[q] == 7) c7++; if (W.txt[q] == 8) c8++; } W.nTxt = 0; }
    printf("fight: text 7 x%d, text 8 x%d (expect 1 and 1)\n", c7, c8); if (c7 != 1 || c8 != 1) bad = 1;
    printf(bad ? "FAIL\n" : "OK\n"); return bad;
}
