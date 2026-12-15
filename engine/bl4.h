/* bl4.h - BruceLee S60 engine v4 : fixed-point software renderer reproducing the ORIGINAL character shader.
 * C++98, NO float/double, NO STL, NO 64-bit division operators (own helpers), safe for Symbian S60v3 (GCCE/ARMV5).
 * Spec of the shader being reproduced : HANDOFF.md section 4 ("Original shader"). Reference float renderer: tools/ref_render.py
 */
#ifndef BL4_ENGINE_H
#define BL4_ENGINE_H
typedef signed char s8; typedef unsigned char u8; typedef short s16; typedef unsigned short u16;
typedef int s32; typedef unsigned int u32; typedef long long s64; typedef unsigned long long u64;

#define BL4_SW 320
#define BL4_SH 240
#define BL4_MAX_W 320
#define BL4_MAX_H 320
#define BL4_MAXBONES 96
#define BL4_MAXPARTS 4
#define BL4_MAXLEV 12

struct BL4Tex   { int w, h, nlev, lw, lh, flags, hasSpec, tiled; const u8* lev[BL4_MAXLEV]; const u8* alpha[BL4_MAXLEV];
                  int dif565Shift; const u16* dif565[BL4_MAXLEV]; };
struct BL4Part  { int nv, nt, tex, flags, rigidBone; s32 rigid[12]; const u8* vtx; const u16* idx; };
#define BL4_MAXSKEL 100
struct BL4SkelBone  { s32 parent, meshBone; s16 ri, pi; s16 q[4]; s32 t[3]; s32 M[12]; };   /* 80 bytes, as in the BLM2 skeleton section */
struct BL4ExtraBone { s32 meshBone, meshParent; };
struct BL4Model {
    int nSkel, nExtra; const BL4SkelBone* skel; const BL4ExtraBone* extra;   /* animation rig (0 if the file has none) */
    const u8* phyData; int phyLen;                                           /* PHY1 CPS hair/belt physics + colliders (0 if none) */
    int nBones, nParts;
    s16 pelvisBone;                    /* mesh bone index of 'pelvis' (-1 if absent), detected at BL4_Load */
    s32 maxBoneDist;                   /* exact conservative max vertex-to-bone distance + 5cm margin (16.16 cm), computed at BL4_Load */
    u32 boneUsed[3];                   /* 96-bit mask of mesh bones referenced by any part (skips unused facial/helper bones!) */
    u32 cpsMask[3];                    /* 96-bit mask of CPS cloth/hair/beard + extra bones (excluded from rigid floor lift!) */
    u32 coreMask[3];                   /* 96-bit mask of core torso/head bones (pelvis/spine/neck/head) for float-free floor settle */
    s32 parent[BL4_MAXBONES];
    s32 invBind[BL4_MAXBONES][12];     /* world->bone, 3x4, 16.16 */
    s32 local[BL4_MAXBONES][12];       /* bind local (parent space), 3x4, 16.16 */
    BL4Part part[BL4_MAXPARTS];
    BL4Tex  tex[BL4_MAXPARTS];
    const u8* names;                   /* nBones*24 chars */
    u16 domBoneOff[BL4_MAXPARTS];      /* precomputed dominant bone index per skinned vertex (kills 21K branches/fr!) */
    u8  domBone[3200];
};
struct BL4Pose  { s32 W[BL4_MAXBONES][12]; };           /* bone WORLD matrices (3x4 16.16, model space) */
struct BL4Cam   { s32 eye[3]; s32 rot[9]; s32 foc; s32 cx, cy; };   /* view = rot*(p-eye); rows right,up,fwd; foc in pixels (int); cx,cy 16.16 */
struct BL4Light { s32 dir[3]; s32 col[3]; s32 amb[3]; };            /* dir = direction light TRAVELS (world); col/amb 1.0 = 65536 */
struct BL4Stats { int tris, trisDrawn, pixels, spans; };
struct BL4Ctx   { u32* fb; u16* zb; int w, h; s32 gx, gy; /* guard-band ratios (16.16), set by Draw* */      /* internal render size (320x240 x SS) */
                  BL4Cam cam; BL4Light light; BL4Stats st; int lodBias; /* 1/16 mip units; +16 per doubling of SS */ int bilinear; int sceneFilter; /* 0 = follow bilinear (default), 1 = force nearest scene, 2 = force bilinear scene */ int sceneScale; /* 0 = full 320x240 scene (default for all presets in v0.22.0!) */ int charFast; /* 0 = full normal+spec shader, 1 = normal diffuse only (skip spec/H), 2 = fast directional-lit diffuse (skip normal map, 320x240 sharp!) */ int sceneAffine; /* 0 = exact shallow-Z affine (<6.25% dZ, L5-L8), 1 = turbo affine (<20% dZ, L1-L2), 2 = balanced affine (<16.7% dZ, L3-L4) */ u16* fb16; /* optional native 16-bit RGB565 render target (NULL = 32-bit fb, halves DRAM bandwidth on E72!) */ int sMod, sR, sG, sB, sA; /* per-object colour modulation of the scene rasterizer (0..256 = 0..1), set by BL4_DrawSceneMode */ int floorClampOn; s32 floorClampZ; /* optional world-Z floor contact clamp (16.16 cm): 0.00 cm sinking + 0.00 cm floating! */ };

