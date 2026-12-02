// bl4text.cpp - exact port of krm::gui::CText / CTextGen / UTF8ToUpper from libdefault.so.
#include "bl4text.h"
#include "bl4gtxfx.h"

static inline unsigned utf8_step(const unsigned char** p) {
    return BLFont_Utf8Next(p);
}

// krm::krt::UTF8ToUpper (0x2f863c)
void BLText_Utf8ToUpper(const unsigned char* src, unsigned char* dst, int dstCap) {
    if (!dst || dstCap <= 0) return;
    dst[0] = 0;
    if (!src) return;
    int out = 0;
    const unsigned char* p = src;
    while (*p) {
        unsigned c = utf8_step(&p);
        if (c == 0) break;
        if ((c - 0x61u < 0x1au) || (c - 0xe0u < 0x17u) || (c - 0xf8u < 7u)) c -= 0x20u;
        // Vietnamese Unicode uppercase (Ă/Đ/Ĩ/Ũ/Ơ/Ư + Latin Extended Additional U+1EA0..U+1EF9 odd->even)
        else if (c == 0x0103u || c == 0x0111u || c == 0x0129u || c == 0x0169u || c == 0x01a1u || c == 0x01b0u) c -= 1u;
        else if (c >= 0x1ea1u && c <= 0x1ef9u && (c & 1u)) c -= 1u;
        if (c < 0x80u) {
            if (out + 2 > dstCap) break;
            dst[out++] = (unsigned char)c;
        } else if (c < 0x800u) {
            if (out + 3 > dstCap) break;
            dst[out++] = (unsigned char)(0xc0u | ((c >> 6) & 0x1fu));
            dst[out++] = (unsigned char)(0x80u | (c & 0x3fu));
        } else if (c < 0x10000u) {
            if (out + 4 > dstCap) break;
            dst[out++] = (unsigned char)(0xe0u | ((c >> 12) & 0x0fu));
            dst[out++] = (unsigned char)(0x80u | ((c >> 6) & 0x3fu));
            dst[out++] = (unsigned char)(0x80u | (c & 0x3fu));
        } else {
            if (out + 5 > dstCap) break;
            dst[out++] = (unsigned char)(0xf0u | ((c >> 18) & 0x07u));
            dst[out++] = (unsigned char)(0x80u | ((c >> 12) & 0x3fu));
            dst[out++] = (unsigned char)(0x80u | ((c >> 6) & 0x3fu));
            dst[out++] = (unsigned char)(0x80u | (c & 0x3fu));
        }
        dst[out] = 0;
    }
}

static const BLFont* bank_get(const BLFontBank* bank, int id) {
    if (!bank || id < 0 || id >= bank->count) return 0;
    return bank->fonts[id];
}

// krm::gui::CText::_GetCharFont (0x4af08c)
static const BLFont* get_char_font(const BLFontBank* bank, const BLFont* cur, unsigned code) {
    if (cur && BLFont_FindGlyph(cur, code) >= 0) return cur;
    // fallback: scan bank if any other font has the glyph (mirrors CFontManager::GetCharFont when only loaded fonts exist)
    if (bank) {
        for (int i = 0; i < bank->count; ++i) {
            if (bank->fonts[i] && bank->fonts[i] != cur && BLFont_FindGlyph(bank->fonts[i], code) >= 0)
                return bank->fonts[i];
        }
    }
    return 0;
}

// Exact inline color table from CText::_GetChunks (0x4af990), verified by executing libdefault.so in Unicorn:
static void init_lcolors(float col[10][4], float r, float g, float b, float a) {
    col[0][0] = r;     col[0][1] = g;     col[0][2] = b;     col[0][3] = a;
    col[1][0] = 0.75f; col[1][1] = 0.0f;  col[1][2] = 0.0f;  col[1][3] = 1.0f;
    col[2][0] = 0.0f;  col[2][1] = 0.75f; col[2][2] = 0.0f;  col[2][3] = 1.0f;
    col[3][0] = 1.0f;  col[3][1] = 1.0f;  col[3][2] = 0.0f;  col[3][3] = 1.0f;
    col[4][0] = 0.75f; col[4][1] = 0.6f;  col[4][2] = 0.75f; col[4][3] = 1.0f;
    col[5][0] = 0.0f;  col[5][1] = 0.75f; col[5][2] = 0.75f; col[5][3] = 1.0f;
    col[6][0] = 0.75f; col[6][1] = 0.75f; col[6][2] = 0.0f;  col[6][3] = 1.0f;
    col[7][0] = 1.0f;  col[7][1] = 0.5f;  col[7][2] = 1.0f;  col[7][3] = 1.0f;
    col[8][0] = 0.5f;  col[8][1] = 1.0f;  col[8][2] = 1.0f;  col[8][3] = 1.0f;
    col[9][0] = 1.0f;  col[9][1] = 1.0f;  col[9][2] = 0.5f;  col[9][3] = 1.0f;
}

