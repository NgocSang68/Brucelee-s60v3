// Test: so ket qua C++ (engine/bl4gui.cpp) voi ban Python (tools/gui_layout.py) tung bit float32.
#include <stdio.h>
#include <string.h>
#include "../engine/bl4gui.h"
static float F(unsigned u) { float f; memcpy(&f, &u, 4); return f; }
static unsigned U(float f) { unsigned u; memcpy(&u, &f, 4); return u; }
int main(int argc, char** argv) {
    FILE* fp = fopen(argv[1], "r"); if (!fp) return 2;
    char line[256], name[128]; int w = 0, h = 0, cases = 0, bad = 0;
    static BLGuiLayout L;
    int ncase = 0;
    while (fgets(line, sizeof line, fp)) {
        if (sscanf(line, "CASE %127s %d %d", name, &w, &h) != 3) continue;
        BLGui_Init(&L, 480, 320);
        int n, na; fgets(line, sizeof line, fp); sscanf(line, "N %d %d", &n, &na);
        L.nCtl = n; L.noAuto = na != 0;
        for (int i = 0; i < n; i++) {
            unsigned a, b, c, d; int hs, vs;
            fgets(line, sizeof line, fp); sscanf(line, "C %u %u %u %u %d %d", &a, &b, &c, &d, &hs, &vs);
            L.ctl[i].pos[0] = F(a); L.ctl[i].pos[1] = F(b); L.ctl[i].size[0] = F(c); L.ctl[i].size[1] = F(d);
            L.ctl[i].hs = hs; L.ctl[i].vs = vs;
        }
        for (int ax = 0; ax < 2; ax++) {
            int nd; fgets(line, sizeof line, fp); sscanf(line + 1, "%d", &nd);
            L.ax[ax].nDef = nd;
            for (int i = 0; i < nd; i++) { fgets(line, sizeof line, fp); sscanf(line, "D %d %d %d", &L.ax[ax].defs[i].type, &L.ax[ax].defs[i].L, &L.ax[ax].defs[i].R); }
        }
        BLGui_Build(&L);
        BLGui_Resize(&L, w, h);
        bool ok = true;
        for (int i = 0; i < n; i++) {
            unsigned a, b, c, d; fgets(line, sizeof line, fp); sscanf(line, "R %u %u %u %u", &a, &b, &c, &d);
            if (U(L.ctl[i].pos[0]) != a || U(L.ctl[i].pos[1]) != b || U(L.ctl[i].size[0]) != c || U(L.ctl[i].size[1]) != d) {
                if (ok) printf("MISMATCH %s %dx%d ctl %d: C++ %g %g %g %g  PY %g %g %g %g\n", name, w, h, i,
                    L.ctl[i].pos[0], L.ctl[i].pos[1], L.ctl[i].size[0], L.ctl[i].size[1], F(a), F(b), F(c), F(d));
                ok = false;
            }
        }
        cases++; if (!ok) bad++;
    }
    printf("cases=%d mismatched=%d\n", cases, bad);
    return bad ? 1 : 0;
}
