// bl4text.h - port of krm::gui::CText (0x4b04a8, 0x4af990, 0x4af18c, 0x4aef64),
// krm::gui::CTextGen (0x4874bc, 0x486bcc, 0x487980), and krm::krt::UTF8ToUpper (0x2f863c).
// C++98, no STL, no heap allocation. Verified bit-exact against libdefault.so via Unicorn (tools/emu_text.py).
#ifndef BL4TEXT_H
#define BL4TEXT_H
#include "bl4font.h"

enum BLTextAlign { BLTXT_LEFT = 0, BLTXT_CENTER = 1, BLTXT_RIGHT = 2 };
enum BLTextEffect { BLTXT_NONE = 0, BLTXT_STROKE = 1, BLTXT_STRONG = 2, BLTXT_BIGSTROKE = 3, BLTXT_SHADOW = 4 };

struct BLFontBank {
    const BLFont* fonts[10];
    int count;
};

struct BLTextChunk {
    const BLFont* font;
    float r, g, b, a;
    int ws;            // low byte = space count, high bits (>>8) = newline count
    int minX, minY;
    int maxX, maxY;
    int posX, posY;
    const unsigned char* beg;
    const unsigned char* end;
    int lineIdx;
};

// Exact port of krm::krt::UTF8ToUpper (0x2f863c). dst must have room for at least strlen(src)+1 bytes.
void BLText_Utf8ToUpper(const unsigned char* src, unsigned char* dst, int dstCap);

// Exact port of CText::Init (0x4b04a8) + _GetChunks (0x4af990) + _MoveChunks (0x4af18c) + CTextGen::Init (0x4874bc).
// Fills chunks[0..*outNChunks-1], sets *outW, *outH (clamped to boxW, boxH) and *outTexW, *outTexH (pow2, >=32x16, <=1024).
// Returns true on success (false if fontId is missing).
bool BLText_Layout(const BLFontBank* bank, int fontId, const unsigned char* text,
                   int boxW, int boxH, int align, int effect,
                   float r, float g, float b, float a,
                   BLTextChunk* chunks, int maxChunks, int* outNChunks,
                   int* outW, int* outH, int* outTexW, int* outTexH);

// Exact port of CTextGen::CreateTextureData (0x487980) -> CText::Render (0x4aef64) + BL4TxApply.
// rgbaBuf must hold at least (*outTexW) * (*outTexH) unsigned ints (pixel format 0xAABBGGRR, memory R,G,B,A).
// strokeCol is 0x00BBGGRR (r | g<<8 | b<<16), matching CTextProvider+0x1c.
bool BLText_Render(const BLFontBank* bank, int fontId, const unsigned char* text,
                   int boxW, int boxH, int align, int effect,
                   float r, float g, float b, float a, unsigned strokeCol,
                   BLTextChunk* chunkBuf, int maxChunks,
                   unsigned* rgbaBuf, int bufCapPixels,
                   int* outW, int* outH, int* outTexW, int* outTexH);

#endif
