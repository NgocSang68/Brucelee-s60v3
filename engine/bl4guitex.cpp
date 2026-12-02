// bl4guitex.cpp - BGT1 lossless GUI texture pack reader with bounded LRU cache.
#include "bl4guitex.h"

static unsigned rd32(const unsigned char* p) {
    return (unsigned)p[0] | ((unsigned)p[1] << 8) | ((unsigned)p[2] << 16) | ((unsigned)p[3] << 24);
}
static unsigned short rd16(const unsigned char* p) {
    return (unsigned short)((unsigned)p[0] | ((unsigned)p[1] << 8));
}
static char tolow(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c; }

static void normalize_stem(const char* in, char out[48]) {
    const char* s = in;
    for (const char* q = in; *q; ++q) {
        if (*q == '/' || *q == '\\') s = q + 1;
    }
    int n = 0;
    while (s[n] && n < 47) {
        out[n] = tolow(s[n]);
        ++n;
    }
    out[n] = 0;
    // Strip trailing ".tex" if present
    if (n >= 4 && out[n - 4] == '.' && out[n - 3] == 't' && out[n - 2] == 'e' && out[n - 1] == 'x') {
        out[n - 4] = 0;
    }
}

static int cmp_str(const char* a, const char* b) {
    while (*a && *a == *b) { ++a; ++b; }
    return (int)(unsigned char)*a - (int)(unsigned char)*b;
}

static void init_common(BLGuiTexPack* p, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* user, unsigned maxCacheBytes) {
    p->nTex = 0; p->dir = 0; p->memBase = 0; p->memSize = 0; p->readFn = 0;
    p->allocFn = allocFn; p->freeFn = freeFn; p->user = user;
    p->clock = 0; p->maxCacheBytes = maxCacheBytes; p->curCacheBytes = 0;
    for (int i = 0; i < BLGT_CACHE_SLOTS; ++i) {
        p->cache[i].idx = -1; p->cache[i].stamp = 0; p->cache[i].w = 0; p->cache[i].h = 0;
        p->cache[i].hasAlpha = 0; p->cache[i].argb = 0;
    }
}

static void parse_dir_raw(BLGTDirEntry* dst, const unsigned char* raw, int n) {
    for (int i = 0; i < n; ++i) {
        const unsigned char* e = raw + i * 64;
        for (int k = 0; k < 48; ++k) dst[i].name[k] = (char)e[k];
        dst[i].name[47] = 0;
        dst[i].off = rd32(e + 48);
        dst[i].dataSize = rd32(e + 52);
        dst[i].w = rd16(e + 56);
        dst[i].h = rd16(e + 58);
        dst[i].hasAlpha = e[60];
        dst[i].rle = e[61];
        dst[i].pad = rd16(e + 62);
    }
}

int BLGT_OpenStream(BLGuiTexPack* p, BLGTReadFn readFn, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* user, unsigned maxCacheBytes) {
    init_common(p, allocFn, freeFn, user, maxCacheBytes);
    if (!readFn || !allocFn || !freeFn) return 1;
    unsigned char hdr[32];
    if (readFn(user, 0, hdr, 32) != 32) return 2;
    if (rd32(hdr) != 0x31544742u || rd32(hdr + 4) != 1u) return 3;
    int n = (int)rd32(hdr + 8);
    unsigned offDir = rd32(hdr + 12);
    if (n <= 0 || n > 4096) return 4;
    unsigned rawBytes = (unsigned)n * 64u;
    unsigned char* raw = (unsigned char*)allocFn(user, rawBytes);
    if (!raw) return 5;
    if (readFn(user, offDir, raw, rawBytes) != (int)rawBytes) { freeFn(user, raw); return 6; }
    BLGTDirEntry* dir = (BLGTDirEntry*)allocFn(user, (unsigned)n * (unsigned)sizeof(BLGTDirEntry));
    if (!dir) { freeFn(user, raw); return 5; }
    parse_dir_raw(dir, raw, n);
    freeFn(user, raw);
    p->nTex = n;
    p->dir = dir;
    p->readFn = readFn;
    return 0;
}

