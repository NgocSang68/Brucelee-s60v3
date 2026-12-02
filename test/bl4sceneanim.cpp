/* scenery animation matrix test: (1) synthetic 3-frame clip, (2) dump D(f) of every animated object of a .bls for tools/bls_anim_check.py */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "bl4.h"
static u8* slurp(const char* f, int* n) { FILE* fp = fopen(f, "rb"); if (!fp) return 0; fseek(fp, 0, SEEK_END); *n = (int)ftell(fp); fseek(fp, 0, SEEK_SET); u8* b = (u8*)malloc(*n + 4); if (fread(b, 1, *n, fp) != (size_t)*n) return 0; fclose(fp); return b; }
int main(int argc, char** argv) {
    int bad = 0;
    { /* identity -> 90 deg about Z + t(100cm,0,0) -> identity */
        static s32 rec[3][5]; memset(rec, 0, sizeof rec);
        s16* q = (s16*)rec[0]; q[3] = 16384;                       /* f0: identity */
        q = (s16*)rec[1]; q[2] = 11585; q[3] = 11585; rec[1][2] = 100 << 16;   /* f1: sin45,cos45 about Z, t=100 */
        q = (s16*)rec[2]; q[3] = 16384;
        BL4SObj o; memset(&o, 0, sizeof o); o.an = (const u8*)rec; o.nAn = 3; o.nBn = 1;
        s32 D[12];
        BL4_SceneObjMat(&o, 256, D);   /* frame 1 exactly */
        double c = D[0] / 65536.0, s = D[4] / 65536.0; double ang = atan2(s, c) * 180 / M_PI;
        printf("f1: angle %.3f deg (want 90) t=%.2f (want 100)\n", ang, D[3] / 65536.0); if (fabs(ang - 90) > 0.05 || fabs(D[3] / 65536.0 - 100) > 0.01) ++bad;
        BL4_SceneObjMat(&o, 128, D);    /* frame 0.5 */
        ang = atan2(D[4] / 65536.0, D[0] / 65536.0) * 180 / M_PI; printf("f0.5: angle %.3f deg (want ~45) t=%.2f (want 50)\n", ang, D[3] / 65536.0); if (fabs(ang - 45) > 0.6 || fabs(D[3] / 65536.0 - 50) > 0.01) ++bad;
        BL4_SceneObjMat(&o, 3 * 256 + 256, D);   /* wraps: frame 4 == frame 1 */
        ang = atan2(D[4] / 65536.0, D[0] / 65536.0) * 180 / M_PI; printf("f4 (loop): angle %.3f deg (want 90)\n", ang); if (fabs(ang - 90) > 0.05) ++bad;
        BL4_SceneObjMat(&o, 2 * 256 + 128, D);    /* between last and first (loop wrap) */
        printf("f2.5 (wrap last->first): t=%.2f (want 0)\n", D[3] / 65536.0); if (fabs(D[3] / 65536.0) > 0.01) ++bad;
    }
    if (argc > 1) {   /* dump: obj index, frame, 12 values (16.16) for integer frames */
        int n; u8* d = slurp(argv[1], &n); static BL4Scene S; if (!d || BL4_LoadScene(&S, d, n)) { printf("load fail\n"); return 1; }
        int na = 0; int step = argc > 2 ? atoi(argv[2]) : 1;
        for (int i = 0; i < S.nObjs; ++i) if (S.obj[i].an) { ++na; const BL4SObj* o = &S.obj[i];
            if (o->col) for (int f = 0; f < o->nAn; f += step) printf("C %d %d %d %d %d %d\n", i, f, o->col[f*4], o->col[f*4+1], o->col[f*4+2], o->col[f*4+3]);
            if (o->du) for (int f = 0; f < o->nAn; f += step) printf("U %d %d %d\n", i, f, o->du[f]);
            if (!o->sk) { for (int f = 0; f < o->nAn; f += step) { s32 D[12]; BL4_SceneObjMat(o, f << 8, D); printf("D %d %d", i, f); for (int k = 0; k < 12; ++k) printf(" %d", D[k]); printf("\n"); } }
            else for (int f = 0; f < o->nAn; f += step) { s32 K[BL4_MAXSBONES * 12]; for (int b = 0; b < o->nBn; ++b) BL4_SceneBoneMat(o, f << 8, b, K + b * 12);
                for (int v = 0; v < o->nv; ++v) { s32 P[3]; BL4_SceneSkinPos(o, K, v, P); printf("S %d %d %d %d %d %d\n", i, f, v, P[0], P[1], P[2]); } } }
        printf("animated objects %d of %d\n", na, S.nObjs);
    }
    printf(bad ? "FAIL\n" : "ANIM OK\n"); return bad;
}