/* ---- scene (arena) ---- */
#define BL4_MAXSBONES 48
#define BL4_MAXSOBJ 128
#define BL4_MAXSTEX 64
#define BL4_MAXCHUNKS 384
struct BL4STex { int w, h, nlev, lw, lh, flags; const u8* lev[BL4_MAXLEV]; };
struct BL4SChunk {
    u16 objIdx;
    u16 nt;
    u32 idxOff;          /* start index in scene chunk index pool (3 * tri u16s) */
    s32 bmin[3], bmax[3]; /* tight world AABB (16.16) for 6-plane frustum culling */
    s32 bs[4];           /* tight world bounding sphere {cx,cy,cz,r} (16.16) */
    s32 ctr[3];          /* chunk centroid for front-to-back sorting */
};
struct BL4SObj { int nv, nt, tex, flags; const s32* vtx; const u16* idx; s32 ctr[3]; /* vertex centroid (sort key), computed at load */
    s32 sbs[4]; int hasSbs; /* computed world bounding sphere {cx,cy,cz,r} for static object frustum culling */
    s32 bmin[3], bmax[3]; /* tight world AABB for static objects */
    u16 chunkStart, chunkCount; /* spatial sub-chunks in BL4Scene::chunks[] (0 = draw whole object) */
    u8  cullBack;  /* 1 = opaque shared-vertex solid safe for backface culling; 0 = two-sided */
    u8  fastXform; /* 1 = coords fit safely in 1-cycle ARMv6 SMULWB/SMLAWB transform */
    const u8* an; int nAn, nBn; const u8* sk; const s32* du; const s32* bs; const u8* col; int mat; /* scenery animation: nAn frames x nBn bones x 20 B {s16 q[4] (16384=1.0), s32 t[3] (16.16)} = rigid delta K_b(f) (rest/bind world -> animated world) at 30 fps, looping; nBn==1 && sk==0: rigid object; sk: nv x {u8 bone[4], u16 w[4] (Q15, sum 32768)} -> p' = sum w_j K_bj p (v0.11.10); an==0: static; du: nAn x s32 U offset (16.16) added to the vertex U (original shader: vp_vT0.x += g_fUOffset0), stepped per frame; bs: {cx,cy,cz,r} 16.16 bounding sphere of the object over its whole animation (world space) or 0; col: nAn x {u8 r,g,b,a} material Color (original fx0 shader: lColor = g_vColor * texel) or 0; mat: frame records are 12 x s32 (3x4 affine matrix: scale animation) instead of 20 B rigid ones */ };   /* vtx: 5 x s32 (x,y,z,u,v) world, 16.16 */
