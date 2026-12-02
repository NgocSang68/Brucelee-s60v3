/* bl4demo.cpp - PC test: arena + two characters.  usage: bl4demo scene.bls charA.blm2 charB.blm2 out.ppm [bilinear] [ss] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../engine/bl4.h"
static u32 fb[640*480], out32[BL4_SW*BL4_SH]; static u16 zb[640*480];
static u8* load(const char* p, int* n) { FILE* f=fopen(p,"rb"); if(!f){printf("cannot open %s\n",p);exit(1);} fseek(f,0,SEEK_END); *n=ftell(f); fseek(f,0,SEEK_SET); u8* d=(u8*)malloc(*n+16); if(fread(d,1,*n,f)!=(size_t)*n) exit(2); fclose(f); return d; }
static s32 F(double v) { return (s32)(v*65536.0); }   /* PC test only */
int main(int argc, char** argv) {
    int n; static BL4Scene sc; u8* d0=load(argv[1],&n); if (BL4_LoadScene(&sc, d0, n)) { printf("scene load fail\n"); return 1; } if (getenv("ANIMF")) sc.frame256 = (s32)(atof(getenv("ANIMF")) * 256.0);
    static BL4Model ma, mb; u8* d1=load(argv[2],&n); if (BL4_Load(&ma, d1, n)) { printf("model A load fail\n"); return 1; } u8* d2=load(argv[3],&n); if (BL4_Load(&mb, d2, n)) { printf("model B load fail\n"); return 1; }
    if (argc>7) { int k=atoi(argv[7]); if (k>=0) { sc.obj[0]=sc.obj[k]; sc.nObjs=1; } }
    static BL4Pose pa, pb; BL4_PoseBind(&ma,&pa); BL4_PoseBind(&mb,&pb);
    static BL4Ctx C; memset(&C,0,sizeof(C)); C.fb=fb; C.zb=zb; C.bilinear=argc>5?atoi(argv[5]):1; int ss=argc>6?atoi(argv[6]):1; C.lodBias=(ss==2)?16:0; C.w=BL4_SW*ss; C.h=BL4_SH*ss;
    s32 eye[3]={F(0),F(-330),F(105)}, tgt[3]={F(0),F(0),F(85)}; if (getenv("BL4_CAM")) { double v[6]; if (sscanf(getenv("BL4_CAM"),"%lf,%lf,%lf,%lf,%lf,%lf",v,v+1,v+2,v+3,v+4,v+5)==6) { for(int i=0;i<3;++i){eye[i]=F(v[i]); tgt[i]=F(v[3+i]);} } }   /* PC test: BL4_CAM=ex,ey,ez,tx,ty,tz (cm) */
    BL4_CamLookAt(&C.cam, eye, tgt, 383*ss); C.cam.cx=(BL4_SW*ss/2)<<16; C.cam.cy=(BL4_SH*ss/2)<<16;
    s32 dir[3]={F(-2),F(1),F(-0.25)}; for(int i=0;i<3;++i){C.light.dir[i]=dir[i]; C.light.col[i]=F(0.65);}
    /* Temple_Yard_A centre ambient (index 4 of ambient_light_colors) */
    C.light.amb[0]=F(AMB_R); C.light.amb[1]=F(AMB_G); C.light.amb[2]=F(AMB_B);
    if (getenv("BL4_NODRAW")) { printf("nodraw\n"); return 0; }
    BL4_Clear(&C, 0); BL4_DrawScene(&C, &sc); BL4Stats sceneSt=C.st; C.st.tris=C.st.trisDrawn=C.st.pixels=C.st.spans=0;
    s32 pl[12]; BL4_MatYaw(pl, 256, F(-90), 0, 0); BL4_DrawModel(&C,&ma,&pa,pl);
    BL4_MatYaw(pl, 768, F(90), F(10), 0); BL4_DrawModel(&C,&mb,&pb,pl);
    BL4_Resolve(&C, out32, ss);
    FILE* o=fopen(argv[4],"wb"); fprintf(o,"P6\n320 240\n255\n"); for(int i=0;i<BL4_SW*BL4_SH;++i){u32 v=out32[i]; fputc((v>>16)&255,o); fputc((v>>8)&255,o); fputc(v&255,o);} fclose(o);
    printf("SCENE tris %d drawn %d pixels %d spans %d | CHARS tris %d drawn %d pixels %d spans %d\n", sceneSt.tris, sceneSt.trisDrawn, sceneSt.pixels, sceneSt.spans, C.st.tris, C.st.trisDrawn, C.st.pixels, C.st.spans); return 0;
}