int BLGT_OpenMem(BLGuiTexPack* p, const unsigned char* mem, unsigned memSize, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* user, unsigned maxCacheBytes) {
    init_common(p, allocFn, freeFn, user, maxCacheBytes);
    if (!mem || memSize < 32 || !allocFn || !freeFn) return 1;
    if (rd32(mem) != 0x31544742u || rd32(mem + 4) != 1u) return 3;
    int n = (int)rd32(mem + 8);
    unsigned offDir = rd32(mem + 12);
    if (n <= 0 || n > 4096 || offDir + (unsigned)n * 64u > memSize) return 4;
    BLGTDirEntry* dir = (BLGTDirEntry*)allocFn(user, (unsigned)n * (unsigned)sizeof(BLGTDirEntry));
    if (!dir) return 5;
    parse_dir_raw(dir, mem + offDir, n);
    p->nTex = n;
    p->dir = dir;
    p->memBase = mem;
    p->memSize = memSize;
    return 0;
}

void BLGT_FlushCache(BLGuiTexPack* p) {
    if (!p || !p->freeFn) return;
    for (int i = 0; i < BLGT_CACHE_SLOTS; ++i) {
        if (p->cache[i].argb) {
            p->freeFn(p->user, p->cache[i].argb);
            p->cache[i].argb = 0;
        }
        p->cache[i].idx = -1;
        p->cache[i].stamp = 0;
    }
    p->curCacheBytes = 0;
}

void BLGT_Close(BLGuiTexPack* p) {
    if (!p) return;
    BLGT_FlushCache(p);
    if (p->dir && p->freeFn) p->freeFn(p->user, p->dir);
    p->dir = 0; p->nTex = 0; p->memBase = 0; p->readFn = 0;
}

