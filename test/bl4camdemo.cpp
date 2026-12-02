/* PC test of the ORIGINAL animated cameras in the real match flow (intro P1, intro P2, victory).  usage: bl4camdemo arena.bls out.ppm [charA charB seed]
   Renders N frames of every camera phase on a contact sheet and reports how many frames show the anchor fighter (point 100 cm above its feet projects inside the screen). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4fight.h"
#include "bl4cam.h"
#include "fight_chars.h"
#include "anm_versions.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) { printf("cannot open %s\n", f); exit(1); } fseek(fp, 0, SEEK_END); *n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (*n + 31) & ~15); if (fread(b, 1, *n, fp) != (size_t)*n) exit(1); fclose(fp); return b; }
static BL4AnimPack pack; static u8* rt;
static int FindClipU(void*, const char* name);
static int FindClip(const char* name) { for (int i = 0; i < pack.nClips; ++i) { BL4Clip c; BL4_AnimGet(&pack, i, &c); if (!strcmp(c.name, name)) return i; } return -1; }
static void ClipInfo(void*, const BFSet* s, int anim, int* nf, const s32** root, int* nroot)
{ *nf = 0; *root = 0; *nroot = 0; int ci = s->clip[anim]; if (ci < 0) return; BL4Clip c; BL4_AnimGet(&pack, ci, &c); *nf = c.nFrames; u32 nrt; memcpy(&nrt, rt + 4, 4);
  for (u32 i = 0; i < nrt; ++i) { const u8* r = rt + 8 + i * 40; if (!strcmp((const char*)r, c.name)) { u32 n, off; memcpy(&n, r + 32, 4); memcpy(&off, r + 36, 4); *root = (const s32*)(rt + off); *nroot = (int)n; } } }
static BFSet S[4]; static BFWorld W; static BL4Model M[2]; static BL4Pose P[2], PB; static BAITree T;
static void Pose(int s)
{
    const BFFighter& f = W.f[s]; BL4Clip c; BL4_AnimGet(&pack, f.set->clip[f.anim], &c); static BL4Bind bd[2]; BL4_AnimBind(&M[s], &c, &bd[s]);
    int fr = f.fp16; int last = (c.nFrames - 1) << 16; if (fr > last) fr = last; BL4_PoseFromClip(&M[s], &c, &bd[s], fr, 0, &P[s]);
    int el = (int)(((long long)((int)W.now - (int)f.animT0) * 30 * 65536) / 1000);
    if (f.blend > 0 && el >= 0 && el < f.blend * 65536 && f.prevAnim >= 0 && f.set->clip[f.prevAnim] >= 0)
        { BL4Clip pc; BL4_AnimGet(&pack, f.set->clip[f.prevAnim], &pc); BL4Bind pb; BL4_AnimBind(&M[s], &pc, &pb); int pf = (f.prevFrame << 16) + el, pl = (pc.nFrames - 1) << 16; if (pf > pl) pf = pl;
          BL4_PoseFromClip(&M[s], &pc, &pb, pf, 0, &PB); BL4_PoseBlend(&M[s], &PB, &P[s], el / f.blend, &P[s]); }
}
static u32 fb[640 * 480], out32[BL4_SW * BL4_SH]; static u16 zb[640 * 480];
#define COLS 6
#define MAXSH 36
static u8 sheet[COLS * 320 * 240 * 3 * (MAXSH / COLS)]; static int nshot = 0;
static const char* const KCharFiles[15] = { "bruce", "bruce2", "bruce3", "bruce4", "master", "brick", "sinfu", "ken", "loming1", "loming2", "shenlo", "johnson", "smallboy", "chief1", "chief2" };
static const int KListIdx[15] = { 0, 1, 2, 3, 5, 11, 7, 10, 13, 14, 4, 12, 6, 8, 9 };
static const char* ModelOf(int k) { for (int j = 0; j < 15; ++j) if (KListIdx[j] == k) return KCharFiles[j]; return "bruce"; }
static int SetIdx(const char* n) { return !strcmp(n, "kungfu") ? 1 : !strcmp(n, "karate") ? 2 : !strcmp(n, "thai") ? 3 : 0; }
int main(int argc, char** argv)
{
    int n; static BL4Scene sc; u8* d0 = slurp(argv[1], &n); if (BL4_LoadScene(&sc, d0, n)) { printf("scene\n"); return 1; }
    int ca = argc > 3 ? atoi(argv[3]) : 0, cb = argc > 4 ? atoi(argv[4]) : 1, seed = argc > 5 ? atoi(argv[5]) : 1;
    u8* a = slurp("data/anims.bla", &n); BL4_AnimLoad(&pack, a, n); rt = slurp("data/anims.rt", &n);
    u8* cams = slurp("data/cams.bin", &n); u8* cmap = slurp("data/cammap.bin", &n);
    const char* nm[4] = { "brucelee", "kungfu", "karate", "thai" };
    for (int i = 0; i < 4; ++i) { char f[64]; sprintf(f, "data/%s.bset", nm[i]); u8* d = slurp(f, &n); int wb = BF_SetWorkBytes(d, n); BF_SetLoad(&S[i], d, n, malloc(wb), wb); for (int k = 0; k < S[i].nAnim; ++k) S[i].clip[k] = FindClip(S[i].anim[k].clip); }
    u8* td = slurp("data/standard.bait", &n); BAI_Load(&T, td, n);
    BFHooks h = { 0, ClipInfo }; BF_Init(&W, 1, &h); int ch[2] = { ca, cb }; int setIdx[2];
    static const char* files[] = { "bruce", "ken", "brick", "sinfu", "master" };
    for (int s = 0; s < 2; ++s)
        {
        const FightCharDef& cd = KFightChars[ch[s]]; setIdx[s] = SetIdx(cd.set);
        BF_SetFighter(&W, s, &S[setIdx[s]], cd.uniques, cd.nUniques); BF_SetAI(&W, s, &T, (const BFProfile*)cd.prof, cd.nProf, 2);
        BF_SetAI(&W, s, &T, (const BFProfile*)cd.prof, cd.nProf, 2);
        BF_SetFree(&W, s, cd.intro, cd.nIntro, cd.victory, cd.nVictory, cd.defeat);
        if (s == 1) BF_ApplyVersions(&W, KAnmVersions, KNumAnmVersions, KFightChars[ch[0]].skel, KFightChars[ch[1]].skel, FindClipU, 0);
        char f[64]; sprintf(f, "data/%s.blm2", ModelOf(ch[s])); u8* m = slurp(f, &n); if (BL4_Load(&M[s], m, n)) { printf("model %s\n", f); return 1; } BL4_PoseBind(&M[s], &P[s]);
        }
    W.mRng = (unsigned)seed * 77777u + 1;
    BFMatchCfg cfg = { 2, 60, 1, 1, 1, 1, 1, 1, 0 }; u32 t0 = 1000, t = t0; BF_MatchStart(&W, t, &cfg, 0);
    static BL4Ctx C; memset(&C, 0, sizeof(C)); C.fb = fb; C.zb = zb; C.bilinear = 0; C.w = BL4_SW; C.h = BL4_SH;
    s32 dir[3] = { -2 * 65536, 65536, -16384 }; for (int i = 0; i < 3; ++i) { C.light.dir[i] = dir[i]; C.light.col[i] = (s32)(0.65 * 65536); }
    C.light.amb[0] = (s32)(0.45 * 65536); C.light.amb[1] = (s32)(0.45 * 65536); C.light.amb[2] = (s32)(0.30 * 65536);
    BCamDrv drv; BCamDrv_Reset(&drv); int lastSt = -1; int camFrames = 0, camVis = 0, camPhaseFrames[16] = {0}, camPhaseVis[16] = {0}; u32 phaseStart = 0; int shotEvery = 0; u32 shotStart = getenv("SHOTSTART") ? atoi(getenv("SHOTSTART")) : 0, shotStep = getenv("SHOTSTEP") ? atoi(getenv("SHOTSTEP")) : 700;
    while (t < t0 + (getenv("LONG") ? 900000u : 14000u))
        {
        t += 33; BF_Update(&W, t); if (getenv("LONG") && BF_MatchRoundOver(&W)) { if (BF_MatchWinner(&W) >= 0) break; BF_MatchNextRound(&W, t); lastSt = -1; }
        s32 eye[3], tgt[3], focal; int on = BCamDrv_Update(&drv, cams, cmap, &W, setIdx, eye, tgt, &focal);
        if (W.mState != lastSt) { lastSt = W.mState; phaseStart = t; shotEvery = 0; printf("t=%5u state %2d P1 %s | P2 %s  camera %s\n", t - t0, W.mState, W.f[0].set->anim[W.f[0].anim].name, W.f[1].set->anim[W.f[1].anim].name, on ? "ON" : "off"); }
        if (!on && getenv("FIGHTSHOT") && W.mState == BM_FIGHT) { on = 1; int mx = (W.f[0].pos[0] + W.f[1].pos[0]) / 2, my = (W.f[0].pos[1] + W.f[1].pos[1]) / 2; eye[0] = mx; eye[1] = my - 330 * 65536; eye[2] = 130 * 65536; tgt[0] = mx; tgt[1] = my; tgt[2] = 95 * 65536; focal = 231 << 16; }
        if (!on) continue;
        const int anchor = (W.mState == BM_INTRO2 || W.mState == BM_VICT2) ? 1 : 0; const BFFighter& f = W.f[anchor];
        BL4_CamLookAt(&C.cam, eye, tgt, focal >> 16); C.cam.cx = 160 << 16; C.cam.cy = 120 << 16;
        /* visibility of the anchor: its feet position + 100 cm */
        { double ex = eye[0] / 65536.0, ey = eye[1] / 65536.0, ez = eye[2] / 65536.0; double fx = (tgt[0] - eye[0]) / 65536.0, fy = (tgt[1] - eye[1]) / 65536.0, fz = (tgt[2] - eye[2]) / 65536.0; double l = sqrt(fx * fx + fy * fy + fz * fz); fx /= l; fy /= l; fz /= l;
          double rx = fy, ry = -fx, rz = 0; double rl = sqrt(rx * rx + ry * ry); if (rl < 1e-6) { rx = 1; ry = 0; rl = 1; } rx /= rl; ry /= rl; double ux = ry * fz - rz * fy, uy = rz * fx - rx * fz, uz = rx * fy - ry * fx;
          Pose(anchor); int hb = 0; for (int b = 0; b < M[anchor].nBones; ++b) if (!strcmp((const char*)M[anchor].names + b * 24, "head")) hb = b;
          double lx = P[anchor].W[hb][3] / 65536.0, ly = P[anchor].W[hb][7] / 65536.0, lz = P[anchor].W[hb][11] / 65536.0; double yw = f.yaw * 2 * M_PI / 1024.0, cy = cos(yw), sy_ = sin(yw);
          double hx = f.pos[0] / 65536.0 + lx * cy - ly * sy_, hy = f.pos[1] / 65536.0 + lx * sy_ + ly * cy, hz = lz;
          if (getenv("CAMSX")) { double ex_ = ex; (void)ex_; } if (getenv("CAMDBG")) printf("  t=%u head world (%.0f,%.0f,%.0f)\n", t - t0, hx, hy, hz);
          { int tr = getenv("TR") ? atoi(getenv("TR")) : 0; double ox_ = f.pos[0] / 65536.0, oy_ = f.pos[1] / 65536.0, rx_ = hx - ox_, ry_ = hy - oy_, nx_ = rx_, ny_ = ry_; if (tr == 1) nx_ = -rx_; if (tr == 2) ny_ = -ry_; if (tr == 3) { nx_ = -ry_; ny_ = rx_; } if (tr == 4) { nx_ = ry_; ny_ = -rx_; } if (tr == 5) { nx_ = -rx_; ny_ = -ry_; } hx = ox_ + nx_; hy = oy_ + ny_; } double px = hx - ex, py = hy - ey, pz = hz - ez; double z = px * fx + py * fy + pz * fz;
          int vis = 0; if (getenv("CAMSX") && z > 3) printf("  f=%d sx=%.0f sy=%.0f focal=%.0f head=(%.0f,%.0f,%.0f)\n", (int)((t - phaseStart) * 30 / 1000), 160 + focal / 65536.0 * (px * rx + py * ry + pz * rz) / z, 120 - focal / 65536.0 * (px * ux + py * uy + pz * uz) / z, focal / 65536.0, hx, hy, hz); if (z > 3) { double sx = 160 + focal / 65536.0 * (px * rx + py * ry + pz * rz) / z, sy = 120 - focal / 65536.0 * (px * ux + py * uy + pz * uz) / z; vis = sx >= 0 && sx < 320 && sy >= 0 && sy < 240; }
          if (!vis && getenv("CAMDBG")) printf("  invisible t=%u st=%d pos=(%.0f,%.0f) yaw=%d eye=(%.0f,%.0f,%.0f) tgt=(%.0f,%.0f,%.0f)\n", t - t0, W.mState, f.pos[0] / 65536.0, f.pos[1] / 65536.0, f.yaw, ex, ey, ez, tgt[0] / 65536.0, tgt[1] / 65536.0, tgt[2] / 65536.0); camFrames++; camVis += vis; camPhaseFrames[W.mState]++; camPhaseVis[W.mState] += vis; }
        if (nshot < MAXSH && (t - phaseStart) >= (u32)(shotStart + shotEvery * shotStep) && (W.mState == BM_INTRO1 || W.mState == BM_INTRO2 || W.mState == BM_VICT1 || W.mState == BM_VICT2 || (getenv("FIGHTSHOT") && W.mState == BM_FIGHT)) && shotEvery < 6)
            {
            ++shotEvery; Pose(0); Pose(1);
            BL4_Clear(&C, 0); BL4_DrawScene(&C, &sc); if (getenv("SHADOW")) { BL4_ShadowBegin(&C); for (int s = 0; s < 2; ++s) { if (!W.mVisible[s]) continue; s32 pl[12]; BL4_MatYaw(pl, W.f[s].yaw, W.f[s].pos[0], W.f[s].pos[1], 0); BL4_DrawShadow(&C, &M[s], &P[s], pl, 0); } }
            for (int s = 0; s < 2; ++s) { if (!W.mVisible[s]) continue; s32 pl[12]; BL4_MatYaw(pl, W.f[s].yaw, W.f[s].pos[0], W.f[s].pos[1], 0); BL4_DrawModel(&C, &M[s], &P[s], pl); }
            BL4_Resolve(&C, out32, 1); int cx = (nshot % COLS) * 320, cy = (nshot / COLS) * 240;
            for (int y = 0; y < 240; ++y) for (int x = 0; x < 320; ++x) { u32 v = out32[y * 320 + x]; u8* q = &sheet[((cy + y) * (COLS * 320) + cx + x) * 3]; q[0] = (v >> 16) & 255; q[1] = (v >> 8) & 255; q[2] = v & 255; }
            ++nshot;
            }
        }
    printf("camera frames %d, anchor visible in %d (%.0f%%)\n", camFrames, camVis, camFrames ? 100.0 * camVis / camFrames : 0.0);
    for (int i = 0; i < 16; ++i) if (camPhaseFrames[i]) printf("  state %2d: %d/%d visible\n", i, camPhaseVis[i], camPhaseFrames[i]);
    int rows = (nshot + COLS - 1) / COLS; FILE* o = fopen(argv[2], "wb"); fprintf(o, "P6\n%d %d\n255\n", COLS * 320, rows * 240); fwrite(sheet, 1, (size_t)COLS * 320 * rows * 240 * 3, o); fclose(o); return 0;
}

static int FindClipU(void*, const char* name) { return FindClip(name); }
