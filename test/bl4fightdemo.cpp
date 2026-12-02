/* PC visual test of the whole fight flow: fight core + clips + cross-fade + axis-following camera.  usage: bl4fightdemo arena.bls out.ppm  (writes a 3x2 contact sheet) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4fight.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot)
{
    *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return;
    BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
    for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } }
}
static BFSet S; static BFWorld W; static BL4Model M[2]; static BL4Pose P[2], PB;
static void Pose(int s)
{
    const BFFighter& f = W.f[s]; BL4Clip c; BL4_AnimGet(&pack, f.set->clip[f.anim], &c); static BL4Bind bd[2]; BL4_AnimBind(&M[s], &c, &bd[s]);
    int fr = f.fp16; int last = (c.nFrames - 1) << 16; if (fr > last) fr = last;
    BL4_PoseFromClip(&M[s], &c, &bd[s], fr, 0, &P[s]);
    int el = (int)(((long long)((int)W.now - (int)f.animT0) * 30 * 65536) / 1000);
    if (f.blend > 0 && el >= 0 && el < f.blend * 65536 && f.prevAnim >= 0 && f.set->clip[f.prevAnim] >= 0)
        {
        BL4Clip pc; BL4_AnimGet(&pack, f.set->clip[f.prevAnim], &pc); BL4Bind pb; BL4_AnimBind(&M[s], &pc, &pb);
        int pf = (f.prevFrame << 16) + el, pl = (pc.nFrames - 1) << 16; if (pf > pl) pf = pl;
        BL4_PoseFromClip(&M[s], &pc, &pb, pf, 0, &PB); BL4_PoseBlend(&M[s], &PB, &P[s], el / f.blend, &P[s]);
        }
}
static u32 fb[640 * 480], out32[BL4_SW * BL4_SH]; static u16 zb[640 * 480]; static u8 sheet[320 * 3 * 240 * 2 * 3];
int main(int argc, char** argv)
{
    int n; static BL4Scene sc; u8* d0 = slurp(argv[1], &n); if (BL4_LoadScene(&sc, d0, n)) { printf("scene\n"); return 1; }
    u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    u8* m0 = slurp("data/bruce.blm2", &n); BL4_Load(&M[0], m0, n); u8* m1 = slurp("data/ken.blm2", &n); BL4_Load(&M[1], m1, n);
    BL4_PoseBind(&M[0], &P[0]); BL4_PoseBind(&M[1], &P[1]);
    u8* sd = slurp("data/brucelee.bset", &n); int wb = BF_SetWorkBytes(sd, n); BF_SetLoad(&S, sd, n, malloc(wb), wb);
    for (int i = 0; i < S.nAnim; ++i) S.clip[i] = FindClip(S.anim[i].clip);
    BFHooks h = { 0, ClipInfo }; BF_Init(&W, 1, &h);
    const char* u[] = { "brucelee", "hpunchbrucelee", "lpunchbrucelee", "hkickbrucelee", "lkickbrucelee", "endbrucelee", "grababrucelee", "grabbbrucelee" };
    BF_SetFighter(&W, 0, &S, u, 8); BF_SetFighter(&W, 1, &S, u, 8); BF_Start(&W, 1000, -100 * 65536, 0, 100 * 65536, 0);
    struct Ev { u32 t; int phys, down; } sc_[] = { {1500, BP_RIGHT, 1}, {2000, BP_RIGHT, 0}, {2600, BP_A, 1}, {2700, BP_A, 0}, {4200, BP_C, 1}, {4300, BP_C, 0}, {6000, BP_UP, 1}, {6700, BP_UP, 0}, {8000, BP_UP, 1}, {9300, BP_UP, 0} };
    u32 shots[6] = { 1300, 2150, 3050, 4800, 6600, 9400 }; int si = 0, ei = 0, ci = 0; double camA = 0;
    static BL4Ctx C; memset(&C, 0, sizeof(C)); C.fb = fb; C.zb = zb; C.bilinear = 0; C.w = BL4_SW; C.h = BL4_SH;
    for (u32 t = 1000; t <= 9500 && ci < 6; t += 20)
        {
        while (ei < 10 && sc_[ei].t <= t) { BF_PhysKey(&W, 0, sc_[ei].phys, sc_[ei].down, sc_[ei].t); ++ei; }
        BF_Update(&W, t);
        double ax = atan2((W.f[1].pos[1] - W.f[0].pos[1]) / 65536.0, (W.f[1].pos[0] - W.f[0].pos[0]) / 65536.0); double d = ax - camA; while (d > M_PI) d -= 2 * M_PI; while (d < -M_PI) d += 2 * M_PI; camA += d * 20 / 160.0;
        if (t >= shots[ci])
            {
            Pose(0); Pose(1);
            double mx = (W.f[0].pos[0] + W.f[1].pos[0]) / 131072.0, my = (W.f[0].pos[1] + W.f[1].pos[1]) / 131072.0;
            double sep = hypot((W.f[1].pos[0] - W.f[0].pos[0]) / 65536.0, (W.f[1].pos[1] - W.f[0].pos[1]) / 65536.0); double dist = sep < 275 ? 275 : sep;   /* ORIGINAL camera: max(sep, 275) cm, 112 cm high */
            double ux = (W.f[1].pos[0] - W.f[0].pos[0]) / 65536.0 / (sep > 0 ? sep : 1), uy = (W.f[1].pos[1] - W.f[0].pos[1]) / 65536.0 / (sep > 0 ? sep : 1);
            s32 eye[3] = { (s32)((mx + dist * uy) * 65536), (s32)((my - dist * ux) * 65536), 112 * 65536 }, tgt[3] = { (s32)(mx * 65536), (s32)(my * 65536), 112 * 65536 };
            BL4_CamLookAt(&C.cam, eye, tgt, 231); C.cam.cx = (160) << 16; C.cam.cy = (120) << 16;
            s32 dir[3] = { -2 * 65536, 65536, -16384 }; for (int i = 0; i < 3; ++i) { C.light.dir[i] = dir[i]; C.light.col[i] = (s32)(0.65 * 65536); }
            C.light.amb[0] = (s32)(0.45 * 65536); C.light.amb[1] = (s32)(0.45 * 65536); C.light.amb[2] = (s32)(0.30 * 65536);
            BL4_Clear(&C, 0); BL4_DrawScene(&C, &sc);
            for (int s = 0; s < 2; ++s) { s32 pl[12]; BL4_MatYaw(pl, W.f[s].yaw, W.f[s].pos[0], W.f[s].pos[1], 0); BL4_DrawModel(&C, &M[s], &P[s], pl); }
            BL4_Resolve(&C, out32, 1);
            int cx = (ci % 3) * 320, cy = (ci / 3) * 240;
            for (int y = 0; y < 240; ++y) for (int x = 0; x < 320; ++x) { u32 v = out32[y * 320 + x]; u8* q = &sheet[((cy + y) * 960 + cx + x) * 3]; q[0] = (v >> 16) & 255; q[1] = (v >> 8) & 255; q[2] = v & 255; }
            printf("shot %d t=%u P1 %s hp%d | P2 %s hp%d | dist %.0f\n", ci, t, W.f[0].set->anim[W.f[0].anim].name, W.f[0].health, W.f[1].set->anim[W.f[1].anim].name, W.f[1].health, sep);
            ++ci;
            }
        }
    FILE* o = fopen(argv[2], "wb"); fprintf(o, "P6\n960 480\n255\n"); fwrite(sheet, 1, sizeof(sheet), o); fclose(o); return 0;
}
