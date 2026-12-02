/* PC test: whole MATCH flow (intro -> READY/FIGHT -> rounds -> win text -> victory) AI vs AI on the real data. usage: bl4match_test [level] [charA] [charB] [seed] [verbose] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4fight.h"
#include "fight_chars.h"
#include "anm_versions.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClipU(void*, const char* name);
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot) { *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return; BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } } }
static BFSet S[4]; static BFWorld W; static BAITree T;
int main(int argc, char** argv)
{
    int level = argc > 1 ? atoi(argv[1]) : 2, ca = argc > 2 ? atoi(argv[2]) : 0, cb = argc > 3 ? atoi(argv[3]) : 10, seed = argc > 4 ? atoi(argv[4]) : 1, verbose = argc > 5 ? atoi(argv[5]) : 0; int n;
    u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    const char* nm[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) { char f[64]; sprintf(f, "data/%s.bset", nm[i]); u8* d = slurp(f, &n); int wb = BF_SetWorkBytes(d, n); BF_SetLoad(&S[i], d, n, malloc(wb), wb); for (int k = 0; k < S[i].nAnim; ++k) S[i].clip[k] = FindClip(S[i].anim[k].clip); }
    u8* td = slurp("data/standard.bait", &n); if (BAI_Load(&T, td, n)) { printf("bad tree\n"); return 1; }
    BFHooks h = { 0, ClipInfo }; BF_Init(&W, 1, &h);
    int ch[2] = { ca, cb }; int bad = 0;
    for (int s = 0; s < 2; ++s) { const FightCharDef& cd = KFightChars[ch[s]]; int si = !strcmp(cd.set, "kungfu") ? 1 : !strcmp(cd.set, "karate") ? 2 : !strcmp(cd.set, "thai") ? 3 : 0;
        BF_SetFighter(&W, s, &S[si], cd.uniques, cd.nUniques); BF_SetAI(&W, s, &T, (const BFProfile*)cd.prof, cd.nProf, level);
        BF_SetFree(&W, s, cd.intro, cd.nIntro, cd.victory, cd.nVictory, cd.defeat);
        if (W.nIntro[s] != cd.nIntro || W.nVic[s] != cd.nVictory || W.fDef[s] < 0) { printf("FREE ANIMS MISSING for %s: intro %d/%d victory %d/%d defeat %d\n", cd.name, W.nIntro[s], cd.nIntro, W.nVic[s], cd.nVictory, W.fDef[s]); bad = 1; } }
    BF_ApplyVersions(&W, KAnmVersions, KNumAnmVersions, KFightChars[ch[0]].skel, KFightChars[ch[1]].skel, FindClipU, 0);
    W.f[0].ai.rng ^= (unsigned)seed * 2654435761u; W.f[1].ai.rng ^= (unsigned)seed * 40503u + 7; W.mRng = (unsigned)seed * 77777u + 1;
    BFMatchCfg cfg = { 2, 60, 1, 1, 1, 1, 1, 1, 0 };
    u32 t0 = 1000, t = t0; BF_MatchStart(&W, t, &cfg, 0); int lastSt = -1, rounds = 1, maxState[16]; memset(maxState, 0, sizeof(maxState));
    while (t < t0 + 20 * 60 * 1000u)
        {
        t += 20; BF_Update(&W, t);
        if (W.mState != lastSt)
            {
            lastSt = W.mState; maxState[lastSt]++;
            if (verbose) printf("t=%6u round %d state %2d wins %d-%d hp %3d/%3d time %2d P1 %s P2 %s\n", t - t0, W.mRound + 1, W.mState, W.mWins[0], W.mWins[1], W.f[0].health, W.f[1].health, W.mTimeLeft, W.f[0].set->anim[W.f[0].anim].name, W.f[1].set->anim[W.f[1].anim].name);
            for (int i = 0; i < W.nTxt; ++i) if (verbose) printf("        text %d\n", W.txt[i]); W.nTxt = 0;
            }
        if (BF_MatchRoundOver(&W))
            {
            if (BF_MatchWinner(&W) >= 0) break;
            BF_MatchNextRound(&W, t); rounds++; lastSt = -1;
            }
        }
    printf("%s vs %s level %d seed %d: %d rounds, wins %d-%d, winner %d, %u s, states seen:", KFightChars[ca].name, KFightChars[cb].name, level, seed, rounds, W.mWins[0], W.mWins[1], BF_MatchWinner(&W), (t - t0) / 1000);
    for (int i = 0; i < 16; ++i) if (maxState[i]) printf(" %d(x%d)", i, maxState[i]); printf("\n");
    if (BF_MatchWinner(&W) < 0) { printf("FAIL: match did not finish\n"); bad = 1; }
    return bad;
}

static int FindClipU(void*, const char* name) { return FindClip(name); }
