// So engine/bl4font.cpp voi HAM GOC (chay trong unicorn): GetTextExtents va RenderTextRGBA32. Ca thu do tools/emu_font_cases.py.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../engine/bl4font.h"
static unsigned CRC(const unsigned char* p, unsigned n) {
    static unsigned t[256]; if (!t[1]) for (unsigned i = 0; i < 256; i++) { unsigned c = i; for (int k = 0; k < 8; k++) c = (c & 1) ? 0xedb88320u ^ (c >> 1) : c >> 1; t[i] = c; }
    unsigned c = 0xffffffffu; for (unsigned i = 0; i < n; i++) c = t[(c ^ p[i]) & 255] ^ (c >> 8); return c ^ 0xffffffffu;
}
static unsigned char* Load(const char* path, unsigned* sz) {
    FILE* f = fopen(path, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); *sz = (unsigned)ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(*sz + 8); if (fread(d, 1, *sz, f) != *sz) return 0; fclose(f); return d;
}
static float F(const char* hex) { unsigned char b[4]; for (int i = 0; i < 4; i++) { unsigned x; sscanf(hex + 2 * i, "%2x", &x); b[i] = (unsigned char)x; } float f; memcpy(&f, b, 4); return f; }
static unsigned Hex(const char* h, unsigned char* out) { if (h[0] == '-') return 0; unsigned n = 0; for (; h[2 * n]; n++) { unsigned x; sscanf(h + 2 * n, "%2x", &x); out[n] = (unsigned char)x; } return n; }
int main(int argc, char** argv) {
    // argv[1] = thu muc chua *.bfont, argv[2] = file ca thu
    FILE* g = fopen(argv[2], "r"); if (!g) return 2; static char line[1 << 14]; BLFont font; static unsigned entries[70000]; unsigned char* fd = 0;
    int nE = 0, nR = 0, bad = 0;
    while (fgets(line, sizeof line, g)) {
        if (!strncmp(line, "FONT ", 5)) {
            char name[128], path[512]; sscanf(line + 5, "%127s", name); sprintf(path, "%s/%s.bfont", argv[1], name);
            unsigned sz; fd = Load(path, &sz); if (!fd || !BLFont_Open(&font, fd, sz, entries)) { printf("khong mo duoc %s\n", path); return 2; }
            continue;
        }
        static unsigned char txt[256]; char hx[600]; int endi, x, y;
        if (line[0] == 'E') {
            int a, b, c, d; sscanf(line, "E %599s %d %d %d %d %d %d %d", hx, &endi, &x, &y, &a, &b, &c, &d);
            unsigned n = Hex(hx, txt); memset(txt + n, 0, 8);
            int mn[2], mx[2]; BLFont_GetTextExtents(&font, txt, endi < 0 ? 0 : txt + endi, x, y, mn, mx); nE++;
            if (mn[0] != a || mn[1] != b || mx[0] != c || mx[1] != d) { bad++; if (bad < 10) printf("E DIFF %s end=%d: got %d %d %d %d want %d %d %d %d\\n", hx, endi, mn[0], mn[1], mx[0], mx[1], a, b, c, d); }
        } else if (line[0] == 'R') {
            int W, H, ox, oy; char r[16], gg[16], bb[16]; unsigned crc;
            sscanf(line, "R %599s %d %d %d %d %d %15s %15s %15s %u", hx, &endi, &W, &H, &ox, &oy, r, gg, bb, &crc);
            unsigned n = Hex(hx, txt); memset(txt + n, 0, 8);
            unsigned* buf = (unsigned*)calloc(W * H + 16, 4);
            BLFont_RenderText(&font, txt, endi < 0 ? 0 : txt + endi, buf + (oy * W + ox), W, -ox, -oy, (W - 1) - ox, (H - 1) - oy, F(r), F(gg), F(bb));
            nR++;
            if (CRC((unsigned char*)buf, W * H * 4) != crc) { bad++; if (bad < 10) printf("R DIFF %s end=%d %dx%d at %d,%d\\n", hx, endi, W, H, ox, oy); }
            free(buf);
        }
    }
    printf("extents=%d render=%d mismatched=%d\n", nE, nR, bad); return bad ? 1 : 0;
}
