#include "bl4lang.h"
static unsigned U32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24); }
static unsigned char lo_ascii(unsigned char c) { return (c >= 'A' && c <= 'Z') ? (unsigned char)(c + 32) : c; }
static int str_cmp_ci(const char* a, const char* b) {
    while (*a && lo_ascii((unsigned char)*a) == lo_ascii((unsigned char)*b)) { ++a; ++b; }
    return (int)lo_ascii((unsigned char)*a) - (int)lo_ascii((unsigned char)*b);
}
bool BLLang_Open(BLLang* l, const unsigned char* d, unsigned size) {
    if (size < 16 || d[0] != 'B' || d[1] != 'L' || d[2] != 'N' || d[3] != 'G' || U32(d + 4) != 1) return false;
    l->n = U32(d + 8); l->ent = d + 12; l->blob = l->ent + 8 * l->n + 4; return true;
}
const char* BLLang_Get(const BLLang* l, const char* key) {
    if (!l || !key) return 0;
    unsigned lo = 0, hi = l->n;
    while (lo < hi) {
        unsigned m = (lo + hi) / 2;
        const char* k = (const char*)l->blob + U32(l->ent + 8 * m);
        int c = str_cmp_ci(key, k);
        if (c == 0) return (const char*)l->blob + U32(l->ent + 8 * m + 4);
        if (c < 0) hi = m; else lo = m + 1;
    }
    return 0;
}