struct BL4Scene { int nObjs, nTex, hasSky, nChunks; u32 chunkPoolGen, skZeroGen; s32 floorZ, floorDx, floorDy; BL4SObj obj[BL4_MAXSOBJ]; BL4STex tex[BL4_MAXSTEX]; BL4SChunk chunks[BL4_MAXCHUNKS]; s32 frame256; /* scenery animation clock: frames of 30 fps x 256 (set by the app before drawing; 0 = first frame). Loops per object. */ };
s32  BL4_SceneFloorAt(const BL4Scene* s, s32 x, s32 y);  /* exact fitted arena floor Z (16.16 cm) at world (x, y) — handles sloped Harbour B / Temple Yard! */
void BL4_SceneBoneMat(const BL4SObj* o, s32 frame256, int bone, s32* D);   /* K_bone(f) 3x4 16.16, interpolated, loops */
void BL4_SceneSkinPos(const BL4SObj* o, const s32* K, int vi, s32* out);   /* skinned world position of vertex vi; K = nBn x 12 matrices from BL4_SceneBoneMat */
void BL4_SceneObjMat(const BL4SObj* o, s32 frame256, s32* D);   /* 3x4 16.16 delta of an animated object at frame256 (30 fps x 256; frames interpolated, loops last->first); identity for o->an==0 */
void BL4_DrawSceneMode(BL4Ctx* c, const BL4Scene* s, int mode);   /* mode 0 = all objects (= BL4_DrawScene), 1 = only static objects (cacheable), 2 = only animated objects (draw on top of the cached static part: the z-buffer is shared) */
void BL4_DrawScenePass(BL4Ctx* c, const BL4Scene* s, int mode, int passMask); /* passMask: bit0=opaque, bit1=sky, bit2=alpha (7 = all) */
u32  BL4_ScenePrefix512(const u8* hdr32, u32 fileSize);   /* returns bytes to read for <=512px mips on BLS2 (word5=3), or fileSize if not BLS2 */
int  BL4_LoadScene(BL4Scene* s, const u8* data, int len);
void BL4_LinearizeSceneTex(BL4Scene* s, u8* writableBase, int len); /* in-place un-tile <=512px RGB565 scene mips (0 extra RAM, 100% bit-exact, kills per-pixel tile4x4 math!) */
void BL4_DrawScene(BL4Ctx* c, const BL4Scene* s);        /* call after BL4_Clear and BEFORE characters */

/* ---- model / pose ---- */
int  BL4_Load(BL4Model* m, const u8* data, int len);      /* data must stay alive, 4-byte aligned. returns 0 on success */
void BL4_TileModelTex(BL4Model* m, u8* writableBase, int len); /* in-place 4x4 tile swizzle (0 extra RAM, kills 4KB L1D cache thrashing on E72!) */
int  BL4_BuildCharDif565(BL4Model* m, u16* buf, int maxU16);   /* builds 4x4-tiled <=256px RGB565 diffuse pyramid for L1 turbo mode; returns u16s used */
void BL4_PoseBind(const BL4Model* m, BL4Pose* p);        /* bind pose from local bind matrices */
void BL4_PoseBlend(const BL4Model* m, const BL4Pose* a, const BL4Pose* b, s32 w16, BL4Pose* out);   /* cross-fade of two poses (w16 = weight of b, 16.16), rotation re-orthonormalised */
void BL4_PoseFromLocal(const BL4Model* m, BL4Pose* p, const s32 (*loc)[12]); /* FK from local matrices (3x4 16.16) */
s32  BL4_ComputeFloorLift(const BL4Model* m, const BL4Pose* p, s32 floorZ);  /* exact floor-contact Z lift (16.16 cm): 0 when standing, eliminates laying/KO floor clipping! */
/* ---- animation (clips from tools/anm_pack.py: exact decode of the original wavelet .anm) ---- */
struct BL4Clip { int nFrames, fps, nRot, nSRot, nPos, nSPos; const u16 *rotIdx, *srotIdx, *posIdx, *sposIdx; const s16 *rot, *srot; const s32 *pos, *spos; char name[33]; };
struct BL4AnimPack { int nClips; const u8* base; };
struct BL4Bind { s8 rot[BL4_MAXSKEL], srot[BL4_MAXSKEL], pos[BL4_MAXSKEL], spos[BL4_MAXSKEL]; };   /* channel slot of each skeleton bone in a clip, -1 = none */
int  BL4_AnimLoad(BL4AnimPack* a, const u8* data, int len);          /* 0 = ok */
int  BL4_AnimGet(const BL4AnimPack* a, int idx, BL4Clip* c);          /* 0 = ok; needs the WHOLE file in memory */
/* low-RAM use (the app): keep only header+directory (16 + 64*nClips bytes) in memory and read one clip's data on demand:
   dirEntry = BL4_AnimDir(a, idx);  BL4_AnimRange(dirEntry, &off, &size);  read [off, off+size) of the file into a 4-aligned buffer;  BL4_ClipFromData(dirEntry, buf, &clip) */
