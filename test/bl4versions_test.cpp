// Animations.versions check: BF_ApplyVersions must replace exactly the clips the original FindAnmReplacement rule selects.
// Prints "pair a b: n replaced" for every ordered pair of the 15 characters; tools/versions_check.py recomputes the numbers from Animations.versions.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4fight.h"
#include "fight_chars.h"
#include "anm_versions.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) return 0; fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)malloc(*n + 4); fread(b, 1, *n, fp); fclose(fp); return b; }
static int Find(void*, const char* name) { for (int i = 0; i < KNumAnmVersions; ++i) if (!strcmp(KAnmVersions[i].clip, name)) return 1000 + i; return -1; }
static BFSet S[4]; static BFWorld W;
int main()
{
    static const char* nm[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) { char f[64]; sprintf(f, "data/%s.bset", nm[i]); int n; u8* d = slurp(f, &n); if (!d) return 1; int wb = BF_SetWorkBytes(d, n); if (BF_SetLoad(&S[i], d, n, malloc(wb), wb)) return 1; for (int k = 0; k < S[i].nAnim; ++k) S[i].clip[k] = -1; }
    for (int a = 0; a < 15; ++a) for (int b = 0; b < 15; ++b)
    {
        BF_Init(&W, 0, 0);
        const FightCharDef* c[2] = { &KFightChars[a], &KFightChars[b] };
        for (int s = 0; s < 2; ++s) { int si = !strcmp(c[s]->set, "kungfu") ? 1 : !strcmp(c[s]->set, "karate") ? 2 : !strcmp(c[s]->set, "thai") ? 3 : 0; BF_SetFighter(&W, s, &S[si], c[s]->uniques, c[s]->nUniques); }
        BF_ApplyVersions(&W, KAnmVersions, KNumAnmVersions, c[0]->skel, c[1]->skel, Find, 0);
        int n[2] = { 0, 0 };
        for (int s = 0; s < 2; ++s) for (int k = 0; k < W.f[s].setCopy.nAnim; ++k) if (W.f[s].setCopy.clip[k] >= 1000) n[s]++;
        printf("pair %d %d: %d %d\n", a, b, n[0], n[1]);
        for (int s = 0; s < 2; ++s)      // sound / animation unique filter, recomputed with plain string compares (CAnimationDescr::ParseFromKDF + IsAnimationAllowed)
        {
            const FightCharDef* me = c[s]; const FightCharDef* op = c[1 - s]; const BFSet* st = W.f[s].set;
            static u8 got[2048], want[2048]; memset(got, 0, sizeof got); memset(want, 0, sizeof want);
            BF_SoundMask(&W.f[s], got, sizeof got);
            static u8 compl_[BF_MAXANIM]; memset(compl_, 0, sizeof compl_);
            for (int k = 0; k < st->nAnim; ++k) { int cx = st->anim[k].compl_; if (cx >= 0 && cx < st->nAnim) compl_[cx] = 1; }
            for (int k = 0; k < st->nAnim; ++k)
            {
                int ok = 1;
                for (int u = 0; u < st->anim[k].nU; ++u) { const char* t = st->str + 32 * st->uniq[st->anim[k].uStart + u]; int f = 0; for (int i = 0; i < me->nUniques; ++i) if (!strcmp(me->uniques[i], t)) f = 1; if (!f) ok = 0; }
                if (!ok) continue;
                for (int i = 0; i < st->sndRange[2 * k + 1]; ++i)
                {
                    const BFSndRec* r = &st->snd[st->sndRange[2 * k] + i]; int pass = 1;
                    if (r->uniq != 0xFFFF) { const FightCharDef* ref = compl_[k] ? op : me; const char* t = st->str + 32 * r->uniq; pass = 0; for (int q = 0; q < ref->nUniques; ++q) if (!strcmp(ref->uniques[q], t)) pass = 1; }
                    if (pass) want[r->sid >> 3] |= (u8)(1 << (r->sid & 7));
                }
            }
            if (memcmp(got, want, sizeof got)) { printf("SOUNDMASK MISMATCH %d vs %d slot %d\n", a, b, s); }
        }
    }
    return 0;
}
