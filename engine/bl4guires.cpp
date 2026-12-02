#include "bl4guires.h"
static unsigned U16(const unsigned char* p) { return p[0] | (p[1] << 8); }
static unsigned U32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static int str_eq(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

unsigned BLGuiRes_Skip(const BLGNode& n) {
    const unsigned char* p = n.p; int t = p[0];
    if (t == BLGN_STR) return 3;
    if (t == BLGN_INT || t == BLGN_FLOAT) return 5;
    unsigned c, i; const unsigned char* q;
    if (t == BLGN_DICT) { c = U16(p + 1); q = p + 3; for (i = 0; i < c; i++) { BLGNode k; k.p = q + 2; q += 2 + BLGuiRes_Skip(k); } return (unsigned)(q - p); }
    if (t == BLGN_LIST) { c = U16(p + 1); q = p + 3; }
    else { c = p[1]; q = p + 2; }
    for (i = 0; i < c; i++) { BLGNode k; k.p = q; q += BLGuiRes_Skip(k); }
    return (unsigned)(q - p);
}
bool BLGuiRes_Open(BLGuiRes* r, const unsigned char* d, unsigned size) {
    if (size < 20 || d[0] != 'B' || d[1] != 'G' || d[2] != 'U' || d[3] != 'I' || U32(d + 4) != 1) return false;
    r->base = d; r->size = size; r->nStr = U32(d + 8); r->nFile = U32(d + 12);
    r->strOffs = d + 20;
    unsigned blobSize = U32(r->strOffs + 4 * r->nStr);
    r->strBlob = r->strOffs + 4 * r->nStr + 4;
    r->dir = r->strBlob + blobSize;
    r->tree = r->dir + 8 * r->nFile + 4;
    return true;
}
const char* BLGuiRes_Str(const BLGuiRes* r, unsigned idx) { return (const char*)(r->strBlob + U32(r->strOffs + 4 * idx)); }
bool BLGuiRes_Find(const BLGuiRes* r, const char* name, BLGNode* out) {
    for (unsigned i = 0; i < r->nFile; i++)
        if (str_eq(BLGuiRes_Str(r, U32(r->dir + 8 * i)), name)) { out->p = r->tree + U32(r->dir + 8 * i + 4); return true; }
    out->p = 0; return false;
}
int BLGuiRes_Type(const BLGNode& n) { return n.p ? n.p[0] : BLGN_NONE; }
int BLGuiRes_Count(const BLGNode& n) {
    if (!n.p) return 0;
    if (n.p[0] == BLGN_DICT || n.p[0] == BLGN_LIST) return (int)U16(n.p + 1);
    if (n.p[0] == BLGN_TUPLE) return n.p[1];
    return 0;
}
BLGNode BLGuiRes_At(const BLGNode& n, int i) {
    BLGNode r; r.p = 0;
    int c = BLGuiRes_Count(n);
    if (i < 0 || i >= c || (n.p[0] != BLGN_LIST && n.p[0] != BLGN_TUPLE)) return r;
    const unsigned char* q = n.p + (n.p[0] == BLGN_LIST ? 3 : 2);
    for (int k = 0; k < i; k++) { BLGNode x; x.p = q; q += BLGuiRes_Skip(x); }
    r.p = q; return r;
}
BLGNode BLGuiRes_DictAt(const BLGuiRes* r, const BLGNode& n, int i, const char** key) {
    BLGNode o; o.p = 0;
    if (!n.p || n.p[0] != BLGN_DICT || i < 0 || i >= (int)U16(n.p + 1)) return o;
    const unsigned char* q = n.p + 3;
    for (int k = 0; k < i; k++) { BLGNode x; x.p = q + 2; q += 2 + BLGuiRes_Skip(x); }
    if (key) *key = BLGuiRes_Str(r, U16(q));
    o.p = q + 2; return o;
}
BLGNode BLGuiRes_Get(const BLGuiRes* r, const BLGNode& n, const char* key) {
    BLGNode o; o.p = 0;
    if (!n.p || n.p[0] != BLGN_DICT) return o;
    unsigned c = U16(n.p + 1); const unsigned char* q = n.p + 3;
    for (unsigned k = 0; k < c; k++) {
        BLGNode x; x.p = q + 2;
        if (str_eq(BLGuiRes_Str(r, U16(q)), key)) return x;
        q += 2 + BLGuiRes_Skip(x);
    }
    return o;
}
const char* BLGuiRes_AsStr(const BLGuiRes* r, const BLGNode& n) { return (n.p && n.p[0] == BLGN_STR) ? BLGuiRes_Str(r, U16(n.p + 1)) : 0; }
float BLGuiRes_AsReal(const BLGNode& n) {
    if (!n.p) return 0.0f;
    if (n.p[0] == BLGN_INT) return (float)(int)U32(n.p + 1);
    if (n.p[0] == BLGN_FLOAT) { union { unsigned u; float f; } uf; uf.u = U32(n.p + 1); return uf.f; }
    return 0.0f;
}
