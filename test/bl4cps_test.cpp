// bl4cps_test.cpp - Visual verification of Shen Lo belt, Chief V2 ponytail, and Master beard/ponytail physics.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bl4.h"
#include "bl4cps.h"

static u8* load_file(const char* path, int* outLen) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
    u8* b = (u8*)malloc(n + 16);
    if (!b) { fclose(f); return 0; }
    fread(b, 1, n, f); fclose(f);
    *outLen = (int)n;
    return b;
}

static int find_clip(const BL4AnimPack* ap, const char* name) {
    for (int i = 0; i < ap->nClips; ++i) {
        BL4Clip c;
        if (BL4_AnimGet(ap, i, &c) == 0 && strcmp(c.name, name) == 0) return i;
    }
    for (int i = 0; i < ap->nClips; ++i) {
        BL4Clip c;
        if (BL4_AnimGet(ap, i, &c) == 0 && strstr(c.name, name)) return i;
    }
    return 0;
}

static void render_pose(const char* outPpm, const BL4Scene* scn, const BL4Model* mdl,
                        const BL4AnimPack* ap, const char* clipName, int nSimFrames,
                        s32 posX, s32 posY, int yaw, s32 eyeX, s32 eyeY, s32 eyeZ, s32 tgtZ) {
    static u32 fb[320*240];
    static u16 zb[320*240];
    BL4Ctx ctx; memset(&ctx, 0, sizeof(ctx));
    ctx.fb = fb; ctx.zb = zb; ctx.w = 320; ctx.h = 240; ctx.bilinear = 1;
    // Temple Yard A lighting
    ctx.light.dir[0] = -28000; ctx.light.dir[1] = -36000; ctx.light.dir[2] = -47000;
    ctx.light.col[0] = 65536;  ctx.light.col[1] = 63000;  ctx.light.col[2] = 58000;
    ctx.light.amb[0] = 28000;  ctx.light.amb[1] = 26000;  ctx.light.amb[2] = 24000;

    int ci = find_clip(ap, clipName);
    BL4Clip cl; BL4_AnimGet(ap, ci, &cl);
    BL4Bind bd; BL4_AnimBind(mdl, &cl, &bd);
    BL4CPSRig rig; BL4_CPS_Init(&rig, mdl);
    BL4Pose pose;
    s32 place[12];
    for (int f = 0; f < nSimFrames; ++f) {
        s32 x = posX + (f * 2 * 65536); // simulate slight lateral motion so hair/belt trail naturally
        BL4_MatYaw(place, yaw, x, posY, 0);
        int fr = (f < cl.nFrames) ? f : (cl.nFrames - 1);
        BL4_PoseFromClip(mdl, &cl, &bd, fr << 16, 0, &pose);
        BL4_CPS_Step(&rig, mdl, &pose, place, 33, 0.0f);
    }

    s32 fx = posX + ((nSimFrames - 1) * 2 * 65536);
    BL4_MatYaw(place, yaw, fx, posY, 0);
    s32 eye[3] = { fx + eyeX, posY + eyeY, eyeZ };
    s32 tgt[3] = { fx, posY, tgtZ };
    BL4_CamLookAt(&ctx.cam, eye, tgt, 231);
    BL4_Clear(&ctx, 0xFF203048u);
    BL4_DrawScene(&ctx, scn);
    BL4_ShadowBegin(&ctx);
    BL4_DrawShadow(&ctx, mdl, &pose, place, 0);
    BL4_DrawModel(&ctx, mdl, &pose, place);

    FILE* fp = fopen(outPpm, "wb");
    fprintf(fp, "P6\n320 240\n255\n");
    for (int i = 0; i < 320*240; ++i) {
        u8 rgb[3] = { (u8)((fb[i]>>16)&255), (u8)((fb[i]>>8)&255), (u8)(fb[i]&255) };
        fwrite(rgb, 1, 3, fp);
    }
    fclose(fp);
    printf("Rendered %s (clip=%s, chains=%d, geoms=%d)\n", outPpm, cl.name, rig.nChains, rig.nGeoms);
}

int main() {
    int sl, al, ml;
    u8* sd = load_file("data/templeyarda.bls", &sl);
    u8* ad = load_file("data/anims.bla", &al);
    BL4Scene scn; BL4_LoadScene(&scn, sd, sl);
    BL4AnimPack ap; BL4_AnimLoad(&ap, ad, al);

    // 1-2. Shen Lo: lying face-up KO (Screenshot 1) + lunging punch (Screenshot 2)
    {
        u8* md = load_file("data/shenlo.blm2", &ml);
        BL4Model m; if (BL4_Load(&m, md, ml) != 0) { printf("FAIL load shenlo\n"); return 1; }
        render_pose("build/cps_shenlo_ko.ppm", &scn, &m, &ap, "all_idle_face_up", 30, 0, 0, 256, 0, -220<<16, 95<<16, 20<<16);
        render_pose("build/cps_shenlo_lunge.ppm", &scn, &m, &ap, "all_block_high", 24, 0, 0, 768, 0, -210<<16, 105<<16, 90<<16);
        free(md);
    }
    // 3-4. Chief V2: attacking + close-up portrait (Screenshot 3-5)
    {
        u8* md = load_file("data/chief2.blm2", &ml);
        BL4Model m; if (BL4_Load(&m, md, ml) != 0) { printf("FAIL load chief2\n"); return 1; }
        render_pose("build/cps_chief2_atk.ppm", &scn, &m, &ap, "all_block_high", 24, 0, 0, 640, 0, -210<<16, 115<<16, 100<<16);
        render_pose("build/cps_chief2_close.ppm", &scn, &m, &ap, "all_block_high", 25, 0, 0, 900, 30<<16, -125<<16, 145<<16, 138<<16);
        free(md);
    }
    // 5-6. Master: close-up portrait + lying KO (4 chains: ponytail + beard + 2 mustaches)
    {
        u8* md = load_file("data/master.blm2", &ml);
        BL4Model m; if (BL4_Load(&m, md, ml) != 0) { printf("FAIL load master\n"); return 1; }
        render_pose("build/cps_master_idle.ppm", &scn, &m, &ap, "all_block_high", 25, 0, 0, 128, 30<<16, -140<<16, 130<<16, 115<<16);
        render_pose("build/cps_master_ko.ppm", &scn, &m, &ap, "all_idle_face_up", 30, 0, 0, 256, 0, -220<<16, 95<<16, 20<<16);
        free(md);
    }
    free(sd); free(ad);
    return 0;
}