int BLGT_Find(const BLGuiTexPack* p, const char* name) {
    if (!p || !p->dir || !name || !name[0]) return -1;
    char key[48];
    normalize_stem(name, key);
    int lo = 0, hi = p->nTex - 1;
    while (lo <= hi) {
        int mid = (lo + hi) >> 1;
        int c = cmp_str(p->dir[mid].name, key);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

static bool rle_decode(const unsigned char* src, unsigned srcLen, unsigned* dst, unsigned nPix) {
    const unsigned char* s = src;
    const unsigned char* sEnd = src + srcLen;
    unsigned* d = dst;
    unsigned* dEnd = dst + nPix;
    while (d < dEnd && s < sEnd) {
        unsigned char hdr = *s++;
        unsigned cnt = (unsigned)(hdr & 0x7fu) + 1u;
        unsigned rem = (unsigned)(dEnd - d);
        if (cnt > rem) cnt = rem;
        if (hdr & 0x80u) {
            if (s + 4 > sEnd) return false;
            unsigned val = rd32(s); s += 4;
            unsigned* de = d + cnt;
            while (d + 4 <= de) { d[0] = val; d[1] = val; d[2] = val; d[3] = val; d += 4; }
            while (d < de) *d++ = val;
        } else {
            unsigned bytes = cnt << 2;
            if (s + bytes > sEnd) return false;
            if ((((unsigned long)s) & 3u) == 0u) {
                const unsigned* sw = (const unsigned*)s;
                unsigned* de = d + cnt;
                while (d + 4 <= de) { d[0] = sw[0]; d[1] = sw[1]; d[2] = sw[2]; d[3] = sw[3]; d += 4; sw += 4; }
                while (d < de) *d++ = *sw++;
                s += bytes;
            } else {
                unsigned* de = d + cnt;
                while (d < de) { *d++ = rd32(s); s += 4; }
            }
        }
    }
    return d == dEnd;
}

static int evict_one(BLGuiTexPack* p) {
    int best = -1;
    unsigned bestStamp = 0xffffffffu;
    for (int i = 0; i < BLGT_CACHE_SLOTS; ++i) {
        if (p->cache[i].idx >= 0 && p->cache[i].stamp <= bestStamp) {
            bestStamp = p->cache[i].stamp;
            best = i;
        }
    }
    if (best >= 0) {
        unsigned sz = (unsigned)p->cache[best].w * (unsigned)p->cache[best].h * 4u;
        if (p->cache[best].argb) p->freeFn(p->user, p->cache[best].argb);
        p->cache[best].argb = 0;
        p->cache[best].idx = -1;
        p->cache[best].stamp = 0;
        if (p->curCacheBytes >= sz) p->curCacheBytes -= sz; else p->curCacheBytes = 0;
    }
    return best;
}

bool BLGT_GetByIndex(BLGuiTexPack* p, int idx, BLGuiImg* out) {
    if (!p || !out || idx < 0 || idx >= p->nTex) return false;
    const BLGTDirEntry& e = p->dir[idx];
    // Fast path: raw uncompressed in memory -> zero copy!
    if (p->memBase && e.rle == 0 && e.off + e.dataSize <= p->memSize) {
        out->w = e.w; out->h = e.h; out->hasAlpha = e.hasAlpha;
        out->argb = (const unsigned*)(p->memBase + e.off);
        return true;
    }
    // Check LRU cache
    for (int i = 0; i < BLGT_CACHE_SLOTS; ++i) {
        if (p->cache[i].idx == idx && p->cache[i].argb) {
            p->cache[i].stamp = ++p->clock;
            out->w = p->cache[i].w; out->h = p->cache[i].h; out->hasAlpha = p->cache[i].hasAlpha;
            out->argb = p->cache[i].argb;
            return true;
        }
    }
    unsigned nPix = (unsigned)e.w * (unsigned)e.h;
    unsigned needBytes = nPix * 4u;
    if (nPix == 0) return false;
    // Evict until we have a free slot and fit within maxCacheBytes
    int slot = -1;
    while (p->maxCacheBytes > 0 && p->curCacheBytes + needBytes > p->maxCacheBytes) {
        int ev = evict_one(p);
        if (ev < 0) break;
    }
    for (int i = 0; i < BLGT_CACHE_SLOTS; ++i) {
        if (p->cache[i].idx < 0) { slot = i; break; }
    }
    if (slot < 0) slot = evict_one(p);
    if (slot < 0) return false;

    unsigned* pix = (unsigned*)p->allocFn(p->user, needBytes);
    if (!pix) {
        // Retry once after flushing entire cache
        BLGT_FlushCache(p);
        slot = 0;
        pix = (unsigned*)p->allocFn(p->user, needBytes);
        if (!pix) return false;
    }

    bool ok = false;
    if (p->memBase) {
        if (e.off + e.dataSize <= p->memSize) {
            ok = rle_decode(p->memBase + e.off, e.dataSize, pix, nPix);
        }
    } else if (p->readFn) {
        if (e.rle == 0) {
            ok = (p->readFn(p->user, e.off, (unsigned char*)pix, needBytes) == (int)needBytes);
        } else {
            unsigned char* tmp = (unsigned char*)p->allocFn(p->user, e.dataSize);
            if (!tmp) {
                // Retry once after flushing cached textures so large RLE VS portraits never vanish under tight RAM
                BLGT_FlushCache(p);
                slot = 0;
                tmp = (unsigned char*)p->allocFn(p->user, e.dataSize);
            }
            if (tmp) {
                if (p->readFn(p->user, e.off, tmp, e.dataSize) == (int)e.dataSize) {
                    ok = rle_decode(tmp, e.dataSize, pix, nPix);
                }
                p->freeFn(p->user, tmp);
            }
        }
    }
    if (!ok) {
        p->freeFn(p->user, pix);
        return false;
    }
    p->cache[slot].idx = idx;
    p->cache[slot].stamp = ++p->clock;
    p->cache[slot].w = e.w;
    p->cache[slot].h = e.h;
    p->cache[slot].hasAlpha = e.hasAlpha;
    p->cache[slot].argb = pix;
    p->curCacheBytes += needBytes;
    out->w = e.w; out->h = e.h; out->hasAlpha = e.hasAlpha; out->argb = pix;
    return true;
}

bool BLGT_Get(BLGuiTexPack* p, const char* name, BLGuiImg* out) {
    int idx = BLGT_Find(p, name);
    return idx >= 0 && BLGT_GetByIndex(p, idx, out);
}
