/* bl4gtxfx_test.cpp <vectors.txt>: engine/bl4gtxfx.cpp against the verified Python reference (itself bit-exact with the original ARM code). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4gtxfx.h"
static char line[1 << 20];
int main(int argc, char** argv) {
    FILE* f = fopen(argv[1], "r"); if (!f) { printf("no vectors\n"); return 2; }
    int n = 0, bad = 0;
    while (fgets(line, sizeof line, f)) {
        int w, h, eff; unsigned col; if (sscanf(line, "CASE %d %d %d %x", &w, &h, &eff, &col) != 4) continue;
        unsigned* in = (unsigned*)malloc(w * h * 4); unsigned* ex = (unsigned*)malloc(w * h * 4);
        fgets(line, sizeof line, f); char* p = line; for (int i = 0; i < w * h; i++) in[i] = (unsigned)strtoul(p, &p, 16);
        fgets(line, sizeof line, f); p = line; for (int i = 0; i < w * h; i++) ex[i] = (unsigned)strtoul(p, &p, 16);
        BL4TxApply(in, w, h, w, eff, col); int m = 0; for (int i = 0; i < w * h; i++) if (in[i] != ex[i]) m++;
        n++; if (m) { bad++; printf("MISMATCH %dx%d effect %d: %d px\n", w, h, eff, m); }
        free(in); free(ex);
    }
    printf("%d cases, %d mismatches\n", n, bad); return bad ? 1 : 0;
}
