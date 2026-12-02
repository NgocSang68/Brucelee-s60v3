// bl4font.h - exact port of krm::gui::CFont (glyph lookup / text extents / RGBA32 glyph + embedded 0xE000+ icon renderer).
// Reads .bfont (tools/font_export.py). Pure C++98, zero STL.
#ifndef BL4FONT_H
#define BL4FONT_H
struct BLFont {
    unsigned count;
    const unsigned short* codes;  const unsigned* dataOff;  const unsigned char* data;
    const signed char* offX;      const signed char* offY;
    const unsigned char* width;   const unsigned char* height;  const signed char* adv;
    const unsigned char* kern;    unsigned kernCount;      // 8 bytes/entry: u16 first, u16 second, s16 dx, u16 pad
    int   kernIndex[256];         // first kerning index for 'first' = i (or -1) (CFont::Init 0x473794)
    int   spaceAdv;               // +0x3c: advance of ' ' (0 if absent)
    int   metHeight, metAsc, metDesc;                       // +0x40, +0x44, +0x48
    unsigned iconCount; const unsigned short* iconSize;     // +0x54, +0x50
    const unsigned short* iconData;                         // +0x4c: RGBA4444 pixels for icons 0xE000..
    // hash table by high byte (CFont::_BuildHashTables 0x472a00): entries[pageStart[p] .. pageStart[p+1])
    unsigned pageStart[257]; unsigned* entries;             // entries = caller storage (count elems)
};
// 'entries' phai tro toi vung >= count*4 byte. Tra false neu file sai.
bool BLFont_Open(BLFont* f, const unsigned char* file, unsigned size, unsigned* entriesStorage);
int  BLFont_FindGlyph(const BLFont* f, unsigned code);                          // _FindGlyph 0x472248 (-1 = khong co)
unsigned BLFont_Utf8Next(const unsigned char** p);                              // giai ma UTF-8 DUNG nhu goc (ca chuoi cut/sai)
// CFont::GetTextExtents 0x473030: hop bao cua chu bat dau tai but (x,y); min/max = {x,y}
void BLFont_GetTextExtents(const BLFont* f, const unsigned char* text, const unsigned char* end, int x, int y, int mn[2], int mx[2]);
// CFont::RenderTextRGBA32 0x472bec: ve vao dst (diem goc but), stride (pixel), cat theo (ax,ay)=(-x,-y) va (bx,by)=(W-1-x,H-1-y)
void BLFont_RenderText(const BLFont* f, const unsigned char* text, const unsigned char* end, unsigned* dst, unsigned stride,
                       int ax, int ay, int bx, int by, float r, float g, float b);
#endif