// krm::gui::CText::_GetChunks (0x4af990)
static int get_chunks(const BLFontBank* bank, const BLFont* baseFont, const unsigned char* text,
                      unsigned maxW, float r, float g, float b, float a,
                      BLTextChunk* chunks, int maxChunks) {
    float lColors[10][4];
    init_lcolors(lColors, r, g, b, a);
    float cr = r, cg = g, cb = b, ca = a;
    const BLFont* curFont = baseFont;
    int nChunks = 0;

    const unsigned char* p = text;
    int ws = 0;
    while (*p != 0) {
        bool hasChars = false;
        const BLFont* chunkFont = 0;
        const unsigned char* chunkBeg = p;
        const unsigned char* chunkEnd = p;
        unsigned code = 0;

        while (true) {
            const unsigned char* prev = p;
            code = utf8_step(&p);
            if (code == 0) {
                chunkEnd = prev;
                p = prev;
                break;
            }
            if (code == 0xacu) {
                chunkEnd = prev;
                break;
            }
            if (code == 0x20u) {
                if (hasChars) { chunkEnd = prev; break; }
                ws += 1;
                chunkBeg = p;
                continue;
            }
            if (code == 0x0au) {
                if (hasChars) { chunkEnd = prev; break; }
                ws += 0x100;
                chunkBeg = p;
                continue;
            }
            const BLFont* cf = get_char_font(bank, curFont, code);
            if (cf != chunkFont) {
                if (chunkFont != 0) {
                    // Font changed mid-word: split before this character
                    chunkEnd = prev;
                    p = prev;
                    code = 0; // not space/newline/0xac
                    break;
                }
                chunkFont = cf;
            }
            hasChars = true;
            chunkEnd = p;
        }

        if (hasChars) {
            const BLFont* f = chunkFont ? chunkFont : curFont;
            if (f) {
                int mn[2], mx[2];
                BLFont_GetTextExtents(f, chunkBeg, chunkEnd, 0, 0, mn, mx);
                const unsigned char* subBeg = chunkBeg;
                int subWs = ws;
                if (maxW < (unsigned)(mx[0] - mn[0])) {
                    const unsigned char* split = subBeg;
                    while (maxW < (unsigned)(mx[0] - mn[0])) {
                        while (split < chunkEnd) {
                            const unsigned char* nxt = split;
                            utf8_step(&nxt);
                            int tmn[2], tmx[2];
                            BLFont_GetTextExtents(f, subBeg, nxt, 0, 0, tmn, tmx);
                            if ((unsigned)(tmx[0] - tmn[0]) <= maxW) {
                                split = nxt;
                            } else {
                                break;
                            }
                        }
                        if (split == subBeg) {
                            // Even 0-width / 1-glyph exceeds maxW: mirror original empty-chunk exit safely
                            // Note: when maxW == 0, original loops or emits 0-width; break to avoid infinite loop.
                            break;
                        }
                        BLFont_GetTextExtents(f, subBeg, split, 0, 0, mn, mx);
                        if (nChunks < maxChunks) {
                            BLTextChunk& c = chunks[nChunks++];
                            c.font = f; c.r = cr; c.g = cg; c.b = cb; c.a = ca;
                            c.ws = subWs; c.minX = mn[0]; c.minY = mn[1]; c.maxX = mx[0]; c.maxY = mx[1];
                            c.posX = 0; c.posY = 0; c.beg = subBeg; c.end = split; c.lineIdx = 0;
                        }
                        subWs = 0;
                        subBeg = split;
                        BLFont_GetTextExtents(f, subBeg, chunkEnd, 0, 0, mn, mx);
                    }
                }
                if (subBeg < chunkEnd && nChunks < maxChunks) {
                    BLTextChunk& c = chunks[nChunks++];
                    c.font = f; c.r = cr; c.g = cg; c.b = cb; c.a = ca;
                    c.ws = subWs; c.minX = mn[0]; c.minY = mn[1]; c.maxX = mx[0]; c.maxY = mx[1];
                    c.posX = 0; c.posY = 0; c.beg = subBeg; c.end = chunkEnd; c.lineIdx = 0;
                }
            }
            if (code == 0x20u) {
                ws = 1;
            } else if (code == 0x0au) {
                ws = 0x100;
            } else {
                ws = 0;
                if (code == 0xacu) goto handle_escape;
            }
        } else if (code == 0xacu) {
        handle_escape:
            if (*p == 0) break;
            unsigned tag = utf8_step(&p);
            if (tag == 'C') {
                if (*p == 0) break;
                unsigned dig = utf8_step(&p);
                if (dig >= '0' && dig <= '9') {
                    int idx = (int)(dig - '0');
                    cr = lColors[idx][0]; cg = lColors[idx][1]; cb = lColors[idx][2]; ca = lColors[idx][3];
                }
            } else if (tag == 'F') {
                if (*p == 0) break;
                unsigned dig = utf8_step(&p);
                if (dig >= '0' && dig <= '9') {
                    const BLFont* nf = bank_get(bank, (int)(dig - '0'));
                    if (nf) curFont = nf;
                }
            }
        }
    }
    return nChunks;
}

