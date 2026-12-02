// So cay du lieu doc bang C++ (engine/bl4guires.cpp) voi cay chuan hoa tu Python (tools/gui_export.py): giong tung ky tu.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../engine/bl4guires.h"
static char* out; static unsigned on;
static void Put(const char* s) { unsigned l = strlen(s); memcpy(out + on, s, l); on += l; }
static void Dump(const BLGuiRes* r, const BLGNode& n) {
    char b[64]; int t = BLGuiRes_Type(n);
    if (t == BLGN_STR) { Put("\""); Put(BLGuiRes_AsStr(r, n)); Put("\""); }
    else if (t == BLGN_INT) { unsigned u = n.p[1] | (n.p[2] << 8) | (n.p[3] << 16) | ((unsigned)n.p[4] << 24); sprintf(b, "i%d", (int)u); Put(b); }
    else if (t == BLGN_FLOAT) { sprintf(b, "f%.9g", (double)BLGuiRes_AsReal(n)); Put(b); }
    else if (t == BLGN_DICT) { Put("{"); int c = BLGuiRes_Count(n); for (int i = 0; i < c; i++) { const char* k; BLGNode v = BLGuiRes_DictAt(r, n, i, &k); if (i) Put(","); Put(k); Put(":"); Dump(r, v); } Put("}"); }
    else if (t == BLGN_LIST || t == BLGN_TUPLE) { Put(t == BLGN_LIST ? "[" : "("); int c = BLGuiRes_Count(n); for (int i = 0; i < c; i++) { if (i) Put(","); Dump(r, BLGuiRes_At(n, i)); } Put(t == BLGN_LIST ? "]" : ")"); }
}
int main(int, char** argv) {
    FILE* f = fopen(argv[1], "rb"); if (!f) return 2; fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(sz); if (fread(d, 1, sz, f) != (size_t)sz) return 2; fclose(f);
    BLGuiRes r; if (!BLGuiRes_Open(&r, d, (unsigned)sz)) { printf("open fail\n"); return 1; }
    out = (char*)malloc(8 << 20);
    FILE* g = fopen(argv[2], "r"); char line[1 << 16]; int n = 0, bad = 0;
    while (fgets(line, sizeof line, g)) {
        char* sp = strchr(line, ' '); if (!sp) continue; *sp = 0; char* want = sp + 1; want[strcspn(want, "\n")] = 0;
        BLGNode root; if (!BLGuiRes_Find(&r, line, &root)) { printf("MISSING %s\n", line); bad++; continue; }
        on = 0; Dump(&r, root); out[on] = 0; n++;
        if (strcmp(out, want) != 0) { printf("DIFF %s\n", line); bad++; }
    }
    BLGNode root, lay, c0; BLGuiRes_Find(&r, "mainmenu", &root); lay = BLGuiRes_Get(&r, root, "layout"); c0 = BLGuiRes_At(lay, 0);
    printf("mainmenu: %d widgets, first = %s, x = %g\n", BLGuiRes_Count(lay), BLGuiRes_AsStr(&r, BLGuiRes_Get(&r, c0, "name")), BLGuiRes_AsReal(BLGuiRes_Get(&r, c0, "x")));
    printf("files=%d mismatched=%d\n", n, bad); return bad ? 1 : 0;
}
