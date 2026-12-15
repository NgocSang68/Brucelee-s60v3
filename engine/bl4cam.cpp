#include "bl4cam.h"
#include "bl4.h"
#include "bl4fight.h"
static unsigned rd32(const unsigned char* p) { return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24); }
int BCam_Count(const unsigned char* c) { return c ? (int)rd32(c + 4) : 0; }
int BCam_Frames(const unsigned char* c, int idx) { return (int)rd32(c + 8 + 44 * idx + 32); }
int BCam_DummyYaw(int fixedFlag, int anchor, bc_s32 ax, bc_s32 ay, bc_s32 ox, bc_s32 oy)
{
    if (fixedFlag) return anchor ? 512 : 0;
    return (BF_Atan2(oy - ay, ox - ax) + 256) & 1023;
}
int BCam_Eval(const unsigned char* c, int idx, int ms, bc_s32 dx0, bc_s32 dy0, int yaw, bc_s32 eye[3], bc_s32 tgt[3], bc_s32* focal)
{
    const unsigned char* e = c + 8 + 44 * idx; const int nf = (int)rd32(e + 32), fps = (int)rd32(e + 36); const unsigned char* d = c + rd32(e + 40);
    if (ms < 0) ms = 0;
    if (fps > 0 ? ((long long)ms * fps >= (long long)nf * 1000) : (ms >= nf * 33)) return 0;
    long long t16 = ((long long)ms * fps * 65536) / 1000; int fr = (int)(t16 >> 16), fq = (int)(t16 & 65535);
    if (fr >= nf - 1) { fr = nf - 1; fq = 0; }
    const int nx = fr + 1 < nf ? fr + 1 : fr; int v[7];
    for (int i = 0; i < 7; ++i) { int a = (int)rd32(d + fr * 28 + 4 * i), b = (int)rd32(d + nx * 28 + 4 * i); v[i] = a + (int)(((long long)(b - a) * fq) >> 16); }
    const int s = BL4_Sin(yaw & 1023), co = BL4_Cos(yaw & 1023);
    for (int k = 0; k < 2; ++k)
        {
        const int x = v[3 * k], y = v[3 * k + 1], z = v[3 * k + 2]; int* o = k ? tgt : eye;
        o[0] = dx0 + (int)(((long long)x * co - (long long)y * s) >> 16); o[1] = dy0 + (int)(((long long)x * s + (long long)y * co) >> 16); o[2] = z;
        }
    *focal = v[6]; return 1;
}