// krm::gui::CText::Init (0x4b04a8) + _MoveChunks (0x4af18c) + CTextGen::Init (0x4874bc)
bool BLText_Layout(const BLFontBank* bank, int fontId, const unsigned char* text,
                   int boxW, int boxH, int align, int effect,
                   float r, float g, float b, float a,
                   BLTextChunk* chunks, int maxChunks, int* outNChunks,
                   int* outW, int* outH, int* outTexW, int* outTexH) {
    const BLFont* baseFont = bank_get(bank, fontId);
    if (!baseFont) return false;
    if (!text) text = (const unsigned char*)"";

    int pad = 0;
    if (effect == BLTXT_BIGSTROKE) pad = 3;
    else if (effect == BLTXT_STROKE || effect == BLTXT_SHADOW) pad = 2;

    int n = 0;
    if (boxW > 0) {
        n = get_chunks(bank, baseFont, text, (unsigned)boxW, r, g, b, a, chunks, maxChunks);
    }
    if (outNChunks) *outNChunks = n;

    int textW = 0, textH = 0;
    if (n > 0) {
        int lineStart = 0;
        int i = 0;
        int lineH = 0;
        int lineAsc = 0;
        int penX = 0;
        int yTop = 0;
        int lineIdx = 0;

        while (true) {
            bool flush = false;
            int nlMult = 1;
            if (i == n) {
                flush = true;
                nlMult = 1;
            } else {
                BLTextChunk& c = chunks[i];
                int cws = c.ws;
                if (penX >= 1 || i == 0) {
                    int spAdv = c.font->spaceAdv;
                    if (spAdv == 0) spAdv = baseFont->spaceAdv;
                    penX += (cws & 0xff) * spAdv;
                }
                if (cws > 0xff) {
                    flush = true;
                    nlMult = cws >> 8;
                } else if (boxW < ((c.maxX + 1) - c.minX) + penX) {
                    flush = true;
                    nlMult = 1;
                }
            }

            if (flush) {
                int lineW = 0;
                for (int k = lineStart; k < i; ++k) {
                    int right = chunks[k].posX + chunks[k].maxX + 2;
                    if (lineW < right) lineW = right;
                }
                int dx;
                if (align == BLTXT_RIGHT) {
                    dx = (boxW - pad) - lineW;
                } else if (align == BLTXT_CENTER) {
                    dx = ((boxW - 1) - lineW) >> 1;
                } else {
                    dx = pad;
                }
                if (dx < 0) dx = 0;
                for (int k = lineStart; k < i; ++k) {
                    chunks[k].posY = lineAsc + yTop + pad;
                    chunks[k].posX += dx;
                }
                lineStart = i;
                yTop += lineH * nlMult;
                if (lineStart < n) lineIdx++;
                if (i == n) break;
                lineH = 0;
                lineAsc = 0;
                penX = 0;
                // Now fall through to place chunks[i] on the new line (without re-adding leading spaces/newlines!)
            }

            BLTextChunk& c = chunks[i];
            int asc = -c.minY;
            if (asc < c.font->metAsc) asc = c.font->metAsc;
            int ch = c.maxY - c.minY;
            if (ch < c.font->metHeight) ch = c.font->metHeight;
            c.posX = penX;
            if (lineAsc < asc) lineAsc = asc;
            if (lineH < ch) lineH = ch;
            penX += (c.maxX + 1) - c.minX;
            c.lineIdx = lineIdx;
            ++i;
        }

        for (int k = 0; k < n; ++k) {
            int rx = chunks[k].maxX + chunks[k].posX + pad;
            if (textW < rx) textW = rx;
            int ry = chunks[k].maxY + chunks[k].posY + pad;
            if (textH < ry) textH = ry;
        }
    }

    // CTextGen::Init (0x4874bc): add 2*pad and clamp to boxW, boxH
    int finalW = textW + 2 * pad;
    if (finalW > boxW) finalW = boxW;
    int finalH = textH + 2 * pad;
    if (finalH > boxH) finalH = boxH;

    // CTextGen::CreateTextureData (0x487980): next pow2, min 32x16, max 1024x1024
    int tw = 32;
    while (tw < finalW && tw < 1024) tw <<= 1;
    if (tw > 1024) tw = 1024;
    int th = 16;
    while (th < finalH && th < 1024) th <<= 1;
    if (th > 1024) th = 1024;

    if (outW) *outW = finalW;
    if (outH) *outH = finalH;
    if (outTexW) *outTexW = tw;
    if (outTexH) *outTexH = th;
    return true;
}

