/* bl4view.cpp - PC test: render bind pose of a BLM2 character -> PPM.  usage: bl4view model.blm2 out.ppm [lodBias] [bilinear] [ss 1|2] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/bl4.h"
static u32 fb[640*480], out32[BL4_SW*BL4_SH]; static u16 zb[640*480];
static u8* load(const char* p, int* n) { FILE* f=fopen(p,"rb"); if(!f) return 0; fseek(f,0,SEEK_END); *n=ftell(f); fseek(f,0,SEEK_SET);
    u8* d=(u8*)malloc(*n+16); fread(d,1,*n,f); fclose(f); return d; }
int main(int argc, char** argv) {
    int n; u8* d = load(argv[1], &n); static BL4Model m; if (BL4_Load(&m, d, n)) { printf("load fail\n"); return 1; }
    static BL4Pose pose; BL4_PoseBind(&m, &pose);
    static BL4Ctx C; memset(&C,0,sizeof(C)); C.fb=fb; C.zb=zb; C.lodBias = argc>3?atoi(argv[3]):0; C.bilinear = argc>4?atoi(argv[4]):0; int ss = argc>5?atoi(argv[5]):1; C.w=BL4_SW*ss; C.h=BL4_SH*ss;
    s32 eye[3]={0,-320*65536,95*65536}, tgt[3]={0,0,90*65536}; BL4_CamLookAt(&C.cam, eye, tgt, 383*ss); C.cam.cx=(BL4_SW*ss/2)<<16; C.cam.cy=(BL4_SH*ss/2)<<16;
    s32 dir[3]={-2*65536,65536,-65536/4}; for(int i=0;i<3;++i){C.light.dir[i]=dir[i]; C.light.col[i]=(s32)(0.65*65536);}
    C.light.amb[0]=(s32)(0.35*65536); C.light.amb[1]=(s32)(0.30*65536); C.light.amb[2]=(s32)(0.25*65536);
    BL4_Clear(&C, (89u<<16)|(94u<<8)|107u);
    s32 place[12]; BL4_MatYaw(place, 0, 0,0,0);
    BL4_DrawModel(&C, &m, &pose, place); BL4_Resolve(&C, out32, ss);
    FILE* o=fopen(argv[2],"wb"); fprintf(o,"P6\n320 240\n255\n");
    for(int i=0;i<BL4_SW*BL4_SH;++i){u32 v=out32[i]; fputc((v>>16)&255,o); fputc((v>>8)&255,o); fputc(v&255,o);} fclose(o);
    printf("tris %d drawn %d pixels %d spans %d\n", C.st.tris, C.st.trisDrawn, C.st.pixels, C.st.spans); return 0;
}
