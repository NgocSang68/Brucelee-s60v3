/* bl4fight.cpp - see bl4fight.h.  Every function names the ORIGINAL function it re-implements (krm::CFighter::...). */
#include "bl4fight.h"
#include "bl4rootrot.h"

static int istrcmp(const char* a, const char* b) { while (*a && *a == *b) { ++a; ++b; } return (u8)*a - (u8)*b; }
static char tolow_bf(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }
static int istrcmpi(const char* a, const char* b) { while (*a && tolow_bf(*a) == tolow_bf(*b)) { ++a; ++b; } return (u8)tolow_bf(*a) - (u8)tolow_bf(*b); }
static u32 rd32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }

const BFSet* BF_ActiveSet(const BFFighter* f) { return (f && f->curSet) ? f->curSet : (f ? f->set : 0); }

/* ------------------------------------------------------------------ set loading */
static int BF_Hdr(const u8* d, int len, u32* h)
{
    if (len < 48 || d[0] != 'B' || d[1] != 'S' || d[2] != 'E' || d[3] != 'T') return -1;
    for (int i = 0; i < 12; ++i) h[i] = rd32(d + i * 4);
    if (h[1] != 2 || h[2] > BF_MAXANIM || h[3] > BF_MAXLINK) return -1;
    return 0;
}
/* does link li apply to animation ai (original LoadFightingSet: 'from' = that animation, 'from_group' = every animation that has the group) */
static int LinkApplies(const BFSet* s, int li, int ai)
{
    const BFLinkRec* L = &s->link[li];
    if (L->from >= 0) return L->from == ai;
    if (L->fromGroup < 0) return 0;
    const BFAnimRec* a = &s->anim[ai];
    for (int g = 0; g < a->nG; ++g) if (s->grp[a->gStart + g].id == L->fromGroup) return 1;
    return 0;
}
int BF_SetWorkBytes(const u8* d, int len)
{
    u32 h[12]; if (BF_Hdr(d, len, h)) return -1;
    BFSet t; t.nAnim = h[2]; t.nLink = h[3]; t.anim = (const BFAnimRec*)(d + h[5]); t.grp = (const BFGroupRec*)(d + h[6]); t.link = (const BFLinkRec*)(d + h[9]);
    int n = 0;
    for (int a = 0; a < t.nAnim; ++a) for (int l = 0; l < t.nLink; ++l) n += LinkApplies(&t, l, a);
    return ((t.nAnim + 1) + n) * 2 + 8;
}
int BF_SetLoad(BFSet* s, const u8* d, int len, void* work, int workLen)
{
    u32 h[12]; if (BF_Hdr(d, len, h)) return -1;
    if (workLen < BF_SetWorkBytes(d, len)) return -2;
    s->nAnim = h[2]; s->nLink = h[3]; s->nStr = h[4];
    s->anim = (const BFAnimRec*)(d + h[5]); s->grp = (const BFGroupRec*)(d + h[6]); s->imp = (const BFImpactRec*)(d + h[7]);
    s->uniq = (const u16*)(d + h[8]); s->link = (const BFLinkRec*)(d + h[9]); s->str = (const char*)(d + h[9] + 80 * s->nLink);
    s->snd = (const BFSndRec*)(d + h[10]); s->sndRange = (const u16*)(d + h[11]); s->nSnd = (int)((h[11] - h[10]) / 8);
    u16* st = (u16*)work; u16* ix = st + s->nAnim + 1; int n = 0;
    for (int a = 0; a < s->nAnim; ++a)
        {
        st[a] = (u16)n;
        for (int l = 0; l < s->nLink; ++l) if (LinkApplies(s, l, a)) ix[n++] = (u16)l;
        }
    st[s->nAnim] = (u16)n; s->lstart = st; s->lidx = ix;
    for (int i = 0; i < BF_MAXANIM; ++i) { s->clip[i] = -1; s->vClipName[i] = 0; }
    return 0;
}
int BF_FindAnim(const BFSet* s, const char* name) { for (int i = 0; i < s->nAnim; ++i) if (!istrcmp(s->anim[i].name, name)) return i; return -1; }
int BF_FindStr(const BFSet* s, const char* str) { for (int i = 0; i < s->nStr; ++i) if (!istrcmp(s->str + 32 * i, str)) return i; return -1; }