int BCam_Lookup(const unsigned char* m, int si, int anim)
{
    if (!m || anim < 0) return -1; m += 4;
    for (int k = 0; k < 4; ++k) { int n = (int)rd32(m); if (k == si) return anim < n ? (int)(short)(m[4 + 2 * anim] | (m[5 + 2 * anim] << 8)) : -1; m += 4 + 2 * n + (n & 1) * 2; }
    return -1;
}
static char tolow_c(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int eq_ci(const char* a, const char* b) {
    while (*a && tolow_c(*a) == tolow_c(*b)) { ++a; ++b; }
    return tolow_c(*a) == tolow_c(*b);
}
static int BCam_FindByName(const unsigned char* cams, int ncam, const char* want) {
    for (int i = 0; i < ncam; ++i)
        if (eq_ci((const char*)(cams + 8 + 44 * i), want)) return i;
    return -1;
}
/* Auto-verifies cammap index against active set's clip + "_camera" (31-char truncated to match cams.bin name[32]).
 * Supports grabbed complementary cameras (reads from BF_ActiveSet) + Animations.versions bigguy camera override! */
static int BCam_Resolve(const unsigned char* cams, const unsigned char* cammap, const BFFighter* f, int activeSetIdx)
{
    const BFSet* cs = BF_ActiveSet(f);
    int ci = BCam_Lookup(cammap, activeSetIdx, f->anim);
    if (ci < 0 || !cams || !cs || f->anim < 0 || f->anim >= cs->nAnim) return -1;
    const int ncam = BCam_Count(cams);
    const char* aname = cs->anim[f->anim].name;
    const char* clip = cs->anim[f->anim].clip;
    if (aname && eq_ci(aname, "grab2 sinfu")) {
        /* Authentic brucelee.set / kungfu.set: 'grab2 sinfu' uses clip m04_sp_kck_low with camera m04_sp_pnch_low_camera */
        int si = BCam_FindByName(cams, ncam, "m04_sp_pnch_low_camera");
        if (si >= 0) return si;
    }
    if (clip && clip[0]) {
        /* Authentic Animations.versions: check replaced clip name first (e.g. m01_end_attack_01_forbigguy_cam) */
        const char* vclip = (f->anim < BF_MAXANIM && cs->vClipName[f->anim] && cs->vClipName[f->anim][0]) ? cs->vClipName[f->anim] : 0;
        if (vclip) {
            char vwant[32];
            int vk = 0;
            while (vclip[vk] && vk < 31) { vwant[vk] = tolow_c(vclip[vk]); ++vk; }
            static const char vsuf[8] = "_camera";
            for (int s = 0; s < 7 && vk < 31; ++s) vwant[vk++] = vsuf[s];
            vwant[vk] = 0;
            int vi = BCam_FindByName(cams, ncam, vwant);
            if (vi >= 0) return vi;
        }
        if (f->oppSkelLarge && eq_ci(clip, "m01_end_attack_01")) {
            int bi = BCam_FindByName(cams, ncam, "m01_end_attack_01_forbigguy_cam");
            if (bi >= 0) return bi;
        }
        char want[32];
        int k = 0;
        while (clip[k] && k < 31) { want[k] = tolow_c(clip[k]); ++k; }
        static const char suf[8] = "_camera";
        for (int s = 0; s < 7 && k < 31; ++s) want[k++] = suf[s];
        want[k] = 0;
        if (ci < ncam && eq_ci((const char*)(cams + 8 + 44 * ci), want)) return ci;
        int fi = BCam_FindByName(cams, ncam, want);
        if (fi >= 0) return fi;
    }
    return (ci < ncam) ? ci : -1;
}
void BCamDrv_Reset(BCamDrv* d) { d->idx = -1; d->seq[0] = d->seq[1] = -1; d->lastState = -1; d->active = 0; d->t0 = 0; d->dx = d->dy = 0; d->yaw = 0; }
int BCamDrv_Update(BCamDrv* d, const unsigned char* cams, const unsigned char* cammap, const BFWorld* w, const int setIdx[2], bc_s32 eye[3], bc_s32 tgt[3], bc_s32* focal)
{
    if (!cams || !cammap || !w->mActive) { d->active = 0; d->lastState = -1; return 0; }
    const int st = w->mState;
    if (st != d->lastState)
        {
        const int o = d->lastState;
        /* Exact CBeatEmUpGame::SetState: case 7 (BM_P1WIN) does NOT call StopCameraAnimation so finisher cameras play out! */
        if ((o == BM_INTRO1 || o == BM_INTRO2) || st == BM_READY || st == BM_REPLAY || st == BM_P2WIN || st == BM_VICT1 || st == BM_VICT2 || st == BM_IDLE) d->active = 0;
        d->lastState = st;
        }
    if (st == BM_REPLAY) return 0;
    int anchor, fixedFlag;
    if (st == BM_INTRO1 || st == BM_VICT1 || st == BM_IDLE) { anchor = 0; fixedFlag = 1; }
    else if (st == BM_INTRO2 || st == BM_VICT2) { anchor = 1; fixedFlag = 1; }
    else { anchor = w->mHuman < 0 ? 0 : w->mHuman; fixedFlag = 0; }
    const BFFighter& f = w->f[anchor];
    if ((int)f.animSeq != d->seq[anchor])
        {                                                                  /* new animation of the anchor: the 'camera started' flag (CFighter byte 0x19e) is per animation */
        d->seq[anchor] = (int)f.animSeq;
        if (fixedFlag) d->active = 0;
        const int activeSetIdx = f.grabbed ? setIdx[1 - anchor] : setIdx[anchor];
        const int ci = BCam_Resolve(cams, cammap, &f, activeSetIdx);
        if (ci >= 0 && ci < BCam_Count(cams))
            {
            d->idx = ci; d->active = 1;
            d->t0 = f.animT0;
            d->dx = f.animStartPos[0]; d->dy = f.animStartPos[1];
            if (!fixedFlag && f.animStartPos[0] == f.oppStartPos[0] && f.animStartPos[1] == f.oppStartPos[1])
                d->yaw = f.yaw & 1023;
            else
                d->yaw = BCam_DummyYaw(fixedFlag, anchor, f.animStartPos[0], f.animStartPos[1], f.oppStartPos[0], f.oppStartPos[1]);
            }
        else if (!fixedFlag && d->active)
            {
            /* If anchor got hit/knocked down/stunned or returned to idle out of an animated camera move,
               return to live fighter-tracking camera immediately so fighters are never stranded off-screen! */
            const BFSet* cs = BF_ActiveSet(&f);
            if (cs && f.anim >= 0 && f.anim < cs->nAnim && !f.grabbed)
                {
                u8 pose = cs->anim[f.anim].pose;
                if (pose == BP_LAYING || pose == BP_STUN || BF_AnimIn(&f, BC_IDLE) || f.hitFlag || f.health == 0) d->active = 0;
                }
            }
        }
    if (!d->active) return 0;
    int camMs = (int)(w->now - d->t0);
    if (w->devPreview && w->devPreviewHold)
        {
        const unsigned char* ce = cams + 8 + 44 * d->idx;
        const int nf = (int)rd32(ce + 32), fps = (int)rd32(ce + 36);
        const int lastFr = (nf > 0) ? (nf - 1) : 0;
        const int maxMs = (fps > 0) ? (int)(((long long)lastFr * 1000) / fps) : (lastFr * 33);
        if (camMs > maxMs) camMs = maxMs;
        }
    if (!BCam_Eval(cams, d->idx, camMs, d->dx, d->dy, d->yaw, eye, tgt, focal)) { d->active = 0; return 0; }
    return 1;
}
