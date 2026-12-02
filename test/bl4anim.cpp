/* bl4anim.cpp - PC test of BL4_PoseFromClip.  usage: bl4anim model.blm2 anims.bla clipName frame16 out.ppm [dumpW.bin]
   frame16 = frame number * 65536 (16.16).  Renders the pose like bl4view (same camera) and optionally dumps the 3x4 bone matrices (s32 16.16). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/bl4.h"
static u32 fb[BL4_SW*BL4_SH]; static u16 zb[BL4_SW*BL4_SH];
static u8* load(const char* p, int* n) { FILE* f=fopen(p,"rb"); if(!f){printf("cannot open %s\n",p);exit(1);} fseek(f,0,SEEK_END); *n=ftell(f); fseek(f,0,SEEK_SET); u8* d=(u8*)malloc(*n+16); if(fread(d,1,*n,f)!=(size_t)*n) exit(2); fclose(f); return d; }
int main(int argc, char** argv) {
    int n; u8* dm = load(argv[1], &n); static BL4Model m; if (BL4_Load(&m, dm, n)) { printf("model load fail\n"); return 1; }
    u8* da = load(argv[2], &n); static BL4AnimPack ap; if (BL4_AnimLoad(&ap, da, n)) { printf("anim load fail\n"); return 1; }
    int ci = -1; BL4Clip c; for (int i = 0; i < ap.nClips; ++i) { BL4_AnimGet(&ap, i, &c); if (!strcmp(c.name, argv[3])) { ci = i; break; } }
    if (ci < 0) { printf("clip %s not found\n", argv[3]); return 1; }
    static BL4Bind bd; BL4_AnimBind(&m, &c, &bd);
    static BL4Pose pose; BL4_PoseBind(&m, &pose);
    if (m.nSkel == 0) { printf("model has no skeleton section\n"); return 1; }
    BL4_PoseFromClip(&m, &c, &bd, atoi(argv[4]), 1, &pose);
    if (argc > 6) { FILE* f = fopen(argv[6], "wb"); fwrite(pose.W, 4, 12 * m.nBones, f); fclose(f); }
    static BL4Ctx C; memset(&C,0,sizeof(C)); C.fb=fb; C.zb=zb; C.w=BL4_SW; C.h=BL4_SH; C.lodBias=0; C.bilinear=0;
    s32 eye[3]={0,-320*65536,95*65536}, tgt[3]={0,0,90*65536}; if (getenv("BL4_CAM")) { double v[6]; if (sscanf(getenv("BL4_CAM"),"%lf,%lf,%lf,%lf,%lf,%lf",v,v+1,v+2,v+3,v+4,v+5)==6) for(int i=0;i<3;++i){eye[i]=(s32)(v[i]*65536.0); tgt[i]=(s32)(v[3+i]*65536.0);} } BL4_CamLookAt(&C.cam, eye, tgt, 383);
    s32 dir[3]={-2*65536,65536,-65536/4}; for(int i=0;i<3;++i){C.light.dir[i]=dir[i]; C.light.col[i]=(s32)(0.65*65536);}
    C.light.amb[0]=(s32)(0.35*65536); C.light.amb[1]=(s32)(0.30*65536); C.light.amb[2]=(s32)(0.25*65536);
    BL4_Clear(&C, (89u<<16)|(94u<<8)|107u); s32 place[12]; BL4_MatYaw(place, 0, 0,0,0); BL4_DrawModel(&C, &m, &pose, place);
    FILE* o=fopen(argv[5],"wb"); fprintf(o,"P6\n320 240\n255\n"); for(int i=0;i<BL4_SW*BL4_SH;++i){u32 v=fb[i]; fputc((v>>16)&255,o); fputc((v>>8)&255,o); fputc(v&255,o);} fclose(o);
    printf("clip %s frames %d fps %d | skel %d extra %d | tris %d pixels %d\n", c.name, c.nFrames, c.fps, m.nSkel, m.nExtra, C.st.trisDrawn, C.st.pixels); return 0;
}