/* ------------------------------------------------------------------ small math (zero __aeabi_ldivmod!) */
static u32 isqrt32_bf(u32 x) {
    u32 r = 0, b = 1u << 30;
    while (b > x) b >>= 2;
    while (b) { if (x >= r + b) { x -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; }
    return r;
}
static s64 Hypot64(s64 dx, s64 dy) {
    u64 ax = dx < 0 ? (u64)(-dx) : (u64)dx;
    u64 ay = dy < 0 ? (u64)(-dy) : (u64)dy;
    u64 m = ax | ay;
    if (!m) return 0;
    int sh = 0;
    while (m >= 32768u) { m >>= 1; ++sh; }
    u32 x = (u32)(ax >> sh), y = (u32)(ay >> sh);
    return (s64)isqrt32_bf(x * x + y * y) << sh;
}
static void Unit2D14(s64 dx, s64 dy, s64 d, s32* ux14, s32* uy14) {
    if (d <= 0) { *ux14 = 16384; *uy14 = 0; return; }
    u64 ad = (u64)d;
    int sh = 0;
    while (ad > 0xFFFFu) { ad >>= 1; ++sh; }
    if (!ad) ad = 1;
    s32 x = (s32)(dx >> sh), y = (s32)(dy >> sh);
    *ux14 = (x * 16384) / (s32)ad;
    *uy14 = (y * 16384) / (s32)ad;
}
static inline s32 Div10Pos(s64 v) {
    if (v <= 0) return 0;
    return (s32)(((u64)v * 0xCCCCCCCDull) >> 35);
}
int BF_Atan2(s32 y, s32 x)
{
    u32 ay = y < 0 ? (u32)(-(s64)y) : (u32)y;
    u32 ax = x < 0 ? (u32)(-(s64)x) : (u32)x;
    if (!ax && !ay) return 0;
    u32 a = ax < ay ? ax : ay, b = ax < ay ? ay : ax;
    while (b > 0xFFFFu) { a >>= 1; b >>= 1; }
    s32 z = (s32)((a << 16) / b);                                         /* 0..1 in 16.16 */
    s64 zz = z, one_z = 65536 - zz;
    s64 uu = (128 * zz) + ((89 * zz * one_z) >> 17);                      /* 44.5 = 89/2 :  128*z + 44.5*z*(1-z), result 16.16 */
    int r = (int)(uu >> 16);
    if (ay > ax) r = 256 - r;
    if (x < 0) r = 512 - r;
    if (y < 0) r = -r;
    return r & 1023;
}
static int DistCm16(const BFFighter* a, const BFFighter* b)
{
    return (int)Hypot64((s64)a->pos[0] - b->pos[0], (s64)a->pos[1] - b->pos[1]);
}
static int RadiusOf(const BFFighter* f)                                                                           /* CFighter::GetRadius (0x1b03d0): anim.radius * radiusscale */
{
    const BFSet* cs = BF_ActiveSet(f);
    s32 sc = f->rad16 > 0 ? f->rad16 : 65536;
    return Div10Pos((s64)cs->anim[f->anim].radius10 * sc);
}

int BF_IsBlocking(const BFFighter* f) { return (BF_ActiveSet(f)->anim[f->anim].cats >> BC_BLOCK) & 1; }           /* CFighter::IsBlocking */
int BF_AnimIn(const BFFighter* f, int cat) { return (BF_ActiveSet(f)->anim[f->anim].cats >> cat) & 1; }
static int InGroup(const BFFighter* f, int gid)                                                                  /* CAnimationDescr::BelongsToGroup */
{
    const BFSet* cs = BF_ActiveSet(f);
    const BFAnimRec* a = &cs->anim[f->anim];
    for (int g = 0; g < a->nG; ++g) if (cs->grp[a->gStart + g].id == gid) return 1;
    return 0;
}
static int AttackDamage(const BFFighter* f)                                                                      /* CFighter::AttackDamage (0x1b0358) */
{
    if (f->curImp < 0) return 0;
    const BFSet* cs = BF_ActiveSet(f);
    int d = cs->imp[cs->anim[f->anim].iStart + f->curImp].damage;
    s32 mul = f->dmgMul16 > 0 ? f->dmgMul16 : 65536;
    if (mul == 65536) return d;
    return (int)(((s64)d * mul) >> 16);
}
static const BFImpactRec* CurImp(const BFFighter* f)  { const BFSet* cs = BF_ActiveSet(f); return f->curImp  < 0 ? 0 : &cs->imp[cs->anim[f->anim].iStart + f->curImp]; }
static const BFImpactRec* NextImp(const BFFighter* f) { const BFSet* cs = BF_ActiveSet(f); return f->nextImp < 0 ? 0 : &cs->imp[cs->anim[f->anim].iStart + f->nextImp]; }
static int IsInCounterTime(const BFFighter* f)
{
    const BFAnimRec* a = &BF_ActiveSet(f)->anim[f->anim];
    return (u32)a->counter[0] <= (u32)f->frame && (u32)f->frame <= (u32)a->counter[1];       /* unsigned compare as the original: -1 = never */
}

/* ------------------------------------------------------------------ keys */
void BF_ClearInput(BFWorld* w, int slot) { w->in[slot].nEv = 0; w->in[slot].held = 0; }
static void ConsumeAllEvents(BFWorld* w, int slot)                                                            /* CBeatEmUpGame::ConsumeAllKeyEvents (0x186a50): keeps held key status intact! */
{
    BFInput* in = &w->in[slot];
    for (int e = 0; e < in->nEv; ++e) in->ev[e].consumed = 1;
}
static void PushEv(BFInput* in, int key, u32 t)
{
    /* Exact CBeatEmUpGame::VirtualKeyEvent: keeps last 25 events (0x18 < count -> pop front) */
    const int cap = (BF_MAXEV > 25) ? 25 : BF_MAXEV;
    if (in->nEv >= cap) { for (int i = 1; i < in->nEv; ++i) in->ev[i - 1] = in->ev[i]; in->nEv = cap - 1; }
    in->ev[in->nEv].key = (u8)key; in->ev[in->nEv].consumed = 0; in->ev[in->nEv].t = t; in->nEv++;
}
static void VKey(BFInput* in, int vk, int down, u32 t)                                                       /* CBeatEmUpGame::VirtualKeyEvent */
{
    if (down) { in->held |= 1u << vk; PushEv(in, vk, t); }
    else { in->held &= ~(1u << vk); PushEv(in, vk | 0x80, t); }
}
void BF_PhysKey(BFWorld* w, int slot, int phys, int down, u32 now)
{
    BFInput* in = &w->in[slot]; BFFighter* me = &w->f[slot]; int m = me->mirror;
    if (down && (phys == BP_UP || phys == BP_LEFT || phys == BP_RIGHT))
        {
        const BFSet* cs = BF_ActiveSet(me);
        if (cs && !me->grabbed && me->anim >= 0 && me->anim < cs->nAnim &&
            cs->anim[me->anim].pose == BP_LAYING && !((cs->anim[me->anim].cats >> BC_ATTACK) & 1))
            {
            me->standupReqMs = now ? now : 1u;
            }
        }
    switch (phys)
        {
        case BP_LEFT:  VKey(in, m ? BK_RIGHT : BK_LEFT, down, now); break;                 /* leftkey mirrorkey=right (input.config) */
        case BP_RIGHT: VKey(in, m ? BK_LEFT : BK_RIGHT, down, now); break;
        case BP_UP:    VKey(in, BK_UP, down, now); VKey(in, m ? BK_OUT : BK_IN, down, now); break;     /* the up key emits 'up' and 'in' (mirror: out) */
        case BP_DOWN:  VKey(in, BK_DOWN, down, now); VKey(in, m ? BK_IN : BK_OUT, down, now); break;
        case BP_A: VKey(in, BK_A, down, now); break;
        case BP_B: VKey(in, BK_B, down, now); break;
        case BP_C: VKey(in, BK_C, down, now); break;
        case BP_D: VKey(in, BK_D, down, now); break;
        case BP_F: VKey(in, BK_F, down, now); break;
        }
}
static int InputSequenceCheck(const u8* seq, int n, const BFInput* in)                                       /* CFighter::InputSequenceCheck */
{
    int i = 0, j = 1;
    while (i < n)
        {
        if (in->nEv <= j - 1) break;
        const BFEvent* e = &in->ev[(in->nEv - 1) - (j - 1)];
        if (seq[(n - 1) - i] == e->key) { j++; if (!e->consumed) i++; } else j++;
        }
    return i >= n;
}
static int InputStatusCheck(const u8* st, int n, const BFInput* in)                                          /* CFighter::InputStatusCheck */
{
    for (int i = 0; i < n; ++i)
        {
        int key = st[i * 2], want = st[i * 2 + 1];                                                          /* 0 pressed, 1 released */
        if (key == BK_IMPOSSIBLE || key == BK_ACCLEFT || key == BK_ACCRIGHT) return 0;                     /* never produced by a keyboard */
        int pressed = (in->held >> key) & 1;
        if (pressed == want) return 0;
        }
    return 1;
}
static void ConsumeEvents(const u8* seq, int n, BFInput* in)                                                 /* CFighter::ConsumeEvents */
{
    int k = n - 1, e = in->nEv - 1;
    while (k >= 0 && e >= 0)
        {
        BFEvent* ev = &in->ev[e--];
        if (!ev->consumed && seq[k] == ev->key) { ev->consumed = 1; --k; }
        }
}
/* Exact CLinkDescr::HasPressInKeySequenceOrStatus (0x1cf6f0 / ParseFromKDF L862-888): used by CFighter::DummyUpdate */
static int HasPressInLink(const BFLinkRec* L, int scheme)
{
    const u8* q = L->seq[scheme];
    if (q[0] > 0) return 1;                                                                /* all keysequence entries in all 4 sets start with 'press' */
    const u8* st = L->stat[scheme];
    for (int i = 0; i < st[0]; ++i) if (st[1 + i * 2 + 1] == BS_PRESSED) return 1;         /* any key status requiring 'pressed' */
    return 0;
}

/* ------------------------------------------------------------------ animation & root motion */
static void RootAt(const BFFighter* f, int fp16, s32 out[3])
{
    out[0] = out[1] = out[2] = 0;
    if (!f->root || f->nRoot <= 0) return;
    int i = fp16 >> 16, fr = fp16 & 65535;
    if (i >= f->nRoot - 1) { i = f->nRoot - 1; fr = 0; }
    const s32* a = f->root + 3 * i; const s32* b = f->root + 3 * (i + 1 > f->nRoot - 1 ? f->nRoot - 1 : i + 1);
    for (int c = 0; c < 3; ++c) out[c] = (s32)((a[c] + (((s64)(b[c] - a[c]) * fr) >> 16)) * 16);              /* cm*4096 -> 16.16 cm */
}
static void FindRootRot(const char* clipName, const s16** outPtr, int* outN)
{
    *outPtr = 0; *outN = 0;
    if (!clipName || !clipName[0]) return;
    for (int i = 0; i < KNumRootRot; ++i)
        if (!istrcmpi(KRootRotTab[i].name, clipName)) { *outPtr = KRootRotData + KRootRotTab[i].off; *outN = KRootRotTab[i].n; return; }
}
/* Unwrapped Z-axis root rotation at fractional frame fp16, returned in integer 1/1024 turns (exact rounding, zero cumulative drift!) */
static int RootRot1024(const BFFighter* f, int fp16)
{
    if (!f->rootRot || f->nRootRot <= 0) return 0;
    int i = fp16 >> 16, fr = fp16 & 65535;
    if (i < 0) { i = 0; fr = 0; }
    if (i >= f->nRootRot - 1) { i = f->nRootRot - 1; fr = 0; }
    int a = f->rootRot[i], b = f->rootRot[i + 1 < f->nRootRot ? i + 1 : i];
    int v16 = a + (int)(((s64)(b - a) * fr) >> 16);                                        /* 16384 = 1 full turn -> >> 4 = 1024 */
    return (v16 >= 0) ? ((v16 + 8) >> 4) : -(((-v16) + 8) >> 4);
}
static void ApplyLinkNow(BFWorld* w, BFFighter* me, BFFighter* opp, const BFLinkRec* L, u32 now);
static void SetAnimation(BFWorld* w, BFFighter* me, int anim, u32 now, int entry, int blend)                 /* CFighter::SetAnimation (0x1b6e94) */
{
    const BFSet* cs = BF_ActiveSet(me);
    if (!cs || anim < 0 || anim >= cs->nAnim) return;
    const int prevPose = (me->anim >= 0 && me->anim < cs->nAnim) ? (int)cs->anim[me->anim].pose : -1;
    me->prevClip = me->curClip;
    me->curClip = (anim >= 0 && anim < cs->nAnim) ? cs->clip[anim] : -1;
    me->prevAnim = me->anim; me->prevFrame = me->frame; me->prevFp16 = me->fp16; me->blend = blend; me->animSeq++; me->animT0 = now;
    me->animStartPos[0] = me->pos[0]; me->animStartPos[1] = me->pos[1];
    {
        const BFFighter* opp = &w->f[1 - me->slot];
        me->oppStartPos[0] = opp->pos[0]; me->oppStartPos[1] = opp->pos[1];
    }
    me->anim = anim; me->pendLink = -1; me->sndNext = 0; me->countedImpAnim = 0;
    {
        u16 cats = cs->anim[anim].cats;
        int newPose = (int)cs->anim[anim].pose;
        if ((cats >> BC_ATTACK) & 1)  me->statAttacks++;
        if ((cats >> BC_BLOCK) & 1)   me->statBlocks++;
        if ((cats >> BC_STUN) & 1)    me->statStuns++;
        if ((cats >> BC_COUNTER) & 1) { me->counterFlag = 1; me->statCounters++; }
        if ((cats >> BC_SPECIAL) & 1) me->statSpecials++;
        if ((cats >> BC_ENDMOVE) & 1) me->statEndMoves++;
        if ((cats >> BC_GRAB) & 1)    me->statGrabs++;
        if (me->infHealth && !istrcmp(cs->anim[anim].name, "idle")) me->health = 100;    /* CFighter::SetAnimation (0x1b78a0): Training mode HP restore on 'idle' ONLY */
        if (me->infRage) me->rage = 100;
        if (newPose == BP_STAND || me->health <= 0) me->standupReqMs = 0u;
        /* Consume stale pre-knockdown attack presses when landing in laying idle (preserves early 2/4/6 standup press!),
           and consume all queued events when standing up from laying -> stand (prevents standup key leaking into combos/sidestep). */
        if (newPose == BP_LAYING && ((cats >> BC_IDLE) & 1))
            {
            BFInput* in = &w->in[me->slot];
            for (int e = 0; e < in->nEv; ++e)
                {
                u8 k = in->ev[e].key & 0x7Fu;
                if (k >= BK_A && k <= BK_F) in->ev[e].consumed = 1;
                }
            }
        else if (prevPose == BP_LAYING && newPose == BP_STAND)
            {
            BFInput* in = &w->in[me->slot];
            for (int e = 0; e < in->nEv; ++e) in->ev[e].consumed = 1;
            }
    }
    me->lastDamaged = 0; me->curImp = me->nextImp = -1;                                  /* this[0x16c]=0, 0x164=0, 0x168=0 */
    me->frame = entry;
    {
        u32 entryMs = ((u32)entry * 1000u + 15u) / 30u;                                  /* start = now - entry * 33.33 ms (safe against t<entryMs) */
        me->start = (now >= entryMs) ? (now - entryMs) : 0u;
    }
    int nf = 0; me->root = 0; me->nRoot = 0;
    if (w->hooks.clipInfo) w->hooks.clipInfo(w->hooks.user, cs, anim, &nf, &me->root, &me->nRoot);
    if (nf <= 0) nf = cs->anim[anim].facing[1] > 0 ? cs->anim[anim].facing[1] : 1;
    me->total = nf; me->fp16 = entry << 16;
    RootAt(me, me->fp16, me->rootPrev);
    /* CFighter::SetAnimation (0x1b7200): capture animStartRot + prevRootRot for UpdatePositionWithRootDisplacement */
    {
        const char* cn = (anim < BF_MAXANIM && cs->vClipName[anim] && cs->vClipName[anim][0]) ? cs->vClipName[anim] : cs->anim[anim].clip;
        FindRootRot(cn, &me->rootRot, &me->nRootRot);
        me->rootBaseYaw = me->yaw;
        me->rootRotApplied = RootRot1024(me, me->fp16);
    }
    int r = me->rage + cs->anim[anim].rage10 / 10;                                       /* IncreaseRage(anim.rage) */
    me->rage = r < 0 ? 0 : (r > 100 ? 100 : r);
    if (w->mActive && w->mState == BM_FIGHT)                                             /* CFighter::SetAnimation replay recorder */
        {
        if (me->nRep >= BF_MAXREPLAY)
            {
            for (int k = 1; k < BF_MAXREPLAY; ++k) me->rep[k - 1] = me->rep[k];
            me->nRep = BF_MAXREPLAY - 1;
            }
        BFReplayRec* rec = &me->rep[me->nRep++];
        rec->pos[0] = me->pos[0]; rec->pos[1] = me->pos[1];
        rec->yaw = (s16)me->yaw; rec->anim = (s16)anim; rec->tMs = now; rec->grabbed = (u8)me->grabbed;
        rec->blend = (u8)(blend < 0 ? 0 : (blend > 255 ? 255 : blend));
        rec->entryFrame = (u8)(entry < 0 ? 0 : (entry > 255 ? 255 : entry));
        rec->pad = 0;
        }
}
static void DamageReceiveCheck(BFWorld* w, BFFighter* me, BFFighter* opp, u32 now);
static void SoundUpdate(BFWorld* w, int slot);
static void BasicUpdate(BFWorld* w, BFFighter* me, BFFighter* opp, u32 now)                                  /* CFighter::BasicUpdate (0x1b8330) */
{
    u32 el = (now >= me->start) ? (now - me->start) : 0u;
    if (el > 1000000u) el = 1000000u;
    /* Exact (el * 30 * 65536) / 1000 = el * 1966 + (el * 2) / 25 (zero __aeabi_ldivmod!) */
    s64 fp = (s64)el * 1966 + (s64)((el * 2u) / 25u);
    if (fp > (s64)me->total * 65536) fp = (s64)me->total * 65536;
    me->fp16 = (int)fp; me->frame = (int)(fp >> 16);
    const BFSet* cs = BF_ActiveSet(me);
    const BFAnimRec* a = &cs->anim[me->anim];
    me->curImp = me->nextImp = -1;                                                       /* impact windows */
    for (int i = 0; i < a->nI; ++i)
        {
        const BFImpactRec* im = &cs->imp[a->iStart + i];
        if (im->start <= me->frame) { if (im->end < me->frame) continue; me->curImp = i; }
        if (im->end < me->frame) continue;
        if (i == 0 || cs->imp[a->iStart + i - 1].end <= me->frame) me->nextImp = i;
        }
    /* Authentic CFighter::BasicUpdate (0x1b8330 L142213): consecutive attacks of the same height (resets to 0 on height change!) */
    if (me->nextImp >= 0 && !me->countedImpAnim)
        {
        int h = cs->imp[a->iStart + me->nextImp].height;
        if (h == me->lastImpHeight) me->sameHeightCount++;
        else { me->lastImpHeight = h; me->sameHeightCount = 0; }
        me->countedImpAnim = 1;
        }
    /* Exact CFighter::BasicUpdate order: FacingUpdate -> RootDisplacement (rot + pos) -> UpdateOppRelativeOrientation -> pendLink -> grabbed DamageReceiveCheck */
    if ((u32)a->facing[0] <= (u32)me->frame && (u32)me->frame <= (u32)a->facing[1])      /* FacingUpdate (0x1b170c) + RegisterFacingRotationDelta */
        {
        s32 dx = opp->pos[0] - me->pos[0], dy = opp->pos[1] - me->pos[1];
        if (dx || dy)
            {
            int oldYaw = me->yaw;
            int newYaw = BF_Atan2(dx, -dy);
            me->yaw = newYaw;
            me->rootBaseYaw = (me->rootBaseYaw + (newYaw - oldYaw)) & 1023;              /* accumulate facing delta into root displacement basis */
            }
        }
    if (me->frame < me->total - 1)                                                       /* UpdatePositionWithRootDisplacement (0x1b1934) */
        {
        if (me->rootRot && me->nRootRot > 0)
            {
            int rr = RootRot1024(me, me->fp16);
            int dYaw = rr - me->rootRotApplied;
            if (dYaw) { me->yaw = (me->yaw + dYaw) & 1023; me->rootRotApplied = rr; }
            }
        s32 r[3]; RootAt(me, me->fp16, r);
        s32 ds = me->disp16 > 0 ? me->disp16 : 65536;
        s32 d0 = (s32)(((s64)(r[0] - me->rootPrev[0]) * ds) >> 16);
        s32 d1 = (s32)(((s64)(r[1] - me->rootPrev[1]) * ds) >> 16);
        me->rootPrev[0] = r[0]; me->rootPrev[1] = r[1]; me->rootPrev[2] = r[2];
        /* Exact 0x1b1934: rotate root delta by animStartRot * facingDeltaAccum (rootBaseYaw), NOT post-rootRot yaw! */
        s32 c = BL4_Cos(me->rootBaseYaw & 1023), s = BL4_Sin(me->rootBaseYaw & 1023);
        me->pos[0] += (s32)(((s64)d0 * c - (s64)d1 * s) >> 16);
        me->pos[1] += (s32)(((s64)d0 * s + (s64)d1 * c) >> 16);
        }
    {   /* UpdateOppRelativeOrientation (0x1b10b0): dot((sin(yaw), -cos(yaw)), opp - me) */
        s32 fx = BL4_Sin(me->yaw & 1023), fy = -BL4_Cos(me->yaw & 1023);
        s64 dot = ((s64)fx * (opp->pos[0] - me->pos[0]) + (s64)fy * (opp->pos[1] - me->pos[1])) >> 16;
        me->oppRelDot = (dot > 0x7FFFFFFF) ? 0x7FFFFFFF : (dot < -0x7FFFFFFF ? -0x7FFFFFFF : (int)dot);
    }
    if (me->pendLink >= 0 && me->frame >= me->pendFrame)                                 /* delayed link (FollowLink waited for linking_frame) */
        {
        const BFLinkRec* L = &cs->link[me->pendLink];
        me->pendLink = -1;
        ApplyLinkNow(w, me, opp, L, now);
        if (!me->grabbed) DamageReceiveCheck(w, me, opp, now);
        }
    if (me->grabbed) DamageReceiveCheck(w, me, opp, now);                                /* BasicUpdate L2499-2505: grabbed fighters receive grab/finisher impacts */
    SoundUpdate(w, me->slot);                                                            /* Exact CFighter::BasicUpdate (L142266): fires before FollowLink so final-frame SFX never drop! */
    if (me->lastHitT + 1000 <= now) me->hitCombo = 0;
}
static void DamageReceiveCheck(BFWorld* w, BFFighter* me, BFFighter* opp, u32 now)                          /* CFighter::DamageReceiveCheck (0x1b548c) */
{
    if (opp->curImp < 0) return;                                                         /* IsAttacking(opp) */
    if (!InGroup(me, BG_RECEIVEDAMAGE)) return;
    if (opp->curImp < opp->lastDamaged) return;                                          /* this impact was already counted */
    w->hitTime = now; w->nHits++;                                                        /* CFighter flag 0x177: the camera shakes (CameraUpdate) */
    opp->lastHitT = now; opp->hitCombo++;                                                /* SuccesfulAttackCallback */
    me->hitFlag = 1;
    int hp = me->health - AttackDamage(opp);                                             /* ModifyHealth(-AttackDamage) */
    if (me->immortal && hp < 1) hp = 1;                                                  /* TrainingSetStep inmortal_dummy */
    me->health = hp < 0 ? 0 : (hp > 100 ? 100 : hp);
    opp->lastDamaged = opp->curImp + 1;
}
static int CheckConditions(const BFFighter* me, const BFFighter* opp, const BFLinkRec* L)                  /* CFighter::CheckConditions (0x1b3920) */
{
    int ok = 1; const BFImpactRec* oc = CurImp(opp); const BFImpactRec* on = NextImp(opp);
    const BFSet* ocs = BF_ActiveSet(opp);
    for (int i = 0; i < L->nCond; ++i)
        {
        switch (L->cond[i])
            {
            case BCO_IMPACT:
                if (!oc) return 0;                                                       /* IsAttacking(opp) */
                {
                s32 osc = opp->rad16 > 0 ? opp->rad16 : 65536;                           /* CFighter::CheckConditions: impact.radius * opp->radScale + me->GetRadius() */
                if (DistCm16(me, opp) > Div10Pos((s64)oc->radius10 * osc) + RadiusOf(me) || opp->lastDamaged > opp->curImp) ok = 0;
                }
                break;
            case BCO_OPPATTACKHEIGHTHIGH: if (!on || on->height != BH_HIGH) ok = 0; break;             /* note: uses 0x168 (next impact), as the original */
            case BCO_OPPATTACKHEIGHTMED:  if (!oc || oc->height != BH_MEDIUM) ok = 0; break;
            case BCO_OPPATTACKHEIGHTLOW:  if (!oc || oc->height != BH_LOW) ok = 0; break;
            case BCO_OPPATTACKSTRENGTHNORMAL: if (!oc || oc->strength != BST_NORMAL) ok = 0; break;
            case BCO_OPPATTACKSTRENGTHMEDIUM: if (!oc || oc->strength != BST_MEDIUM) ok = 0; break;
            case BCO_OPPATTACKSTRENGTHHARD:   if (!oc || oc->strength != BST_HARD) ok = 0; break;
            case BCO_OPPATTACKSTRENGTHBRUTAL: if (!oc || oc->strength != BST_BRUTAL) ok = 0; break;
            case BCO_OPPATTACKDIRFRONTAL:  if (!oc || oc->dir != BD_FRONTAL) ok = 0; break;
            case BCO_OPPATTACKDIRFROMLEFT: if (!oc || oc->dir != BD_FROMLEFT) ok = 0; break;
            case BCO_OPPATTACKDIRFROMRIGHT: if (!oc || oc->dir != BD_FROMRIGHT) ok = 0; break;
            case BCO_OPPATTACKDIRFROMABOVE: if (!oc || oc->dir != BD_FROMABOVE) ok = 0; break;
            case BCO_OPPNOTBLOCKING: if (BF_IsBlocking(opp)) ok = 0; break;
            case BCO_OPPPOSESTAND: if (ocs->anim[opp->anim].pose != BP_STAND) ok = 0; break;
            case BCO_OPPPOSESTUN:  if (ocs->anim[opp->anim].pose != BP_STUN) ok = 0; break;
            case BCO_OPPPOSELAYING: if (ocs->anim[opp->anim].pose != BP_LAYING) ok = 0; break;
            case BCO_MAXRAGE: if (me->rage < 100 && !me->infRage) ok = 0; break;
            case BCO_RAGE2THIRDS: if (me->rage < 66 && !me->infRage) ok = 0; break;
            case BCO_RAGETHIRD: if (me->rage < 33 && !me->infRage) ok = 0; break;
            case BCO_COUNTERTIME: if (!IsInCounterTime(opp)) ok = 0; break;
            case BCO_GRABDISTANCE: if (DistCm16(me, opp) > RadiusOf(opp) + RadiusOf(me) + 25 * 65536) ok = 0; break;
            case BCO_HEALTHZERO: if (me->immortal || me->health > AttackDamage(opp)) ok = 0; break;
            default: break;
            }
        }
    return ok;
}
static int TimeWindowCheck(const BFFighter* me, const BFLinkRec* L)                                          /* CFighter::TimeWindowCheck (0x1b1ee0) */
{
    if (L->fromGroup < 0) return (u32)L->time0 <= (u32)me->frame && (u32)me->frame <= (u32)L->time1;
    const BFSet* cs = BF_ActiveSet(me);
    const BFAnimRec* a = &cs->anim[me->anim];
    for (int g = 0; g < a->nG; ++g)
        {
        const BFGroupRec* G = &cs->grp[a->gStart + g];
        if (G->id == L->fromGroup) return (u32)G->start <= (u32)me->frame && (u32)me->frame <= (u32)G->end;
        }
    return 0;
}
static void SetFightersPosForGrab(BFFighter* a, BFFighter* b, s32 dist16)                                    /* CFighter::SetFightersPosForGrab (0x1b1360), centre=TRUE verified in ARM 0x1a81d0 */
{
    { s32 mx = (s32)(((s64)a->pos[0] + b->pos[0]) >> 1), my = (s32)(((s64)a->pos[1] + b->pos[1]) >> 1);
      a->pos[0] -= mx; b->pos[0] -= mx; a->pos[1] -= my; b->pos[1] -= my; }
    s64 dx = (s64)b->pos[0] - a->pos[0], dy = (s64)b->pos[1] - a->pos[1]; s64 d = Hypot64(dx, dy);
    if (d > 0)
        {
        s64 mv = (d - dist16) >> 1;                                                          /* both move (d - D)/2 toward each other along the line */
        s32 ux14, uy14; Unit2D14(dx, dy, d, &ux14, &uy14);
        s32 ux = (s32)((mv * ux14) >> 14), uy = (s32)((mv * uy14) >> 14);
        a->pos[0] += ux; a->pos[1] += uy; b->pos[0] -= ux; b->pos[1] -= uy;
        }
    else if (dist16 > 0)
        {
        /* Guard d == 0 degeneracy: separate along attacker's facing vector by dist16/2 each so fighters never stack at yaw=0 */
        s32 fx = BL4_Sin(a->yaw & 1023), fy = -BL4_Cos(a->yaw & 1023);
        s32 hx = (s32)(((s64)(dist16 >> 1) * fx) >> 16), hy = (s32)(((s64)(dist16 >> 1) * fy) >> 16);
        a->pos[0] -= hx; a->pos[1] -= hy; b->pos[0] += hx; b->pos[1] += hy;
        }
    a->yaw = BF_Atan2(b->pos[0] - a->pos[0], -(b->pos[1] - a->pos[1]));
    b->yaw = BF_Atan2(a->pos[0] - b->pos[0], -(a->pos[1] - b->pos[1]));
}
static void ApplyLinkNow(BFWorld* w, BFFighter* me, BFFighter* opp, const BFLinkRec* L, u32 now)
{
    /* Exact CFighter::FollowLink (0x1b8040 L2309-2360):
     * 1. If exiting a grabbed (complementary) animation, clear grabbed=0 & curSet=me->set BEFORE resolving L->to by name in me->set!
     * 2. If target animation has a complementary animation, position fighters and switch opp->grabbed=1 & opp->curSet=me->set! */
    const int wasGrabbed = me->grabbed;
    const BFSet* fromSet = BF_ActiveSet(me);
    const char* toName = fromSet->anim[L->to].name;
    me->grabbed = 0;
    me->curSet = me->set;
    int toAnim = wasGrabbed ? BF_FindAnim(me->set, toName) : (int)L->to;
    if (toAnim < 0) { toAnim = BF_FindAnim(me->set, "idle"); if (toAnim < 0) toAnim = 0; }

    int compl_ = me->set->anim[toAnim].compl_;
    if (compl_ >= 0 && compl_ < me->set->nAnim)                                              /* grab / special / end move: opp plays compl_ FROM me->set! */
        {
        SetFightersPosForGrab(me, opp, me->set->anim[toAnim].grab10 * 6554);
        if (compl_ < BF_MAXANIM && me->animOk[compl_])
            {
            opp->pendLink = -1;
            opp->grabbed = 1;
            opp->curSet = me->set;                                                           /* CFighter::GetActiveSetAnimation: opp[0x135]=1 -> reads me->set! */
            SetAnimation(w, opp, compl_, now, 0, 0);
            }
        }
    SetAnimation(w, me, toAnim, now, L->entryFrame, L->blend);
}
static void FollowLink(BFWorld* w, BFFighter* me, BFFighter* opp, const BFLinkRec* L, int li, u32 now)       /* CFighter::FollowLink (0x1b8040) */
{
    int lf = L->linkFrame;
    if (L->fromGroup >= 0)
        {
        const BFSet* cs = BF_ActiveSet(me);
        const BFAnimRec* a = &cs->anim[me->anim];
        for (int g = 0; g < a->nG; ++g) if (cs->grp[a->gStart + g].id == L->fromGroup) { lf = cs->grp[a->gStart + g].link; break; }
        }
    if (me->frame < lf) { me->pendLink = li; me->pendFrame = lf; return; }
    ApplyLinkNow(w, me, opp, L, now);
}
static int HasFreshKeyPress(const BFInput* in, int vk, u32 now, u32 maxAgeMs)
{
    for (int e = in->nEv - 1; e >= 0; --e)
        {
        const BFEvent* ev = &in->ev[e];
        if (ev->consumed) continue;
        if (ev->t + maxAgeMs < now) break;
        if (ev->key == (u8)vk) return 1;
        }
    return 0;
}
static void UserControlUpdate(BFWorld* w, int slot, u32 now)                                                 /* CFighter::UserControlUpdate (0x1b89c0) */
{
    BFFighter* me = &w->f[slot]; BFFighter* opp = &w->f[1 - slot]; BFInput* in = &w->in[slot];
    BasicUpdate(w, me, opp, now);
    if (me->pendLink >= 0) return;
    const BFFighter* owner = me->grabbed ? opp : me;
    const BFSet* s = owner->set; int a = me->anim;
    const int isLayingIdle = (!me->grabbed && s->anim[a].pose == BP_LAYING && ((s->anim[a].cats >> BC_IDLE) & 1));
    for (int k = s->lstart[a]; k < s->lstart[a + 1]; ++k)
        {
        int li = s->lidx[k]; if (!owner->linkOk[li]) continue;                               /* IsLinkAllowed (unique tags) */
        const BFLinkRec* L = &s->link[li];
        if (!me->grabbed && me->disabledCats && (s->anim[L->to].cats & me->disabledCats)) continue;       /* TrainingSetStep disabled_categories */
        /* Keypad-friendly standup from faceupidle/facedownidle: accept UP ('2') in addition to LEFT ('4')/RIGHT ('6'),
           and allow immediate getup (t >= 0) on fresh press/hold so pressing '2' to stand up never leaves the fighter
           stuck in laying idle where a follow-up * / # / 0 triggers faceupattack! */
        const int isStandupLink = (isLayingIdle && me->health > 0 && L->from >= 0 && L->nCond == 0 && s->anim[L->to].pose == BP_STAND);
        if (isStandupLink)
            {
            if ((u32)me->frame > (u32)L->time1) continue;
            const u8* st = L->stat[w->scheme];
            int okSt = InputStatusCheck(st + 1, st[0], in);
            if (!okSt)
                {
                const int wantUp = ((in->held >> BK_UP) & 1) || HasFreshKeyPress(in, BK_UP, now, 250u);
                const int wantDir = ((in->held >> BK_LEFT) & 1) || ((in->held >> BK_RIGHT) & 1) ||
                                    HasFreshKeyPress(in, BK_LEFT, now, 250u) || HasFreshKeyPress(in, BK_RIGHT, now, 250u);
                const int wantBuf = (me->standupReqMs != 0u && now >= me->standupReqMs && (now - me->standupReqMs) <= 650u);
                okSt = wantUp || wantDir || wantBuf;
                }
            if (!okSt) continue;
            me->standupReqMs = 0u;
            FollowLink(w, me, opp, L, li, now);
            for (int e = 0; e < in->nEv; ++e) in->ev[e].consumed = 1;
            DamageReceiveCheck(w, me, opp, now);
            return;
            }
        if (!TimeWindowCheck(me, L)) continue;
        /* seq layout: [count, k0..k5] */
        {
        const u8* q = L->seq[w->scheme];
        const u8* st = L->stat[w->scheme];
        /* Android 2-button Profile 0 ergonomic disambiguation:
           In @candobasicattacks, lowpunch3/lowkick3 ([pressdown, pressa/b], stat=[]) precede lowpunch1/lowkick1 ([pressa/b], stat=[down pressed]).
           While DOWN is actively HELD, route straight to lowpunch1/lowkick1 ("HOLD DOWN + PUNCH/KICK") immediately without a 500 ms wait;
           tapping DOWN (releasing it) then pressing PUNCH/KICK cleanly triggers lowpunch3/lowkick3 ("DOWN , PUNCH/KICK")!
           (@combolevel2 has no lowpunch1/lowkick1, so 2-hit combo follow-ups always trigger lowpunch3/lowkick3 either way.) */
        if (w->scheme == 0 && L->fromGroup == BG_CANDOBASICATTACKS && st[0] == 0 &&
            q[0] == 2 && q[1] == BK_DOWN && (q[2] == BK_A || q[2] == BK_B) &&
            ((in->held >> BK_DOWN) & 1))
            continue;
        if (!InputSequenceCheck(q + 1, q[0], in)) continue;
        if (!InputStatusCheck(st + 1, st[0], in)) continue;
        if (!CheckConditions(me, opp, L)) continue;
        FollowLink(w, me, opp, L, li, now);
        ConsumeEvents(q + 1, q[0], in);
        if (L->inputReset) for (int e = 0; e < in->nEv; ++e) in->ev[e].consumed = 1;
        DamageReceiveCheck(w, me, opp, now);
        return;
        }
        }
}
static void DummyUpdate(BFWorld* w, int slot, u32 now)                                                       /* CFighter::DummyUpdate (0x1b8cf8) */
{
    BFFighter* me = &w->f[slot]; BFFighter* opp = &w->f[1 - slot];
    BasicUpdate(w, me, opp, now);
    if (me->pendLink >= 0) return;
    const BFFighter* owner = me->grabbed ? opp : me;
    const BFSet* s = owner->set; int a = me->anim;
    for (int k = s->lstart[a]; k < s->lstart[a + 1]; ++k)
        {
        int li = s->lidx[k]; if (!owner->linkOk[li]) continue;
        const BFLinkRec* L = &s->link[li];
        if (!TimeWindowCheck(me, L)) continue;
        if (HasPressInLink(L, w->scheme)) continue;                                          /* CLinkDescr::HasPressInKeySequenceOrStatus */
        if (!CheckConditions(me, opp, L)) continue;
        FollowLink(w, me, opp, L, li, now);
        DamageReceiveCheck(w, me, opp, now);
        return;
        }
}


/* ------------------------------------------------------------------ AI (CDecisionTree::MakeDecision + CFighter::AIUpdate) */
int BAI_Load(BAITree* t, const u8* d, int len)
{
    if (len < 44 || d[0] != 'B' || d[1] != 'A' || d[2] != 'I' || d[3] != 'T') return -1;
    u32 h[11]; for (int i = 0; i < 11; ++i) h[i] = rd32(d + i * 4);
    t->nNodes = h[2]; t->nChild = h[3]; t->nAct = h[4]; t->nStr = h[5]; t->root = h[6];
    t->node = (const BAINode*)(d + h[7]); t->child = (const u16*)(d + h[8]); t->act = (const u16*)(d + h[9]); t->str = (const char*)(d + h[10]);
    return 0;
}
static void scopy(char* d, const char* s) { int i = 0; while (s[i] && i < BAI_STR - 1) { d[i] = s[i]; ++i; } d[i] = 0; }
static int Rand16(BFAI* a) { u32 x = a->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; a->rng = x; return (int)((x >> 8) & 0xFFFF); }
static void Itoa(int v, char* b) { char t[12]; int n = 0; if (v <= 0) { b[0] = '0'; b[1] = 0; return; } while (v) { t[n++] = (char)('0' + v % 10); v /= 10; } for (int i = 0; i < n; ++i) b[i] = t[n - 1 - i]; b[n] = 0; }
static const char* const KPoseNames[5] = { "stand", "crouch", "jump", "laying", "stun" };
static const char* const KHeightNames[3] = { "high", "medium", "low" };
/* CConditionChecker conditions (conditions.config + code-registered ones). Returns the case string. */
static const char* EvalCond(BFFighter* me, const BFFighter* opp, const BAINode* n, const BAITree* t, char* buf)
{
    int cm = DistCm16(me, opp) >> 16;
    switch (n->cond)
        {
        case AC_OPP_ATTACKING: return opp->nextImp >= 0 ? "true" : "false";                  /* CBeatEmUpGame::Update: uses nextImp (+0x168) so AI can react pre-impact! */
        case AC_ME_ATTACKING: return me->nextImp >= 0 ? "true" : "false";
        case AC_OPP_CAN_BE_COUNTERED: return IsInCounterTime(opp) ? "true" : "false";
        case AC_ME_DOING_COUNTER: return BF_AnimIn(me, BC_COUNTER) ? "true" : "false";
        case AC_WINNING: return me->health >= opp->health ? "true" : "false";                /* health_advantage: CBeatEmUpGame::Update sets 0 only when mine < theirs */
        case AC_NEAR: return cm < 120 ? "true" : "false";
        case AC_DISTANCE: return cm < 100 ? "close" : (cm < 200 ? "medium" : "far");
        case AC_NEAR_LIMITS: { s64 r = Hypot64(me->pos[0], me->pos[1]) >> 16; return (400 - r) < 50 ? "true" : "false"; }               /* distance_to_limit = 400 - |pos| (CollisionChecker) */
        case AC_MY_RAGE: { int rg = me->infRage ? 100 : me->rage; return rg < 33 ? "none" : (rg < 66 ? "onethird" : (rg < 100 ? "twothirds" : "full")); }
        case AC_REPETITION: if (opp->sameHeightCount >= 6) return "6_or_more"; Itoa(opp->sameHeightCount, buf); return buf;
        case AC_MY_STATE: return me->ai.state;
        case AC_MY_ANIMATION: return BF_ActiveSet(me)->anim[me->anim].name;
        case AC_MY_LAST_ACTION: return me->ai.lastAct;
        case AC_OPP_POSE: { int p = BF_ActiveSet(opp)->anim[opp->anim].pose; return p < 5 ? KPoseNames[p] : "none"; }
        case AC_OPP_ATTACK_HEIGHT: { const BFImpactRec* on = NextImp(opp); return on ? KHeightNames[on->height] : "false"; }
        case AC_OPP_ATTACK_LOW: { const BFImpactRec* on = NextImp(opp); return (on && on->height == BH_LOW) ? "true" : "false"; }
        case AC_RANDOM_PROBABILITY: { int p = n->hasDiff ? n->diff[me->ai.level] : n->param; return Rand16(&me->ai) < p ? "true" : "false"; }
        case AC_RANDOM_NUMBER: { int k = n->param >> 16; if (k < 1) k = 1; Itoa((Rand16(&me->ai) * k) >> 16, buf); return buf; }
        case AC_PROFILE_PROBABILITY:
            {
            const char* key = t->str + BAI_STR * n->strParam;
            for (int i = 0; i < me->ai.nProf; ++i) if (!istrcmp(me->ai.prof[i].name, key)) return Rand16(&me->ai) < me->ai.prof[i].p16 ? "true" : "false";
            return "false";                                                                 /* unknown key (the original only logs an error) */
            }
        }
    return "none";
}
static const BAINode* MakeDecision(BFFighter* me, const BFFighter* opp)
{
    const BAITree* t = me->ai.tree; int idx = t->root; char buf[16];
    for (int guard = 0; guard < 64; ++guard)
        {
        const BAINode* n = &t->node[idx];
        if (n->kind == 1)
            {
            if (n->setState >= 0) scopy(me->ai.state, t->str + BAI_STR * n->setState);
            if ((n->flags & 1) && n->name >= 0) scopy(me->ai.lastAct, t->str + BAI_STR * n->name);
            return n;
            }
        const char* v = EvalCond(me, opp, n, t, buf); int next = -1;
        for (int c = 0; c < n->nChild; ++c) { const u16* ch = t->child + 2 * (n->firstChild + c); if (!istrcmp(t->str + BAI_STR * ch[0], v)) { next = ch[1]; break; } }
        if (next < 0) next = (n->defChild != 0xFFFF) ? n->defChild : -1;
        if (next < 0) return 0;                                                            /* no matching case, no default: no decision */
        idx = next;
        }
    return 0;
}
static void AIUpdate(BFWorld* w, int slot, u32 now)                                                          /* CFighter::AIUpdate (0x1b8b2c) */
{
    BFFighter* me = &w->f[slot]; BFFighter* opp = &w->f[1 - slot];
    BasicUpdate(w, me, opp, now);
    if (now - me->ai.lastEval >= 30 || now < me->ai.lastEval) { me->ai.lastEval = now; me->ai.dec = MakeDecision(me, opp); }       /* ~31.25 Hz on 16 ms sub-steps (matches original 30 Hz instead of skipping to 48 ms!) */
    if (me->pendLink >= 0) return;
    const BAINode* dec = me->ai.dec; const BAITree* t = me->ai.tree;
    const BFFighter* owner = me->grabbed ? opp : me;
    const BFSet* s = owner->set; int a = me->anim;
    for (int k = s->lstart[a]; k < s->lstart[a + 1]; ++k)
        {
        int li = s->lidx[k]; if (!owner->linkOk[li]) continue;
        const BFLinkRec* L = &s->link[li];
        if (!me->grabbed && me->disabledCats && (s->anim[L->to].cats & me->disabledCats)) continue;
        if (!TimeWindowCheck(me, L)) continue;
        int matched = 0;
        if (dec && dec->nAct > 0)
            {
            const char* to = s->anim[L->to].name;
            for (int q = 0; q < dec->nAct; ++q) if (!istrcmp(t->str + BAI_STR * t->act[dec->firstAct + q], to)) { matched = 1; break; }
            }
        if (!matched && (L->seq[w->scheme][0] != 0 || L->stat[w->scheme][0] != 0)) continue;       /* AI skips the key requirements only for the animation it wants */
        if (!CheckConditions(me, opp, L)) continue;
        FollowLink(w, me, opp, L, li, now);
        DamageReceiveCheck(w, me, opp, now);
        return;
        }
}
void BF_SetAI(BFWorld* w, int slot, const BAITree* tree, const BFProfile* prof, int nProf, int level)
{
    BFFighter* f = &w->f[slot];
    f->aiOn = tree ? 1 : 0; f->ai.tree = tree; f->ai.prof = prof; f->ai.nProf = nProf; f->ai.level = level < 0 ? 0 : (level > 4 ? 4 : level);
    scopy(f->ai.state, "default"); f->ai.lastAct[0] = 0; f->ai.rng = 0x9E3779B9u * (u32)(slot + 1) + 12345u; f->ai.lastEval = 0; f->ai.dec = 0;
}

/* ------------------------------------------------------------------ world */
void BF_Init(BFWorld* w, int scheme, const BFHooks* hooks)
{
    u8* p = (u8*)w; for (unsigned i = 0; i < sizeof(BFWorld); ++i) p[i] = 0;
    w->scheme = scheme; if (hooks) w->hooks = *hooks; w->ko = -1;
    w->f[0].slot = 0; w->f[1].slot = 1; w->f[1].mirror = 1;
    w->f[0].disp16 = w->f[0].rad16 = w->f[0].dmgMul16 = 65536;
    w->f[1].disp16 = w->f[1].rad16 = w->f[1].dmgMul16 = 65536;
    w->forceIntro[0] = w->forceIntro[1] = -1;
    w->forceOutro[0] = w->forceOutro[1] = -1;
}
void BF_ForceAnim(BFWorld* w, int slot, const char* animName, u32 now)
{
    if (!w || slot < 0 || slot > 1 || !w->f[slot].set || !animName || !animName[0]) return;
    int a = BF_FindAnim(w->f[slot].set, animName);
    if (a >= 0) { w->f[slot].grabbed = 0; w->f[slot].curSet = w->f[slot].set; w->f[slot].pendLink = -1; SetAnimation(w, &w->f[slot], a, now, 0, 0); w->f[slot].blend = 0; }
}
void BF_ApplyVersions(BFWorld* w, const BFVersionRow* tab, int nTab, const char* skel0, const char* skel1, int (*findClip)(void* user, const char* name), void* user)
{   /* CAnimationDescr::FindAnmReplacement: first row whose base clip is the animation's clip and whose my_skeleton / opp_skeleton is absent or equal wins; else the original clip */
    const char* sk[2] = { skel0, skel1 };
    for (int s = 0; s < 2; ++s)
    {
        BFFighter* f = &w->f[s]; if (!f->set) continue;
        f->oppSkelLarge = (sk[1 - s] && !istrcmp(sk[1 - s], "large")) ? 1 : 0;
        for (int a = 0; a < f->setCopy.nAnim && a < BF_MAXANIM; ++a)
        {
            f->setCopy.vClipName[a] = 0;
            const char* base = f->setCopy.anim[a].clip;
            for (int r = 0; r < nTab; ++r)
            {
                if (istrcmp(tab[r].base, base)) continue;
                if (tab[r].mySkel[0] && istrcmp(tab[r].mySkel, sk[s])) continue;
                if (tab[r].oppSkel[0] && istrcmp(tab[r].oppSkel, sk[1 - s])) continue;
                int ci = findClip(user, tab[r].clip);
                if (ci >= 0) { f->setCopy.clip[a] = ci; f->setCopy.vClipName[a] = tab[r].clip; }
                break;
            }
        }
    }
}

static void PairTags(BFWorld* w)
{   /* opponent's unique list expressed in each fighter's own string ids (CFighter+0x120 of the opponent, passed to ParseFromKDF as param_4) */
    for (int s = 0; s < 2; ++s)
    {
        BFFighter* f = &w->f[s]; const BFFighter* o = &w->f[1 - s];
        for (int i = 0; i < 32; ++i) f->oppTag[i] = 0;
        if (!f->set || !o->set) continue;
        for (int i = 0; i < o->nU; ++i) { int id = BF_FindStr(f->set, o->uStr[i]); if (id >= 0) f->oppTag[id >> 3] |= (u8)(1 << (id & 7)); }
    }
}
static int SoundAllowed(const BFFighter* f, int anim, const BFSndRec* r)
{   /* CAnimationDescr::ParseFromKDF sound list: no unique = always; else must be in the OPPONENT's list for a complementary animation, otherwise in the fighter's own list */
    if (r->uniq == 0xFFFF) return 1;
    const u8* t = (anim >= 0 && anim < BF_MAXANIM && f->isCompl[anim]) ? f->oppTag : f->tag;
    return (t[r->uniq >> 3] >> (r->uniq & 7)) & 1;
}

void BF_SetFighter(BFWorld* w, int slot, const BFSet* set, const char* const* uniques, int nUniques)
{
    BFFighter* f = &w->f[slot]; f->setCopy = *set; f->set = &f->setCopy; f->curSet = f->set; f->grabbed = 0;
    w->forceIntro[slot] = -1; w->forceOutro[slot] = -1;
    for (int i = 0; i < 32; ++i) f->tag[i] = 0;
    for (int i = 0; i < nUniques; ++i) { int id = BF_FindStr(set, uniques[i]); if (id >= 0) f->tag[id >> 3] |= (u8)(1 << (id & 7)); }
    f->uStr = uniques; f->nU = nUniques;
    for (int a = 0; a < BF_MAXANIM; ++a) f->isCompl[a] = 0;
    for (int a = 0; a < set->nAnim; ++a) { int cx = set->anim[a].compl_; if (cx >= 0 && cx < set->nAnim && cx < BF_MAXANIM) f->isCompl[cx] = 1; }   /* names listed as 'complementary' by some attack (LoadFightingSetFromKDF) */
    PairTags(w);
    for (int a = 0; a < set->nAnim && a < BF_MAXANIM; ++a)                                 /* CFighter::IsAnimationAllowed: every unique tag of the animation must be in the fighter's list */
        {
        const BFAnimRec* A = &set->anim[a]; int ok = 1;
        for (int u = 0; u < A->nU; ++u) { int id = set->uniq[A->uStart + u]; if (!((f->tag[id >> 3] >> (id & 7)) & 1)) ok = 0; }
        f->animOk[a] = (u8)ok;
        }
    for (int l = 0; l < set->nLink; ++l)                                                  /* CFighter::IsLinkAllowed */
        {
        const BFLinkRec* L = &set->link[l]; int ok = 1;
        for (int u = 0; u < L->nUniq; ++u) { int id = L->uniq[u]; if (!((f->tag[id >> 3] >> (id & 7)) & 1)) ok = 0; }
        if (L->from >= 0 && L->from < BF_MAXANIM && !f->animOk[L->from]) ok = 0;                          /* the original drops disallowed animations at load, so a link from/to one cannot run */
        if (L->to >= 0 && L->to < BF_MAXANIM && !f->animOk[L->to]) ok = 0;
        f->linkOk[l] = (u8)ok;
        }
}
void BF_Start(BFWorld* w, u32 now, s32 x0, s32 y0, s32 x1, s32 y1)
{
    for (int i = 0; i < 2; ++i)
        {
        BFFighter* f = &w->f[i]; f->health = 100; f->rage = 0; f->curImp = f->nextImp = -1; f->lastDamaged = 0; f->hitFlag = 0; f->hitCombo = 0; f->lastHitT = 0;
        f->lastImpHeight = -1; f->sameHeightCount = 0; f->countedImpAnim = 0;
        f->pendLink = -1; f->grabbed = 0; f->curSet = f->set; f->pos[0] = i ? x1 : x0; f->pos[1] = i ? y1 : y0; f->anim = 0; f->frame = 0; f->fp16 = 0; f->prevFp16 = 0;
        f->curClip = -1; f->prevClip = -1; f->standupReqMs = 0u;
        BF_ClearInput(w, i);
        scopy(f->ai.state, "default"); f->ai.lastAct[0] = 0; f->ai.lastEval = 0; f->ai.dec = 0;
        }
    for (int i = 0; i < 2; ++i)
        {
        BFFighter* f = &w->f[i]; BFFighter* o = &w->f[1 - i];
        f->yaw = BF_Atan2(o->pos[0] - f->pos[0], -(o->pos[1] - f->pos[1]));
        int idle = BF_FindAnim(f->set, "idle"); if (idle < 0) idle = 0;
        SetAnimation(w, f, idle, now, 0, 0); f->blend = 0; f->prevAnim = f->anim;
        }
    w->now = w->lastNow = now; w->ko = -1;
}
/* ------------------------------------------------------------------ match / round flow (CBeatEmUpGame::Update + SetState) */
static u32 MRand(BFWorld* w) { u32 x = w->mRng ? w->mRng : 0x2545F491u; x ^= x << 13; x ^= x >> 17; x ^= x << 5; w->mRng = x; return x >> 8; }
static u32 AnimMs(const BFFighter* f) { return (u32)f->total * 1000u / 30u; }                                  /* CAnimationDescr::GetDuration: frames / 30 fps */
static void Text(BFWorld* w, int id, u32 now) { if (w->nTxt < 4) { w->txt[w->nTxt] = id; w->txtT[w->nTxt] = now; w->nTxt++; } }
static void ToOrigin(BFWorld* w, int i)                                                                        /* CFighter::SetPosToOrigin: (0,0,0), P1 rot identity, P2 turned 180 deg */
{ w->f[i].pos[0] = 0; w->f[i].pos[1] = 0; w->f[i].yaw = i ? 512 : 0; w->f[i].pendLink = -1; w->f[i].grabbed = 0; w->f[i].curSet = w->f[i].set; }
static void ToStartPos(BFWorld* w, int i)                                                                      /* CFighter::SetPosToFightStartPos: x = -100 / +100 cm, facing each other */
{ w->f[i].pos[0] = (i ? 100 : -100) * 65536; w->f[i].pos[1] = 0; w->f[i].yaw = i ? 768 : 256; }
static void PlayFree(BFWorld* w, int i, int kind, int sel, u32 now)                                            /* CFighter::SetAnimation(HashString 'Intro'/'Victory'/'Defeat') */
{
    int a = -1;
    if (sel >= 0 && sel < w->f[i].set->nAnim) a = sel;
    else if (kind == 0)
        {
        if (w->forceIntro[i] >= 0 && w->forceIntro[i] < w->f[i].set->nAnim) a = w->forceIntro[i];
        else if (w->nIntro[i] > 0) a = w->fIntro[i][MRand(w) % (u32)w->nIntro[i]];
        }
    else if (kind == 1)
        {
        if (w->forceOutro[i] >= 0 && w->forceOutro[i] < w->f[i].set->nAnim) a = w->forceOutro[i];
        else if (w->nVic[i] > 0) a = w->fVic[i][MRand(w) % (u32)w->nVic[i]];
        }
    else if (kind == 2) a = w->fDef[i];
    if (a >= 0) { w->f[i].grabbed = 0; w->f[i].curSet = w->f[i].set; w->f[i].pendLink = -1; SetAnimation(w, &w->f[i], a, now, 0, 0); }
}
static void PlaceIdle(BFWorld* w, u32 now)
{
    for (int i = 0; i < 2; ++i)
        {
        w->mVisible[i] = 1; ToStartPos(w, i);
        w->f[i].grabbed = 0; w->f[i].curSet = w->f[i].set;
        int idle = BF_FindAnim(w->f[i].set, "idle"); if (idle < 0) idle = 0;
        w->f[i].pendLink = -1; SetAnimation(w, &w->f[i], idle, now, 0, 0); w->f[i].counterFlag = 0;       /* round start resets CFighter[0x176] */
        }
}
static void MSetState(BFWorld* w, int st, u32 now)
{
    w->mState = st; w->mT0 = now; w->mSkip = 0;
    const BFMatchCfg* c = &w->mCfg;
    switch (st)
        {
        case BM_START:
            if (w->mRound == 0) { if (c->intro1) { MSetState(w, BM_INTRO1, now); return; } if (c->intro2) { MSetState(w, BM_INTRO2, now); return; } }
            MSetState(w, c->readyText ? BM_READY : BM_FIGHT, now); return;
        case BM_INTRO1: w->mVisible[0] = 1; w->mVisible[1] = 0; ToOrigin(w, 0); ToOrigin(w, 1); PlayFree(w, 0, 0, -1, now); break;
        case BM_INTRO2: w->mVisible[0] = 0; w->mVisible[1] = 1; ToOrigin(w, 0); ToOrigin(w, 1); PlayFree(w, 1, 0, -1, now); break;
        case BM_READY: if (c->readyText) { PlaceIdle(w, now); Text(w, BT_READY, now); Text(w, BT_FIGHT, now); } break;
        case BM_FIGHT:
            ConsumeAllEvents(w, 0); ConsumeAllEvents(w, 1);                                                      /* CBeatEmUpGame::ConsumeAllKeyEvents: preserves held keys across READY->FIGHT! */
            w->f[0].nRep = w->f[1].nRep = 0; w->f[0].repIdx = w->f[1].repIdx = 0;
            w->repStartMs = now; w->repEndMs = now;
            if (!c->readyText) PlaceIdle(w, now);
            for (int ri = 0; ri < 2; ++ri)
                {
                BFFighter* rf = &w->f[ri];
                if (rf->nRep == 0)
                    {
                    BFReplayRec* rec = &rf->rep[rf->nRep++];
                    rec->pos[0] = rf->pos[0]; rec->pos[1] = rf->pos[1];
                    rec->yaw = (s16)rf->yaw; rec->anim = (s16)rf->anim; rec->tMs = now; rec->grabbed = (u8)rf->grabbed;
                    rec->blend = 0; rec->entryFrame = 0; rec->pad = 0;
                    }
                }
            w->mFightT0 = now; break;
        case BM_TIMEUP: Text(w, BT_TIMEUP, now); break;
        case BM_P1WIN: case BM_P2WIN:
            {
            int win = st == BM_P1WIN ? 0 : 1; int human = w->mHuman < 0 ? 0 : w->mHuman; int hp = w->f[win].health;
            if (hp == 100) w->mPerfects[win]++;
            if (hp > 0 && hp < 20) w->mGreats[win]++;
            if (human == win) { Text(w, hp < 20 ? BT_GREAT : BT_WIN, now); if (hp == 100) Text(w, BT_PERFECT, now); }
            else Text(w, BT_LOSE, now);
            break;
            }
        case BM_DRAW: Text(w, BT_DRAW, now); break;
        case BM_VICT1: case BM_VICT2:
            {
            int i = st == BM_VICT1 ? 0 : 1; w->mVisible[i] = 1; w->mVisible[1 - i] = 0; ToOrigin(w, 0); ToOrigin(w, 1);
            PlayFree(w, i, w->mWins[1 - i] < w->mWins[i] ? 1 : 2, -1, now); break;
            }
        case BM_IDLE:
            w->mVisible[0] = 1; w->mVisible[1] = 0; ToOrigin(w, 0); ToOrigin(w, 1);
            PlayFree(w, 0, 2, -1, now); break;
        default: break;
        }
}
static void StartDevPreview(BFWorld* w, int slot, int kind, int animIdx, u32 now)
{
    if (!w || slot < 0 || slot > 1 || !w->f[slot].set) return;
    if (!w->devPreview)
        {
        w->devSavedState = w->mState;
        /* If triggered during an origin-centered cinematic (Intro/Outro/Start), restore canonical fight start positions (-100/+100 cm) instead of stacking at (0,0)! */
        const int atOriginCine = (w->mState == BM_START || w->mState == BM_INTRO1 || w->mState == BM_INTRO2 ||
                                  w->mState == BM_VICT1 || w->mState == BM_VICT2 || w->mState == BM_IDLE);
        for (int s = 0; s < 2; ++s)
            {
            if (atOriginCine)
                {
                w->devSavedPos[s][0] = (s ? 100 : -100) * 65536;
                w->devSavedPos[s][1] = 0;
                w->devSavedYaw[s] = s ? 768 : 256;
                }
            else
                {
                w->devSavedPos[s][0] = w->f[s].pos[0];
                w->devSavedPos[s][1] = w->f[s].pos[1];
                w->devSavedYaw[s] = w->f[s].yaw;
                }
            }
        w->devPreview = 1;
        }
    w->mActive = 1;
    w->mState = (kind == 0) ? (slot == 0 ? BM_INTRO1 : BM_INTRO2) : (slot == 0 ? BM_VICT1 : BM_VICT2);
    w->mT0 = now; w->mSkip = 0;
    w->mVisible[slot] = 1; w->mVisible[1 - slot] = 0;
    ToOrigin(w, 0); ToOrigin(w, 1);
    PlayFree(w, slot, kind, animIdx, now);
}
static void EndDevPreview(BFWorld* w, u32 now)
{
    w->devPreview = 0;
    w->devPreviewHold = 0;
    w->mVisible[0] = w->mVisible[1] = 1;
    for (int s = 0; s < 2; ++s)
        {
        w->f[s].pos[0] = w->devSavedPos[s][0];
        w->f[s].pos[1] = w->devSavedPos[s][1];
        w->f[s].yaw = w->devSavedYaw[s];
        w->f[s].grabbed = 0; w->f[s].curSet = w->f[s].set;
        int idle = BF_FindAnim(w->f[s].set, "idle"); if (idle < 0) idle = 0;
        w->f[s].pendLink = -1; SetAnimation(w, &w->f[s], idle, now, 0, 0);
        }
    BF_ClearInput(w, 0); BF_ClearInput(w, 1);
    w->mState = BM_FIGHT; w->mT0 = now; w->mFightT0 = now; w->mSkip = 0;
}
void BF_PlayIntroNow(BFWorld* w, int slot, int animIdx, u32 now) { if (w) w->devPreviewHold = 0; StartDevPreview(w, slot, 0, animIdx, now); }
void BF_PlayOutroNow(BFWorld* w, int slot, int animIdx, u32 now) { if (w) w->devPreviewHold = 0; StartDevPreview(w, slot, 1, animIdx, now); }
void BF_SetDevPreviewHold(BFWorld* w, int hold) { if (w) w->devPreviewHold = hold ? 1 : 0; }
void BF_EndDevPreview(BFWorld* w, u32 now) { if (w && w->devPreview) EndDevPreview(w, now); }
void BF_StartReplay(BFWorld* w, u32 now)                                                                       /* CBeatEmUpGame::SetState(6) */
{
    if (!w) return;
    w->mActive = 1; w->mState = BM_REPLAY; w->mT0 = now; w->repT0 = now; w->mSkip = 0; w->ko = -1;
    w->mVisible[0] = w->mVisible[1] = 1;
    u32 startMs = w->repStartMs;
    u32 endMs = w->repEndMs;
    for (int s = 0; s < 2; ++s)
        {
        if (w->f[s].nRep > 0)
            {
            if (w->f[s].rep[0].tMs > startMs) startMs = w->f[s].rep[0].tMs;
            if (w->f[s].rep[w->f[s].nRep - 1].tMs > endMs) endMs = w->f[s].rep[w->f[s].nRep - 1].tMs;
            }
        }
    w->repEndMs = endMs;
    if (w->repEndMs > startMs + 12000u) startMs = w->repEndMs - 12000u;                                        /* replay last 12s climax on long rounds */
    w->repStartMs = startMs;
    for (int s = 0; s < 2; ++s)
        {
        BFFighter* f = &w->f[s];
        ToStartPos(w, s); f->pendLink = -1; f->grabbed = 0; f->curSet = f->set;
        if (f->nRep > 0)
            {
            int k = 0;
            while (k + 1 < f->nRep && f->rep[k + 1].tMs <= startMs) ++k;
            const BFReplayRec* r = &f->rep[k];
            f->pos[0] = r->pos[0]; f->pos[1] = r->pos[1]; f->yaw = r->yaw;
            f->grabbed = r->grabbed; f->curSet = r->grabbed ? w->f[1 - s].set : f->set;
            SetAnimation(w, f, r->anim, r->tMs <= startMs ? r->tMs : startMs, r->entryFrame, 0);
            f->blend = 0; f->prevAnim = f->anim;
            f->repIdx = k + 1;
            BasicUpdate(w, f, &w->f[1 - s], startMs);
            }
        else
            {
            int idle = BF_FindAnim(f->set, "idle"); if (idle < 0) idle = 0;
            SetAnimation(w, f, idle, startMs, 1, 0);
            f->blend = 0; f->prevAnim = f->anim;
            f->repIdx = 0;
            }
        }
    w->now = startMs; w->lastNow = startMs;
}
void BF_UpdateReplay(BFWorld* w, u32 now)                                                                      /* CBeatEmUpGame::Update case 6 (0.5x slow-mo) */
{
    if (!w || !w->mActive || w->mState != BM_REPLAY) return;
    u32 el = (now >= w->repT0) ? (now - w->repT0) : 0u;
    u32 rt = w->repStartMs + (el >> 1);
    w->now = rt; w->lastNow = rt;
    for (int s = 0; s < 2; ++s)
        {
        BFFighter* f = &w->f[s];
        BasicUpdate(w, f, &w->f[1 - s], rt);
        while (f->repIdx < f->nRep && f->rep[f->repIdx].tMs <= rt)
            {
            const BFReplayRec* r = &f->rep[f->repIdx++];
            f->pos[0] = r->pos[0]; f->pos[1] = r->pos[1]; f->yaw = r->yaw;
            f->grabbed = r->grabbed; f->curSet = r->grabbed ? w->f[1 - s].set : f->set;
            SetAnimation(w, f, r->anim, r->tMs, r->entryFrame, r->blend);
            BasicUpdate(w, f, &w->f[1 - s], rt);
            }
        }
    u32 endT = w->repEndMs;
    if (endT < w->repStartMs + 2500u) endT = w->repStartMs + 2500u;
    if (w->f[0].repIdx >= w->f[0].nRep && w->f[1].repIdx >= w->f[1].nRep && rt >= endT)
        BF_StartReplay(w, now);
}
void BF_SetFree(BFWorld* w, int slot, const char* const* intro, int nIntro, const char* const* victory, int nVictory, const char* defeat)
{
    const BFSet* s = w->f[slot].set; w->nIntro[slot] = 0; w->nVic[slot] = 0; w->fDef[slot] = -1;
    for (int i = 0; i < nIntro && i < 6; ++i) { int a = BF_FindAnim(s, intro[i]); if (a >= 0) w->fIntro[slot][w->nIntro[slot]++] = a; }
    for (int i = 0; i < nVictory && i < 6; ++i) { int a = BF_FindAnim(s, victory[i]); if (a >= 0) w->fVic[slot][w->nVic[slot]++] = a; }
    if (defeat) w->fDef[slot] = BF_FindAnim(s, defeat);
}
void BF_MatchStart(BFWorld* w, u32 now, const BFMatchCfg* cfg, int humanSlot)
{
    w->mCfg = *cfg; w->mHuman = humanSlot; w->mActive = 1; w->mWins[0] = w->mWins[1] = 0; w->mPerfects[0] = w->mPerfects[1] = 0; w->mGreats[0] = w->mGreats[1] = 0; w->mDraws = 0; w->mRound = 0; w->mFightMs = 0; w->mTimeLeft = cfg->timeSec; w->nTxt = 0; w->devPreview = 0; w->devPreviewHold = 0;
    w->mVisible[0] = w->mVisible[1] = 1;
    for (int i = 0; i < 2; ++i)
        {
        w->f[i].statCounters = w->f[i].statSpecials = w->f[i].statEndMoves = w->f[i].statGrabs = 0;
        w->f[i].statAttacks = w->f[i].statBlocks = w->f[i].statStuns = 0;
        }
    BF_Start(w, now, -100 * 65536, 0, 100 * 65536, 0);
    MSetState(w, BM_START, now);
}
int  BF_MatchRoundOver(const BFWorld* w) { return w->mActive && w->mState == BM_DONE; }
int  BF_MatchWinner(const BFWorld* w)
{
    int t = w->mCfg.toWin; if (w->mCfg.infinite) return -1;
    if (w->mWins[0] >= t && w->mWins[0] > w->mWins[1]) return 0;
    if (w->mWins[1] >= t && w->mWins[1] > w->mWins[0]) return 1;
    return (w->mWins[0] >= t && w->mWins[1] >= t) ? 2 : -1;
}
void BF_MatchNextRound(BFWorld* w, u32 now)                                                                    /* CBeatEmUpGame::RestartValues */
{
    int wins0 = w->mWins[0], wins1 = w->mWins[1], round = w->mRound + 1; BFMatchCfg cfg = w->mCfg; int human = w->mHuman;
    BF_Start(w, now, -100 * 65536, 0, 100 * 65536, 0);                                                         /* health 100, rage 0, start positions, idle (CFighter::Restart) */
    w->mActive = 1; w->mCfg = cfg; w->mHuman = human; w->mWins[0] = wins0; w->mWins[1] = wins1; w->mRound = round; w->mFightMs = 0; w->mTimeLeft = cfg.timeSec; w->nTxt = 0;
    MSetState(w, BM_START, now);
}
static int Defeated(const BFFighter* f) { return InGroup(f, BG_DEFEATED); }                                   /* CFighter::IsDefeated: current animation belongs to group 'defeated' */
static void MatchUpdate(BFWorld* w, u32 t)
{
    const BFMatchCfg* c = &w->mCfg; u32 st = t - w->mT0; int skip = w->mSkip; w->mSkip = 0;
    switch (w->mState)
        {
        case BM_INTRO1:
            if (AnimMs(&w->f[0]) < st || skip) { if (w->devPreview) { if (!w->devPreviewHold || skip) EndDevPreview(w, t); } else if (c->intro2) MSetState(w, BM_INTRO2, t); else MSetState(w, c->readyText ? BM_READY : BM_FIGHT, t); }
            break;
        case BM_INTRO2:
            if (AnimMs(&w->f[1]) < st || skip) { if (w->devPreview) { if (!w->devPreviewHold || skip) EndDevPreview(w, t); } else MSetState(w, c->readyText ? BM_READY : BM_FIGHT, t); }
            break;
        case BM_READY: if (st > 3000) MSetState(w, BM_FIGHT, t); break;
        case BM_FIGHT:
            {
            u32 played = (u32)w->mFightMs + st; int sec = (int)(played / 1000);
            w->mTimeLeft = sec < c->timeSec ? c->timeSec - sec : 0;
            if (c->isAttract && (st > 29999u || skip))                                                         /* CBruceLeeAttractMode: 30s timeout or any key */
                { w->mFightMs += (int)st; MSetState(w, BM_DONE, t); break; }
            int d0 = Defeated(&w->f[0]), d1 = Defeated(&w->f[1]);
            if (d0 && d1) { w->mDraws++; w->mFightMs += (int)st; w->repEndMs = t + 2400u; MSetState(w, c->resultText ? BM_DRAW : BM_DONE, t); }
            else if (d1) { w->mWins[0]++; w->mFightMs += (int)st; w->repEndMs = t + 2400u; MSetState(w, c->resultText ? BM_P1WIN : BM_DONE, t); }
            else if (d0) { w->mWins[1]++; w->mFightMs += (int)st; w->repEndMs = t + 2400u; MSetState(w, c->resultText ? BM_P2WIN : BM_DONE, t); }
            else if (c->timeSec > 0 && w->mTimeLeft == 0) { w->mFightMs += (int)st; w->repEndMs = t + 1200u; MSetState(w, c->resultText ? BM_TIMEUP : BM_DONE, t); }
            break;
            }
        case BM_TIMEUP:
            if (st > 3000)
                {
                if (c->loseOnTimeUp)
                    {
                    if ((w->mHuman < 0 ? 0 : w->mHuman) == 0) { w->mWins[1]++; MSetState(w, BM_P2WIN, t); }
                    else { w->mWins[0]++; MSetState(w, BM_P1WIN, t); }
                    }
                else
                    {
                    int h0 = w->f[0].health, h1 = w->f[1].health;
                    if (h0 == h1) { w->mDraws++; MSetState(w, BM_DRAW, t); }
                    else if (h1 <= h0) { w->mWins[0]++; MSetState(w, BM_P1WIN, t); }
                    else { w->mWins[1]++; MSetState(w, BM_P2WIN, t); }
                    }
                }
            break;
        case BM_P1WIN: case BM_P2WIN: case BM_DRAW:
            if (st > 3000)
                {
                int w1 = w->mWins[0], w2 = w->mWins[1], T = c->toWin;
                if (w1 == w2 || (w1 < T && w2 < T) || c->infinite) MSetState(w, BM_DONE, t);
                else if (w1 < T) { if (w2 >= T) MSetState(w, c->victory2 ? BM_VICT2 : BM_DONE, t); }
                else MSetState(w, c->victory1 ? BM_VICT1 : BM_DONE, t);
                }
            break;
        case BM_VICT1: { u32 dur = AnimMs(&w->f[0]); if ((dur > 100u ? dur - 100u : 0u) < st || skip) { if (w->devPreview) { if (!w->devPreviewHold || skip) EndDevPreview(w, t); } else MSetState(w, BM_DONE, t); } break; }
        case BM_VICT2: { u32 dur = AnimMs(&w->f[1]); if ((dur > 100u ? dur - 100u : 0u) < st || skip) { if (w->devPreview) { if (!w->devPreviewHold || skip) EndDevPreview(w, t); } else MSetState(w, BM_DONE, t); } break; }
        default: break;
        }
}

/* ------------------------------------------------------------------ world step */
static void CollisionChecker(BFWorld* w)                                                                       /* CBeatEmUpGame::CollisionChecker */
{
    if (w->mActive && (!w->mVisible[0] || !w->mVisible[1])) return;
    BFFighter* a = &w->f[0]; BFFighter* b = &w->f[1];
    s64 dx = (s64)b->pos[0] - a->pos[0], dy = (s64)b->pos[1] - a->pos[1]; s64 d = Hypot64(dx, dy);
    int dis = (BF_ActiveSet(a)->anim[a->anim].disable) || (BF_ActiveSet(b)->anim[b->anim].disable);
    if (d > 0)
        {
        s32 ux14, uy14; Unit2D14(dx, dy, d, &ux14, &uy14);
        if (!dis)
            {
            s32 minD = RadiusOf(a) + RadiusOf(b);
            if (d < minD)                                                                                      /* push apart: each by half the overlap along the line */
                {
                s64 push = (minD - d) >> 1; s32 px = (s32)((push * ux14) >> 14), py = (s32)((push * uy14) >> 14);
                a->pos[0] -= px; a->pos[1] -= py; b->pos[0] += px; b->pos[1] += py;
                dx = (s64)b->pos[0] - a->pos[0]; dy = (s64)b->pos[1] - a->pos[1]; d = Hypot64(dx, dy);
                if (d > 0) Unit2D14(dx, dy, d, &ux14, &uy14);
                }
            }
        if (d > (s64)500 * 65536)                                                                              /* never more than 500 cm apart: pull together by half the excess each */
            {
            s64 pull = (d - (s64)500 * 65536) >> 1; s32 px = (s32)((pull * ux14) >> 14), py = (s32)((pull * uy14) >> 14);
            a->pos[0] += px; a->pos[1] += py; b->pos[0] -= px; b->pos[1] -= py;
            }
        }
    else if (!dis)
        {
        /* Guard d == 0 degeneracy: separate stacked fighters along a->yaw by half combined radius each */
        s32 minD = RadiusOf(a) + RadiusOf(b);
        if (minD > 0)
            {
            s32 fx = BL4_Sin(a->yaw & 1023), fy = -BL4_Cos(a->yaw & 1023);
            s32 hx = (s32)(((s64)(minD >> 1) * fx) >> 16), hy = (s32)(((s64)(minD >> 1) * fy) >> 16);
            a->pos[0] -= hx; a->pos[1] -= hy; b->pos[0] += hx; b->pos[1] += hy;
            }
        }
    for (int i = 0; i < 2; ++i)                                                                                /* arena: each fighter stays within 400 cm of the origin */
        {
        BFFighter* f = &w->f[i]; s64 r = Hypot64(f->pos[0], f->pos[1]); s64 lim = (s64)400 * 65536;
        if (r > lim)
            {
            s32 ux14, uy14; Unit2D14(f->pos[0], f->pos[1], r, &ux14, &uy14);
            f->pos[0] = (s32)((lim * ux14) >> 14); f->pos[1] = (s32)((lim * uy14) >> 14);
            }
        }
}
static void SoundUpdate(BFWorld* w, int slot)                                                                /* tail of CFighter::BasicUpdate: GetCurrentAnimation() sounds */
{
    BFFighter* me = &w->f[slot];
    const BFFighter* owner = me->grabbed ? &w->f[1 - slot] : me;
    const BFSet* s = owner->set;
    if (w->mActive && !w->mVisible[slot]) return;                                         /* this[0x134] = SetVisible flag */
    if (!s || !s->snd || !w->hooks.sound) return;
    int st = s->sndRange[2 * me->anim], n = s->sndRange[2 * me->anim + 1];
    for (;;)
        {
        if (me->sndNext >= n) return;
        const BFSndRec* r = &s->snd[st + me->sndNext];
        if (r->frame > me->frame) return;
        me->sndNext++;
        if (!SoundAllowed(owner, me->anim, r)) continue;                                  /* owner->oppTag matches victim's uniques on compl animations! */
        w->hooks.sound(w->hooks.user, slot, r->sid, r->vol256);                           /* one sound per update, like the original */
        return;
        }
}
static void Step(BFWorld* w, u32 t)
{
    int live = !w->mActive || w->mState == BM_FIGHT;
    for (int i = 0; i < 2; ++i)
        {
        BFInput* in = &w->in[i];
        if (in->nEv && in->ev[in->nEv - 1].t + 500u < t)                                  /* Exact CBeatEmUpGame::Update (0x17c218): 500 ms idle expiry ONLY (no artificial 650 ms per-event cap breaking 3-key combos like 5+5,46,5!) */
            { for (int e = 0; e < in->nEv; ++e) in->ev[e].consumed = 1; }
        if (!live)
            {
            /* Exact CBeatEmUpGame::Update: INTRO1/VICT1 only update P0; INTRO2/VICT2 only update P1; all other non-fight states run DummyUpdate on both! */
            if ((w->mState == BM_INTRO1 || w->mState == BM_VICT1) && i != 0) continue;
            if ((w->mState == BM_INTRO2 || w->mState == BM_VICT2) && i != 1) continue;
            DummyUpdate(w, i, t);
            }
        else if (w->f[i].aiOn) AIUpdate(w, i, t);
        else UserControlUpdate(w, i, t);
        if (w->f[i].counterFlag && w->mActive && w->mState >= BM_READY) { w->f[i].counterFlag = 0; Text(w, 7 + i, t); }     /* CBeatEmUpGame HUD render: LaunchGameTextAnimation(7 + slot) */
        }
    if (w->mActive && w->mState == BM_DONE) return;                                                            /* state 0xf: the original returns before the camera/collision step */
    CollisionChecker(w);
    for (int i = 0; i < 2; ++i)
        { BFFighter* f = &w->f[i]; if (f->health == 0 && InGroup(f, BG_DEFEATED) && f->frame >= f->total - 1) w->ko = i; }
    if (w->mActive) MatchUpdate(w, t);
}
void BF_Update(BFWorld* w, u32 now)
{
    if (now <= w->lastNow) return;
    u32 t = w->lastNow;
    while (t < now) { t += 16; if (t > now) t = now; w->now = t; Step(w, t); }
    w->lastNow = now;
}

void BF_SoundMask(const BFFighter* f, u8* mask, int nBytes)
{
    const BFSet* s = f->set; if (!s || !s->snd) return;
    for (int a = 0; a < s->nAnim; ++a)
        {
        if (a < BF_MAXANIM && !f->animOk[a]) continue;                                    /* animation not loaded by the original (IsAnimationAllowed) */
        int st = s->sndRange[2 * a], n = s->sndRange[2 * a + 1];
        for (int i = 0; i < n; ++i)
            {
            const BFSndRec* r = &s->snd[st + i];
            if (!SoundAllowed(f, a, r)) continue;
            if ((r->sid >> 3) < nBytes) mask[r->sid >> 3] |= (u8)(1 << (r->sid & 7));
            }
        }
}
