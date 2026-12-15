// bl4canvas.h - 2D GUI canvas implementing krm::gui::CCanvas (0x48a0a8, 0x48a4ac, 0x489a14)
// with krm::sal::ReferenceResolution(480, 320) -> display (320, 240) (0x256040).
// C++98, zero STL. Includes a bounded LRU text texture cache for fast ARM11 menu rendering.
#ifndef BL4CANVAS_H
#define BL4CANVAS_H
#include "bl4text.h"
#include "bl4guitex.h"

#define BLC_CLIP_MAX 8
#define BLC_TEXT_CACHE 64

struct BLCRect { int x0, y0, x1, y1; }; // display pixel clip bounds [x0, x1) x [y0, y1)

struct BLCTextEntry {
    unsigned hash;
    int fontId, boxW, boxH, align, effect;
    unsigned strokeCol;
    int outW, outH;     // reference-space measured dimensions (480x320)
    int dispW, dispH;   // pre-scaled display-space cached dimensions (320x240)
    unsigned stamp;
    unsigned* argb;     // dispW * dispH premul ARGB + trailing dispH * 2 short row spans [x0,x1) in ONE alloc!
};

struct BLCanvas {
    unsigned* fb;
    int dispW, dispH;
    int refW, refH;
    int vpX, vpY, vpW, vpH; // active UI viewport inside display (0,0,dispW,dispH)
    float scaleX, scaleY;   // precomputed vpW/refW and vpH/refH (eliminates float div per widget!)
    float textScaleX, textScaleY; // display px per native font px (equals scaleX/scaleY on landscape; aspect-safe on portrait)
    // Origin offset in reference space + display clip stack
    float offX[BLC_CLIP_MAX], offY[BLC_CLIP_MAX];
    BLCRect clip[BLC_CLIP_MAX];
    int depth;
    // Text rendering resources (owned by caller)
    const BLFontBank* fonts;
    BLGTAllocFn allocFn;
    BLGTFreeFn  freeFn;
    void*       allocUser;
    unsigned    textClock;
    BLCTextEntry tcache[BLC_TEXT_CACHE];
};

void BLC_Init(BLCanvas* c, unsigned* fb, int dispW, int dispH, int refW, int refH,
              const BLFontBank* fonts, BLGTAllocFn allocFn, BLGTFreeFn freeFn, void* allocUser);
void BLC_BeginFrame(BLCanvas* c, unsigned* fb);
void BLC_FlushTextCache(BLCanvas* c);

// Reference-space subsection (mirrors CCanvas::EnterSubSection / LeaveSection)
void BLC_PushSection(BLCanvas* c, float rx, float ry, float rw, float rh);
void BLC_PopSection(BLCanvas* c);

// Solid / alpha-blended rectangle in current section's reference coords
void BLC_DrawRect(BLCanvas* c, float rx, float ry, float rw, float rh, int r, int g, int b, int a);

// Sprite blit in current section's reference coords.
// If sw<=0 or sh<=0 uses full texture. Color tint r,g,b,a in 0..255.
void BLC_DrawSprite(BLCanvas* c, const BLGuiImg* img,
                    float rx, float ry, float rw, float rh,
                    int sx, int sy, int sw, int sh,
                    int r, int g, int b, int a, bool alphaBlend);

// Full-display aspect-preserving cover background blit (fills 0..dispW x 0..dispH with zero distortion!).
// biasX1000 in [0..1000]: horizontal focal alignment when cropping wide art for portrait (0=left, 500=center, 1000=right).
void BLC_DrawSpriteCoverBias(BLCanvas* c, const BLGuiImg* img,
                             int sx, int sy, int sw, int sh,
                             int biasX1000, int a, bool alphaBlend);
void BLC_DrawSpriteCover(BLCanvas* c, const BLGuiImg* img,
                         int sx, int sy, int sw, int sh,
                         int a, bool alphaBlend);

// Compute font-native layout box (layW, layH) corresponding to reference-space (boxW, boxH)
void BLC_TextLayoutBox(const BLCanvas* c, int boxW, int boxH, int* outLayW, int* outLayH);

// Full-display direct stretch blit (fills 0..dispW x 0..dispH, e.g. edge vignette overlay)
void BLC_DrawSpriteFull(BLCanvas* c, const BLGuiImg* img,
                        int sx, int sy, int sw, int sh,
                        int a, bool alphaBlend);

// Text draw matching CCanvas::DrawText (0x48a4ac):
// Generates white texture with BLText_Render (always left-aligned when alignShift=true, or explicit align),
// tints by (r,g,b,a) in 0..255, and positions according to align (left: x, center: x - outW/2, right: x - outW) when anchorAlign=true.
// Returns measured text (outW, outH) in reference pixels.
void BLC_DrawText(BLCanvas* c, int fontId, const char* utf8,
                  float rx, float ry, int boxW, int boxH,
                  int align, int effect, unsigned strokeColBGR,
                  int r, int g, int b, int a,
                  bool anchorAlign, int* outW, int* outH);

// Fast cached text dimension lookup (avoids per-frame BLText_Layout in menus/labels)
bool BLC_MeasureTextCached(BLCanvas* c, int fontId, const char* utf8,
                           int boxW, int boxH, int align, int effect,
                           unsigned strokeColBGR, int* outW, int* outH);

// Direct label text draw where alignment happens INSIDE the box [0..boxW) via CText::Init (used by CLabelMenu/CTextLabel).
void BLC_DrawTextBox(BLCanvas* c, int fontId, const char* utf8,
                     float rx, float ry, int boxW, int boxH,
                     int align, int effect, unsigned strokeColBGR,
                     int r, int g, int b, int a,
                     int* outW, int* outH);

#endif
