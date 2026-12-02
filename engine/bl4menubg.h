// bl4menubg.h - exact port of krm::CMenuBackground (libdefault.so 0x215e84, 0x216064, 0x216588, 0x216e4c).
// 7 original menu background artworks rotating every 10000 ms with 3000 ms crossfade,
// plus pulsing BL_GUI_backgrond_black_filter vignette + film flicker + vertical scratches & dust noise (40 ms tick).
#ifndef BL4MENUBG_H
#define BL4MENUBG_H
#include "bl4canvas.h"
#include "bl4guitex.h"

struct BLMenuBgScratch {
    float x;
    float alpha;
    int   dir;
};
struct BLMenuBgSpeck {
    float x, y;
    int   tile; // 0..7
};

struct BLMenuBg {
    int   curPic;
    int   prevPic;
    unsigned lastSwitchMs;
    unsigned lastNoiseMs;
    unsigned rng;
    int   nSpecks;
    BLMenuBgScratch scratches[4];
    BLMenuBgSpeck   specks[20];
};

void BLMenuBg_Init(BLMenuBg* bg, unsigned nowMs, unsigned seed);
void BLMenuBg_SetPic(BLMenuBg* bg, int picIdx, unsigned nowMs);
void BLMenuBg_Render(BLMenuBg* bg, BLCanvas* cv, BLGuiTexPack* tp, unsigned nowMs);

#endif
