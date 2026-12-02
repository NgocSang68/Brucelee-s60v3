/* bl4gtxfx.h - text effect pixel filters of the ORIGINAL game (krm::gui::CTextGen::CreateTextureData, libdefault.so 0x487980): stroke / strong /
 * bigstroke / shadow. Integer only, C++98, no allocation (4-line ring buffer like the original). Verified bit-exact against the original ARM code
 * (tools/text_oracle.py emulates it; tools/test_text_effects.py; test/bl4gtxfx_test.cpp checks this port against the Python reference).
 * Pixels are 0xAARRGGBB. The filters run over the whole (power-of-two) text texture, w <= 1024. effect: 0 none, 1 stroke, 2 strong, 3 bigstroke, 4 shadow.
 * rgb = CTextGen colour (0x00RRGGBB) used by stroke (1) and shadow (4); bigstroke always uses black (as the original does). */
#ifndef BL4GTXFX_H
#define BL4GTXFX_H
void BL4TxApply(unsigned* px, int w, int h, int stridePixels, int effect, unsigned rgb);
#endif
