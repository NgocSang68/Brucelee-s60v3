/* PC test: AI vs AI on the real data (standard.tree + each character's own ai_profile and move set). usage: bl4ai_test [seconds] [level] [charA] [charB] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4fight.h"
#include "fight_chars.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot) { *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return; BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } } }
static BFSet S[4]; static BFWorld W; static BAITree T;
int main(int argc, char** argv)
{
    int secs = argc > 1 ? atoi(argv[1]) : 120, level = argc > 2 ? atoi(argv[2]) : 2, ca = argc > 3 ? atoi(argv[3]) : 0, cb = argc > 4 ? atoi(argv[4]) : 10; int n;
    u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    const char* nm[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) { char f[64]; sprintf(f, "data/%s.bset", nm[i]); u8* d = slurp(f, &n); int wb = BF_SetWorkBytes(d, n); BF_SetLoad(&S[i], d, n, malloc(wb), wb); for (int k = 0; k < S[i].nAnim; ++k) S[i].clip[k] = FindClip(S[i].anim[k].clip); }
    u8* td = slurp("data/standard.bait", &n); if (BAI_Load(&T, td, n)) { printf("bad tree\n"); return 1; }
    BFHooks h = { 0, ClipInfo }; BF_Init(&W, 1, &h);
    int ch[2] = { ca, cb };
    for (int s = 0; s < 2; ++s) { const FightCharDef& cd = KFightChars[ch[s]]; int si = !strcmp(cd.set, "kungfu") ? 1 : !strcmp(cd.set, "karate") ? 2 : !strcmp(cd.set, "thai") ? 3 : 0;
        BF_SetFighter(&W, s, &S[si], cd.uniques, cd.nUniques); BF_SetAI(&W, s, &T, (const BFProfile*)cd.prof, cd.nProf, level); }
    if (argc > 6) { unsigned sd = (unsigned)atoi(argv[6]); W.f[0].ai.rng ^= sd * 2654435761u; W.f[1].ai.rng ^= sd * 40503u + 7; }
    BF_Start(&W, 1000, -100 * 65536, 0, 100 * 65536, 0);
    int kos[2] = { 0, 0 }, rounds = 0; int hist[2][400]; memset(hist, 0, sizeof(hist)); int hits[2] = { 0, 0 }, lastHp[2] = { 100, 100 }, blocks[2] = { 0, 0 }, last[2] = { -1, -1 };
    for (u32 t = 1000; t < 1000 + secs * 1000u; t += 20)
        {
        BF_Update(&W, t);
        for (int s = 0; s < 2; ++s) { BFFighter& f = W.f[s]; if (f.anim != last[s]) { last[s] = f.anim; if (argc > 5 && t < 1000 + atoi(argv[5]) * 1000u) printf("t=%5u P%d %-22s hp %3d rage %3d x %6.1f y %6.1f dist %5.1f state %s\n", t, s + 1, f.set->anim[f.anim].name, f.health, f.rage, f.pos[0] / 65536.0, f.pos[1] / 65536.0, (double)(W.f[0].pos[0] - W.f[1].pos[0]) / 65536.0, f.ai.state); hist[s][f.anim]++; if (BF_IsBlocking(&f)) blocks[s]++; }
            if (f.health < lastHp[s]) hits[s]++; lastHp[s] = f.health; }
        if (W.ko >= 0) { kos[W.ko]++; rounds++; BF_Start(&W, t, -100 * 65536, 0, 100 * 65536, 0); lastHp[0] = lastHp[1] = 100; }
        }
    for (int s2 = 0; s2 < 2; ++s2) { BFFighter& f = W.f[s2]; printf("  END P%d anim %s frame %d/%d pos %.1f,%.1f yaw %d hp %d state %s lastAct %s dec:", s2 + 1, f.set->anim[f.anim].name, f.frame, f.total, f.pos[0] / 65536.0, f.pos[1] / 65536.0, f.yaw, f.health, f.ai.state, f.ai.lastAct); if (f.ai.dec) for (int q = 0; q < f.ai.dec->nAct; ++q) printf(" %s", f.ai.tree->str + BAI_STR * f.ai.tree->act[f.ai.dec->firstAct + q]); else printf(" none"); printf("\n"); }
    printf("%d s, AI level %d, %s vs %s : rounds %d  KO P1 %d  KO P2 %d | hits taken P1 %d P2 %d | blocks P1 %d P2 %d\n", secs, level, KFightChars[ca].name, KFightChars[cb].name, rounds, kos[0], kos[1], hits[0], hits[1], blocks[0], blocks[1]);
    for (int s = 0; s < 2; ++s) { printf("P%d most used:", s + 1); for (int k = 0; k < 5; ++k) { int bi = -1, bv = 0; for (int i = 0; i < W.f[s].set->nAnim; ++i) if (hist[s][i] > bv) { bv = hist[s][i]; bi = i; } if (bi < 0) break; printf(" %s(%d)", W.f[s].set->anim[bi].name, bv); hist[s][bi] = 0; } printf("\n"); }
    return 0;
}
