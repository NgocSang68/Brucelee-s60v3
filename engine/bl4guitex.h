// bl4guitex.h - indexed lossless ARGB8888 GUI texture pack reader (BGT1, tools/guitex_export.py).
// C++98, zero STL. Supports either in-memory buffer OR streaming file read callback with bounded LRU cache
// so menu textures use 0 bytes of RAM during 3D fights on Nokia E72.
#ifndef BL4GUITEX_H
#define BL4GUITEX_H

#define BLGT_CACHE_SLOTS 16

struct BLGTDirEntry {
    char name[48];
    unsigned off;
    unsigned dataSize;
    unsigned short w, h;
    unsigned char hasAlpha, rle;
    unsigned short pad;
};

struct BLGTCacheSlot {
    int idx;            // -1 if unused
    unsigned stamp;
    int w, h;
    unsigned char hasAlpha;
    unsigned* argb;     // caller/allocator owned w*h u32 (0xAARRGGBB)
};

typedef int  (*BLGTReadFn)(void* user, unsigned off, unsigned char* dst, unsigned len);
typedef void* (*BLGTAllocFn)(void* user, unsigned bytes);
typedef void  (*BLGTFreeFn)(void* user, void* ptr);

struct BLGuiTexPack {
    int nTex;
    BLGTDirEntry* dir;          // nTex entries sorted ASCII lowercase
    // Either in-memory mode (memBase != 0) or streaming callback mode (readFn != 0)
    const unsigned char* memBase;
    unsigned memSize;
    BLGTReadFn  readFn;
    BLGTAllocFn allocFn;
    BLGTFreeFn  freeFn;
    void*       user;
    unsigned    clock;
    unsigned    maxCacheBytes;
    unsigned    curCacheBytes;
    BLGTCacheSlot cache[BLGT_CACHE_SLOTS];
};

struct BLGuiImg {
    int w, h;
    unsigned char hasAlpha;
    const unsigned* argb;       // 0xAARRGGBB
};

// Open from streaming callback (reads only 32B header + nTex*64B directory via allocFn). Returns 0 on success.
int BLGT_OpenStream(BLGuiTexPack* p, BLGTReadFn readFn, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* user, unsigned maxCacheBytes);
// Open from in-memory buffer (dir points directly into mem; decoded RLE textures cached via allocFn). Returns 0 on success.
int BLGT_OpenMem(BLGuiTexPack* p, const unsigned char* mem, unsigned memSize, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* user, unsigned maxCacheBytes);
// Flush all cached decoded textures (call when entering a 3D fight to free 100% of GUI texture RAM!).
void BLGT_FlushCache(BLGuiTexPack* p);
// Close pack and free directory + all cached textures.
void BLGT_Close(BLGuiTexPack* p);

// Case-insensitive binary search by stem name (strips path and .tex extension if present). Returns -1 if not found.
int BLGT_Find(const BLGuiTexPack* p, const char* name);
// Acquire decoded texture by index or name. Returned pointer stays valid until next BLGT_Get / BLGT_FlushCache.
bool BLGT_GetByIndex(BLGuiTexPack* p, int idx, BLGuiImg* out);
bool BLGT_Get(BLGuiTexPack* p, const char* name, BLGuiImg* out);

#endif