// krm::gui::CTextGen::CreateTextureData (0x487980) -> CText::Render (0x4aef64) + BL4TxApply
bool BLText_Render(const BLFontBank* bank, int fontId, const unsigned char* text,
                   int boxW, int boxH, int align, int effect,
                   float r, float g, float b, float a, unsigned strokeCol,
                   BLTextChunk* chunkBuf, int maxChunks,
                   unsigned* rgbaBuf, int bufCapPixels,
                   int* outW, int* outH, int* outTexW, int* outTexH) {
    int nChunks = 0, fw = 0, fh = 0, tw = 0, th = 0;
    if (!BLText_Layout(bank, fontId, text, boxW, boxH, align, effect, r, g, b, a,
                       chunkBuf, maxChunks, &nChunks, &fw, &fh, &tw, &th))
        return false;
    if (outW) *outW = fw;
    if (outH) *outH = fh;
    if (outTexW) *outTexW = tw;
    if (outTexH) *outTexH = th;
    if (!rgbaBuf || tw * th > bufCapPixels) return false;

    const int npix = tw * th;
    for (int i = 0; i < npix; ++i) rgbaBuf[i] = 0u;

    // CText::Render (0x4aef64)
    for (int i = 0; i < nChunks; ++i) {
        const BLTextChunk& c = chunkBuf[i];
        int px = c.posX, py = c.posY;
        // CText::Render passes dst = buf + (py * stride + px), clip = (-px, -py) .. (fw-1-px, fh-1-py).
        // Note: BLFont_RenderText clips relative to dst, so px/py can even be outside [0..tw) as long as
        // clipping keeps writes inside [0..fw) x [0..fh). Pass pointer arithmetic safely via signed offset.
        BLFont_RenderText(c.font, c.beg, c.end,
                          rgbaBuf + py * tw + px, (unsigned)tw,
                          -px, -py, fw - 1 - px, fh - 1 - py,
                          c.r, c.g, c.b);
    }

    if (effect != BLTXT_NONE) {
        BL4TxApply(rgbaBuf, tw, th, tw, effect, strokeCol);
    }
    return true;
}
