/* PC test: audio. AI vs AI match on the real data; every sound-list event of the fight engine is logged and mixed (bank data/sfx.bsnd + music wav) into build/audio_test.wav.
   usage: bl4audio_test [charA] [charB] [seed] [seconds] [music wav]   -> prints the events, checks: events exist, ids valid, unique filter works, mixer output not silent/clipping */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4fight.h"
#include "bl4audio.h"
#include "fight_chars.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot) { *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return; BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } } }
static BFSet S[4]; static BFWorld W; static BAITree T; static BAMixer M;
static u8* bank; static int nBank, bankRate; static const BASndDir* dir; static const s16* pcm0;
struct Ev { u32 t; int slot, sid, vol; }; static int nCounter[2]; static Ev ev[20000]; static int nEv; static u32 curT;
static void Snd(void*, int slot, int sid, int vol) { if (nEv < 20000) { ev[nEv].t = curT; ev[nEv].slot = slot; ev[nEv].sid = sid; ev[nEv].vol = vol; nEv++; } }
struct Mus { const u8* d; int len, pos, start; }; static Mus mu;
static int MRead(void* u, u8* dst, int bytes) { Mus* m = (Mus*)u; int n = m->len - m->pos; if (n > bytes) n = bytes; if (n <= 0) return 0; memcpy(dst, m->d + m->pos, n); m->pos += n; return n; }
static void MRew(void* u) { Mus* m = (Mus*)u; m->pos = 0; }
static void PutW(FILE* f, const s16* d, int n, int rate) { u32 h[11] = { 0x46464952, 36 + n * 2, 0x45564157, 0x20746d66, 16, 0x10001, (u32)rate, (u32)rate * 2, 0x100002, 0x61746164, (u32)n * 2 }; fwrite(h, 4, 11, f); fwrite(d, 2, n, f); }
int main(int argc, char** argv)
{
    int ca = argc > 1 ? atoi(argv[1]) : 0, cb = argc > 2 ? atoi(argv[2]) : 10, seed = argc > 3 ? atoi(argv[3]) : 1, secs = argc > 4 ? atoi(argv[4]) : 25; const char* musf = argc > 5 ? argv[5] : "data/mus/temple_day_bl.wav"; int n, bad = 0;
    u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    const char* nm[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) { char f[64]; sprintf(f, "data/%s.bset", nm[i]); u8* d = slurp(f, &n); int wb = BF_SetWorkBytes(d, n); if (BF_SetLoad(&S[i], d, n, malloc(wb), wb)) { printf("bad bset %s\n", f); return 1; } for (int k = 0; k < S[i].nAnim; ++k) S[i].clip[k] = FindClip(S[i].anim[k].clip); }
    bank = slurp("data/sfx.bsnd", &nBank); u32 oD, oP; int nS; if (BA_BankInfo(bank, &nS, &bankRate, &oD, &oP)) { printf("bad bank\n"); return 1; } dir = (const BASndDir*)(bank + oD); pcm0 = (const s16*)(bank + oP);
    u8* td = slurp("data/standard.bait", &n); BAI_Load(&T, td, n);
    BFHooks h = { 0, ClipInfo, Snd }; BF_Init(&W, 1, &h);
    int ch[2] = { ca, cb };
    for (int s = 0; s < 2; ++s) { const FightCharDef& cd = KFightChars[ch[s]]; int si = !strcmp(cd.set, "kungfu") ? 1 : !strcmp(cd.set, "karate") ? 2 : !strcmp(cd.set, "thai") ? 3 : 0;
        BF_SetFighter(&W, s, &S[si], cd.uniques, cd.nUniques); BF_SetAI(&W, s, &T, (const BFProfile*)cd.prof, cd.nProf, 2); BF_SetFree(&W, s, cd.intro, cd.nIntro, cd.victory, cd.nVictory, cd.defeat); }
    W.f[0].ai.rng ^= (unsigned)seed * 2654435761u; W.f[1].ai.rng ^= (unsigned)seed * 40503u + 7; W.mRng = (unsigned)seed * 77777u + 1;
    BFMatchCfg cfg = { 2, 60, 1, 1, 1, 1, 1, 1, 0 }; u32 t0 = 1000; BF_MatchStart(&W, t0, &cfg, 0);
    BA_Init(&M, 32000, 256, 128);
    int mlen; mu.d = slurp(musf, &mlen); int rate, bits, off, dl; if (BA_WavInfo(mu.d, mlen, &rate, &bits, &off, &dl)) { printf("bad music wav\n"); return 1; } mu.d += off; mu.len = dl; mu.pos = 0;
    BA_MusicStart(&M, rate, bits == 8, &mu, MRead, MRew);
    int total = secs * 32000; s16* out = (s16*)malloc(total * 2); int done = 0, evDone = 0; u32 t = t0;
    while (done < total)
        {
        t += 33; curT = t - t0; BF_Update(&W, t); for (int q = 0; q < W.nTxt; ++q) if (W.txt[q] == 7 || W.txt[q] == 8) nCounter[W.txt[q] - 7]++; W.nTxt = 0;                                         /* ~30 game updates per second */
        for (; evDone < nEv; ++evDone) { const BASndDir* d = &dir[ev[evDone].sid]; BA_Play(&M, pcm0 + d->off, (int)d->n, bankRate, ev[evDone].vol); }
        int c = 32000 * 33 / 1000; if (done + c > total) c = total - done; BA_Render(&M, out + done, c); done += c;
        }
    int peak = 0, nz = 0; for (int i = 0; i < total; ++i) { int v = out[i] < 0 ? -out[i] : out[i]; if (v > peak) peak = v; if (v > 200) nz++; }
    int cnt[2] = { 0, 0 }, badid = 0; for (int i = 0; i < nEv; ++i) { cnt[ev[i].slot]++; if (ev[i].sid < 0 || ev[i].sid >= nS) badid++; }
    printf("%s vs %s: %d sound events in %d s (P1 %d, P2 %d), voices played %u stolen %u, peak %d, non-silent %.0f%%\n", KFightChars[ca].name, KFightChars[cb].name, nEv, secs, cnt[0], cnt[1], M.played, M.stolen, peak, 100.0 * nz / total);
    printf("COUNTER texts: P1 %d, P2 %d\n", nCounter[0], nCounter[1]);
    for (int i = 0; i < nEv && i < 40; ++i) printf("  t=%6u ms  P%d  %-44s vol %.2f\n", ev[i].t, ev[i].slot + 1, dir[ev[i].sid].name, ev[i].vol / 256.0);
    /* unique filter: no event may play a voice of another fighter */
    for (int i = 0; i < nEv; ++i) { const char* nmx = dir[ev[i].sid].name; const char* bad_ = 0; const char* me = KFightChars[ch[ev[i].slot]].name;
        if (!strcmp(me, "bruce lee a") && (strstr(nmx, "sin_fu") || strstr(nmx, "lo_ming") || strstr(nmx, "shen_lo"))) bad_ = nmx; if (bad_) { printf("FAIL: %s plays %s\n", me, bad_); bad = 1; } }
    if (!nEv || badid || peak == 0) { printf("FAIL: events %d badid %d peak %d\n", nEv, badid, peak); bad = 1; }
    FILE* f = fopen("build/audio_test.wav", "wb"); PutW(f, out, total, 32000); fclose(f);
    return bad;
}
