// bl4gui.cpp - xem bl4gui.h. Moi ham ghi dia chi ham goc (decompile) tuong ung.
#include "bl4gui.h"

static int TruncF(float x) {                 // vcvt.s32.f32
    if (x != x) return 0;
    if (x >= 2147483647.0f) return 2147483647;
    if (x <= -2147483648.0f) return (int)(-2147483647 - 1);
    return (int)x;
}

void BLGui_Init(BLGuiLayout* L, int dw, int dh) {
    L->nCtl = 0; L->noAuto = false; L->dw = dw; L->dh = dh; L->curw = dw; L->curh = dh;
    for (int a = 0; a < 2; a++) { L->ax[a].nA = L->ax[a].nB = L->ax[a].nCh = L->ax[a].nDef = 0; L->ax[a].conflictB = false; }
}

static void ClearSpring(BLGuiSpring* s) {
    s->offset = 0; s->L = BLG_BORDER; s->R = BLG_BORDER; s->soft = s->d = s->adj = s->conf = s->placed = 0;
    s->weight = 0; s->orig = 0.0f; s->f1c = s->f1d = 0;
}

// CLayout::FillSpringList 0x481ae8
static void FillSpringList(BLGuiLayout* L, int ax) {
    BLGuiAxis& X = L->ax[ax];
    bool vert = (ax == 1);
    float dim = (float)(vert ? L->dh : L->dw);
    X.nA = 0; X.nB = 0;
    for (int i = 0; i < X.nDef && X.nA < BLG_MAXSPR; i++) {
        BLGuiSpring& s = X.A[X.nA++]; ClearSpring(&s);
        s.L = X.defs[i].L; s.R = X.defs[i].R;
        s.soft = (X.defs[i].type == 1); s.f1c = (X.defs[i].type == 2); s.f1d = 1;
        float end = 0.0f;
        if (s.L != BLG_BORDER) end = L->ctl[s.L].pos[ax] + L->ctl[s.L].size[ax];
        float tot = dim;
        if (s.R != BLG_BORDER) { tot = L->ctl[s.R].pos[ax]; s.orig = tot; }
        s.weight = TruncF(tot - end);
    }
    for (int j = 0; j < L->nCtl && X.nB < BLG_MAXCTL; j++) {
        const BLGuiCtl& c = L->ctl[j];
        BLGuiSpring& b = X.B[X.nB++]; ClearSpring(&b);
        b.L = 0xff0; b.R = 0xff0;
        b.soft = ((vert ? c.vs : c.hs) == 1);
        b.weight = TruncF(c.size[ax]); b.orig = c.size[ax];
        if (X.nA) { b.f1c = X.A[X.nA - 1].f1c; b.f1d = X.A[X.nA - 1].f1d; }
        bool hasL = false;
        for (int k = 0; k < X.nA; k++) if (X.A[k].R == j && X.A[k].f1c == 0) { hasL = true; break; }
        if (!hasL && !L->noAuto && X.nA < BLG_MAXSPR) {
            BLGuiSpring& n = X.A[X.nA++]; ClearSpring(&n);
            n.L = BLG_BORDER; n.R = j; n.soft = 1;
            n.weight = TruncF(c.pos[ax]); n.orig = c.pos[ax];
        }
        bool hasR = false;
        for (int k = 0; k < X.nA; k++) if (X.A[k].L == j && X.A[k].f1c == 0) { hasR = true; break; }
        if (!hasR && !L->noAuto && X.nA < BLG_MAXSPR) {
            BLGuiSpring& n = X.A[X.nA++]; ClearSpring(&n);
            n.L = j; n.R = BLG_BORDER; n.soft = 1;
            n.orig = dim; n.weight = TruncF(dim - (c.pos[ax] + c.size[ax]));
        }
    }
}

static int CountChilds(const BLGuiAxis& X, int ctrl) {       // 0x48002c
    int n = 0;
    for (int k = 0; k < X.nA; k++) if (X.A[k].L == ctrl && X.A[k].f1c == 0) n++;
    return n;
}

// CLayout::FillChain 0x482d54 (chain truyen theo GIA TRI cho moi nhanh)
static void FillChain(BLGuiAxis& X, int k, BLGuiChain chain) {
    if (chain.n < BLG_CHAINLEN) chain.idx[chain.n] = k;
    chain.n++;
    int R = X.A[k].R;
    if (R == BLG_BORDER || CountChilds(X, R) == 0) {
        if (X.nCh < BLG_MAXCHAIN) X.ch[X.nCh++] = chain;
        return;
    }
    for (int m = 0; m < X.nA; m++)
        if (X.A[m].L == R && X.A[m].f1c == 0) FillChain(X, m, chain);
}

static void FillChains(BLGuiLayout* L, int ax) {              // 0x482f24
    BLGuiAxis& X = L->ax[ax];
    X.nCh = 0;
    for (int k = 0; k < X.nA; k++)
        if (X.A[k].L == BLG_BORDER) { BLGuiChain c; c.n = 0; FillChain(X, k, c); }
}

