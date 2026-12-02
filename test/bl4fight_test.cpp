/* PC test of the fight core against the real data: scripted inputs, prints every animation change and health. build: see run_tests.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4fight.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET);
    u8* b = (u8*)aligned_alloc(16, (*n + 15) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt; static int rtN;
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot)
{
    *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return;
    BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames;
    u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } }
}
static BFSet S[2]; static BFWorld W;
static void Load(BFSet* s, const char* f)
{
    int n; u8* d = slurp(f, &n); int wb = BF_SetWorkBytes(d, n); void* work = malloc(wb); if (BF_SetLoad(s, d, n, work, wb)) { printf("bad %s\n", f); exit(1); }
    int miss = 0; for (int i = 0; i < s->nAnim; ++i) { s->clip[i] = FindClip(s->anim[i].clip); if (s->clip[i] < 0) { if (miss < 5) printf("  missing clip %s (%s)\n", s->anim[i].clip, s->anim[i].name); miss++; } }
    printf("%s: %d anims, %d links, %d missing clips\n", f, s->nAnim, s->nLink, miss);
}
static int last[2] = {-1, -1};
static void Log(u32 t)
{
    for (int i = 0; i < 2; ++i) if (W.f[i].anim != last[i]) { last[i] = W.f[i].anim; printf("t=%5u P%d -> %-22s hp %3d rage %3d pos %6.1f,%6.1f yaw %4d\n", t, i + 1, W.f[i].set->anim[W.f[i].anim].name, W.f[i].health, W.f[i].rage, W.f[i].pos[0] / 65536.0, W.f[i].pos[1] / 65536.0, W.f[i].yaw); }
}
int main(int argc, char** argv)
{
    int n; u8* a = slurp("data/anims.bla", &n); if (BL4_AnimLoad(&pack, a, n)) { printf("bla\n"); return 1; } rt = slurp("data/anims.rt", &rtN);
    BFHooks h = { 0, ClipInfo }; BF_Init(&W, 1, &h);
    Load(&S[0], "data/brucelee.bset"); Load(&S[1], "data/brucelee.bset");
    const char* u[] = { "brucelee", "hpunchbrucelee", "lpunchbrucelee", "hkickbrucelee", "lkickbrucelee", "endbrucelee", "grababrucelee", "grabbbrucelee" };
    BF_SetFighter(&W, 0, &S[0], u, 8); BF_SetFighter(&W, 1, &S[1], u, 8);
    BF_Start(&W, 1000, -100 * 65536, 0, 100 * 65536, 0);
    u32 t = 1000;
    struct Ev { u32 t; int phys, down; } script[] = {
        {1500, BP_RIGHT, 1}, {2300, BP_RIGHT, 0},          /* walk forward 0.8 s */
        {2600, BP_A, 1}, {2700, BP_A, 0},                  /* high punch */
        {4200, BP_C, 1}, {4300, BP_C, 0},                  /* high kick */
        {6000, BP_UP, 1}, {6400, BP_UP, 0},                /* side step (in) */
        {8000, BP_D, 1}, {8100, BP_D, 0}, {8500, BP_A, 1}, {8600, BP_A, 0}, {9000, BP_A, 1}, {9100, BP_A, 0}, {9500, BP_A, 1}, {9600, BP_A, 0},
    };
    int mode = argc > 1 ? atoi(argv[1]) : 0;
    static Ev spam[400]; int nsp = 0;
    if (mode == 1) { /* P2 holds BACK (left) = block; P1 walks in and punches/kicks */
        BF_PhysKey(&W, 1, BP_RIGHT, 1, 1000); }   /* P2 faces screen-left: its BACK is the physical RIGHT key */
    if (mode >= 1) { spam[nsp++] = (Ev){1200, BP_RIGHT, 1}; spam[nsp++] = (Ev){1900, BP_RIGHT, 0};
        for (int k = 0; k < 60; ++k) { spam[nsp++] = (Ev){(u32)(2400 + k * 700), (k % 3 == 0) ? BP_C : BP_A, 1}; spam[nsp++] = (Ev){(u32)(2450 + k * 700), (k % 3 == 0) ? BP_C : BP_A, 0}; } }
    Ev* sc = mode ? spam : script; int ns = mode ? nsp : (int)(sizeof(script) / sizeof(script[0]));
    int si = 0;
    for (t = 1000; t < (mode ? 30000 : 14000); t += 20)
        {
        while (si < ns && sc[si].t <= t) { BF_PhysKey(&W, 0, sc[si].phys, sc[si].down, sc[si].t); ++si; }
        BF_Update(&W, t); Log(t); if (W.ko >= 0) { printf("t=%u KO of P%d (defeat anim finished)\n", t, W.ko + 1); break; }
        }
    printf("final: P1 hp %d P2 hp %d dist %.1f\n", W.f[0].health, W.f[1].health, sqrt(pow((W.f[0].pos[0] - W.f[1].pos[0]) / 65536.0, 2) + pow((W.f[0].pos[1] - W.f[1].pos[1]) / 65536.0, 2)));
    return 0;
}
