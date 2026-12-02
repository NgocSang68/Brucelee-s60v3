/* PC test: text animations (lengths, interpolation, sounds) and a contact sheet build/gtext_sheet.ppm of READY / FIGHT / YOU WIN over time */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4gtext.h"
int main()
{
    FILE* fp = fopen("data/gtext.bin", "rb"); fseek(fp, 0, SEEK_END); int n = ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)aligned_alloc(16, (n + 31) & ~15); fread(b, 1, n, fp); fclose(fp);
    BGText T; if (BG_Load(&T, b, n)) { printf("load fail\n"); return 1; }
    const char* nm[11] = { "READY", "FIGHT", "YOU WIN", "YOU LOSE", "TIME IS UP", "DRAW", "PERFECT", "COUNTER", "COUNTER", "GREAT", "GREAT" }; int bad = 0;
    for (int a = 0; a < T.nAnim; ++a) { printf("%2d %-10s %5d ms  snd:", a, nm[a], BG_Length(&T, a)); for (int s = 0; s < T.anim[a].nSnd; ++s) printf(" id%d@%d", T.anim[a].snd[s].sid, T.anim[a].snd[s].timeMs); printf("\n"); }
    int img; s32 sz, x, y, al;
    if (!BG_Eval(&T, 0, 0, &img, &sz, &x, &y, &al) || sz != 0 || al != 0) { printf("FAIL ready t=0\n"); bad = 1; }
    BG_Eval(&T, 0, 450, &img, &sz, &x, &y, &al); printf("READY @450: size %.3f alpha %.3f (expect size 0.2+(1.5-0.2)*0.5=0.85)\n", sz / 65536.0, al / 65536.0); if (sz < 55000 || sz > 56500) bad = 1;
    if (BG_Eval(&T, 0, 2600, &img, &sz, &x, &y, &al)) { printf("FAIL ready should have ended\n"); bad = 1; }
    /* contact sheet: 3 animations x 8 times, 160x96 cells */
    const int CW = 160, CH = 96, NC = 8; int ids[3] = { 0, 1, 2 }; int W_ = CW * NC, H_ = CH * 3; u8* im = (u8*)calloc(W_ * H_, 3); for (int i = 0; i < W_ * H_; ++i) { im[3 * i] = 40; im[3 * i + 1] = 60; im[3 * i + 2] = 90; }
    for (int r = 0; r < 3; ++r) for (int c = 0; c < NC; ++c)
        { int len = BG_Length(&T, ids[r]) + (ids[r] == 1 ? 0 : 0); int el = len * c / (NC - 1) - (c == NC - 1 ? 1 : 0);
        if (!BG_Eval(&T, ids[r], el, &img, &sz, &x, &y, &al)) continue;
        if (sz <= 0) continue; const BGImg* g = &T.img[img]; float sc = 0.667f * sz / 65536.0f * 0.5f;                       /* sheet is half scale */
        float cx = c * CW + CW * (x / 65536.0f), cy = r * CH + CH * (y / 65536.0f);
        for (int py = 0; py < CH; ++py) for (int px = 0; px < CW; ++px)
            { int X = c * CW + px, Y = r * CH + py; float u = (X - cx) / sc + g->w / 2, v = (Y - cy) / sc + g->h / 2; if (u < 0 || v < 0 || u >= g->w || v >= g->h) continue;
              u32 p = g->argb[(int)v * g->w + (int)u]; float a = ((p >> 24) / 255.0f) * (al / 65536.0f);
              for (int k = 0; k < 3; ++k) { int s = (p >> (16 - 8 * k)) & 255; int o = 3 * (Y * W_ + X) + k; im[o] = (u8)(im[o] * (1 - a) + s * a); } }
        }
    fp = fopen("build/gtext_sheet.ppm", "wb"); fprintf(fp, "P6\n%d %d\n255\n", W_, H_); fwrite(im, 1, W_ * H_ * 3, fp); fclose(fp);
    return bad;
}