void BLGui_Build(BLGuiLayout* L) {
    for (int a = 0; a < 2; a++) { FillSpringList(L, a); FillChains(L, a); }
}

static int CountSoft(const BLGuiAxis& X, const BLGuiChain& c) {           // 0x480170
    int n = 0;
    for (int i = 0; i < c.n; i++) {
        const BLGuiSpring& a = X.A[c.idx[i]];
        if (a.soft) n++;
        if (a.L != BLG_BORDER && X.B[a.L].soft) n++;
    }
    return n;
}
static int CountSoftWeight(const BLGuiAxis& X, const BLGuiChain& c) {     // 0x4800f0
    int w = 0;
    for (int i = 0; i < c.n; i++) {
        const BLGuiSpring& a = X.A[c.idx[i]];
        if (a.soft) w += a.weight;
        if (a.L != BLG_BORDER && X.B[a.L].soft) w += X.B[a.L].weight;
    }
    return w;
}
static void ResizeASpring(int delta, BLGuiSpring* s) {                    // 0x4801e8
    if (s->adj && s->offset != delta) { s->conf = 1; return; }
    s->offset += delta;        // (ca khi da chinh va bang nhau: cong them -> gap doi, dung ma may)
    s->adj = 1;
}
static void ComputeResizeForSpringChain(int extra, BLGuiAxis& X, const BLGuiChain& c) {   // 0x480224
    int tw = CountSoftWeight(X, c);
    float fac = (float)extra / (float)tw;
    for (int i = 0; i < c.n; i++) {
        BLGuiSpring* a = &X.A[c.idx[i]];
        if (a->soft) ResizeASpring(TruncF((float)a->weight * fac), a);
        if (a->L != BLG_BORDER && X.B[a->L].soft) {
            BLGuiSpring* b = &X.B[a->L];
            ResizeASpring(TruncF((float)b->weight * fac), b);
        }
    }
}
static int CheckConflict(const BLGuiSpring* v, int n) {                   // 0x480094
    for (int i = 0; i < n; i++) if (v[i].conf) return i;
    return -1;
}
static void ResolveConflict(int cidx, int extra, BLGuiAxis& X) {          // 0x480320
    int best = -1, bi = -1;
    for (int ci = 0; ci < X.nCh; ci++) {
        const BLGuiChain& c = X.ch[ci];
        bool has = false;
        for (int i = 0; i < c.n; i++) if (c.idx[i] == cidx) { has = true; break; }
        if (!has) continue;
        int v = c.n - CountSoft(X, c);
        if (best < v) { best = v; bi = ci; }
    }
    if (bi < 0) return;        // gioc doc chains[-1] (rac), khong xay ra voi du lieu that
    const BLGuiChain& c = X.ch[bi];
    for (int i = 0; i < c.n; i++) {
        BLGuiSpring* a = &X.A[c.idx[i]];
        a->offset = 0; a->adj = 0; a->d = 1;
        if (a->L != BLG_BORDER) { BLGuiSpring* b = &X.B[a->L]; b->offset = 0; b->d = 1; b->adj = 0; }
    }
    ComputeResizeForSpringChain(extra, X, c);
}

static void ResizeWithSpringChains(BLGuiLayout* L, int extra, int ax) {   // 0x4813c8
    BLGuiAxis& X = L->ax[ax];
    for (int i = 0; i < X.nA; i++) { BLGuiSpring& a = X.A[i]; a.offset = 0; a.placed = 0; a.conf = 0; a.adj = 0; a.d = 0; }
    for (int i = 0; i < X.nB; i++) { X.B[i].offset = 0; X.B[i].placed = 0; }   // B: chi 2 truong nay (dung ma may)
    for (int ci = 0; ci < X.nCh; ci++) ComputeResizeForSpringChain(extra, X, X.ch[ci]);
    int ic = CheckConflict(X.A, X.nA);
    if (ic != -1) ResolveConflict(ic, extra, X);
    X.conflictB = (CheckConflict(X.B, X.nB) != -1);
    for (int ci = 0; ci < X.nCh; ci++) {
        const BLGuiChain& c = X.ch[ci];
        float acc = 0.0f;                                      // dat lai moi chuoi
        for (int k = 0; k < c.n; k++) {
            BLGuiSpring& a = X.A[c.idx[k]];
            if (a.R == BLG_BORDER) continue;
            BLGuiCtl& ct = L->ctl[a.R];
            if (a.soft) acc = acc + (float)a.offset;
            if (!a.placed) { ct.pos[ax] = a.orig + acc; a.placed = 1; }
            BLGuiSpring& b = X.B[a.R];
            acc = acc + (float)b.offset;
            if (b.soft && !b.placed) { ct.size[ax] = b.orig + (float)b.offset; b.placed = 1; }
        }
    }
}

void BLGui_Resize(BLGuiLayout* L, int dw, int dh) {            // 0x481768
    if (dw != L->curw || dh != L->curh) {
        ResizeWithSpringChains(L, dw - L->dw, 0);
        ResizeWithSpringChains(L, dh - L->dh, 1);
        L->curw = dw; L->curh = dh;
    }
}