const u8* BL4_AnimDir(const BL4AnimPack* a, int idx);
void BL4_AnimRange(const u8* dirEntry, u32* off, u32* size);
int  BL4_ClipFromData(const u8* dirEntry, const u8* clipData, BL4Clip* c);
void BL4_AnimBind(const BL4Model* m, const BL4Clip* c, BL4Bind* b);   /* call when the clip or the model changes */
/* pose at frame16 (frames, 16.16; the clip runs at c->fps). loop != 0 wraps the last->first frame interpolation. Needs m->nSkel > 0. */
void BL4_PoseFromClip(const BL4Model* m, const BL4Clip* c, const BL4Bind* b, s32 frame16, int loop, BL4Pose* out);
/* local-space quaternion NLerp + single-FK blend between two clips (0.0 cm limb error, zero broken-arm artifacts, faster than 2x FK + BL4_PoseBlend!) */
void BL4_PoseFromBlendClips(const BL4Model* m, const BL4Clip* cA, const BL4Bind* bA, s32 fA16, int loopA,
                            const BL4Clip* cB, const BL4Bind* bB, s32 fB16, int loopB, s32 w16, BL4Pose* out);
/* ---- math helpers (exported for the app) ---- */
void BL4_MatMul(const s32* a, const s32* b, s32* out);   /* 3x4 * 3x4 (affine) */
void BL4_MatYaw(s32* m, int yaw1024, s32 tx, s32 ty, s32 tz); /* rotation about Z by yaw (1/1024 turn) + translation */
int  BL4_Sin(int a1024); int BL4_Cos(int a1024);         /* 16.16 */
void BL4_CamLookAt(BL4Cam* c, const s32 eye[3], const s32 target[3], int focPixels);
void BL4_CamLookAtUp(BL4Cam* c, const s32 eye[3], const s32 target[3], const s32 up[3], int focPixels);
/* original CStageDesc::GetAmbientColor(pos): col[4] = centre, col[0..3] = diagonal corners; x,y world cm 16.16 */
void BL4_StageAmbient(const s32 col[5][3], s32 x, s32 y, s32 out[3]);
/* ---- draw ---- */
void BL4_BeginFrame(BL4Ctx* c);                           /* invalidates per-frame skin cache + Hi-Z; call once per frame before DrawModel/DrawShadow */
void BL4_UpdateHiZ(const BL4Ctx* c);                      /* builds 600-byte 16x16 min-Z table from zb for zero-overhead conservative triangle occlusion culling */
void BL4_Clear(BL4Ctx* c, u32 color);
void BL4_ClearScene(BL4Ctx* c, u32 color, int clearColor); /* clears active scene sub-buffer (w/2 x h or w/2 x h/2 if sceneScale>0); skips fb clear if !clearColor */
void BL4_ExpandScene(BL4Ctx* c);                          /* expands half-res scene fb+zb in-place to full c->w x c->h before drawing full-res fighters */
void BL4_Resolve(const BL4Ctx* c, u32* out, int ss);     /* box-filter ss x ss supersampled fb -> 320x240 */                    /* clears fb + zb */
void BL4_DrawModel(BL4Ctx* c, const BL4Model* m, const BL4Pose* p, const s32* place /*3x4*/);
void BL4_DrawModelPass(BL4Ctx* c, const BL4Model* m, const BL4Pose* p, const s32* place /*3x4*/, int pass /*0=opaque,1=alpha*/);
/* ---- planar shadow = the ORIGINAL character 'shadow' pass (Character.shd: program 'shadow' = flat g_vShadowColor (0,0,0,0.5), BONESPERVERTEX 1, pixel mode 'shadow' = blend modulate,
   no depth write, stencil func EQUAL 0 / depthpass INCR = every pixel darkened at most once).  Projection verified from CBLRSWithoutOccluders::Render (libdefault.so 0x227cf0):
   L = -normalize(LightDir), L.z = min(L.z, -0.6), P(x,y,z) -> (x + (L.x/L.z)*z, y + (L.y/L.z)*z, floorZ + 1.0 cm). Call BL4_ShadowBegin once per frame after the scene. */
void BL4_ShadowBegin(BL4Ctx* c);
void BL4_DrawShadow(BL4Ctx* c, const BL4Model* m, const BL4Pose* p, const s32* place, s32 floorZ);
#endif
