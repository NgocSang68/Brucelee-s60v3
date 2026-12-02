// Doc .blang bang C++ va so voi file chuan hoa (khoa<TAB>gia tri ma hoa hex) do Python xuat.
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../engine/bl4lang.h"
int main(int, char** argv) {
    FILE* f = fopen(argv[1], "rb"); if (!f) return 2; fseek(f, 0, SEEK_END); long sz = ftell(f); fseek(f, 0, SEEK_SET);
    unsigned char* d = (unsigned char*)malloc(sz); if (fread(d, 1, sz, f) != (size_t)sz) return 2; fclose(f);
    BLLang l; if (!BLLang_Open(&l, d, (unsigned)sz)) { puts("open fail"); return 1; }
    FILE* g = fopen(argv[2], "rb"); static char line[1 << 16]; int n = 0, bad = 0;
    while (fgets(line, sizeof line, g)) {
        char* t = strchr(line, '\t'); if (!t) continue; *t = 0; char* h = t + 1; h[strcspn(h, "\n")] = 0;
        static char v[1 << 15]; unsigned k = 0;                       // gia tri duoc ma hoa hex (co the chua xuong dong)
        for (; h[2 * k] && h[2 * k + 1]; k++) { unsigned x; sscanf(h + 2 * k, "%2x", &x); v[k] = (char)x; }
        v[k] = 0;
        const char* r = BLLang_Get(&l, line); n++;
        if (!r || strcmp(r, v) != 0) { printf("DIFF %s\n", line); bad++; }
    }
    printf("main_menu='%s' play='%s' quit='%s'\n", BLLang_Get(&l, "main_menu"), BLLang_Get(&l, "play"), BLLang_Get(&l, "quit"));
    printf("keys=%d mismatched=%d missing('zzz')=%d\n", n, bad, BLLang_Get(&l, "zzz") == 0);
    return bad ? 1 : 0;
}
