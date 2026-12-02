/* bl4cam - ORIGINAL animated camera (CBeatEmUpCamera::StartAnimation + CScnCam hierarchy animation), fixed point, C++98.
   Every rule is read from libdefault.so (decompile + machine code), see HANDOFF v0.11:
   - dummy position = the anchor fighter (anchor 0 = P1, 1 = P2); direction vector = other - anchor
   - fixed flag (states INTRO1/INTRO2/VICTORY1/VICTORY2): rotation about Z = 0 for anchor 0, 180 deg for anchor 1, whatever the positions
     otherwise: rotation about Z = atan2(dy, dx) + 90 deg   (dx,dy = other - anchor at the moment the camera starts)
   - duration = frames * 33 ms / speed (CBeatEmUpCamera::StartAnimation: param_1[5]) */
#ifndef BL4CAM_H
#define BL4CAM_H
typedef int bc_s32;
/* 'BCAM' file (tools/cam_export.py): u32 magic, u32 n; n x { char name[32], u32 nFrames, u32 fps, u32 byteOffset }; frames s32[7] = eye xyz, target xyz (16.16 cm), focal (16.16 px for a 240 px high screen) */
int  BCam_Count(const unsigned char* cams);
int  BCam_Frames(const unsigned char* cams, int idx);
/* rotation (1/1024 turn) of the camera dummy */
int  BCam_DummyYaw(int fixedFlag, int anchor, bc_s32 ax, bc_s32 ay, bc_s32 ox, bc_s32 oy);
/* camera at aElapsedMs after the start; returns 0 when the animation is over (>= frames*33/speed ms) */
int  BCam_Eval(const unsigned char* cams, int idx, int aElapsedMs, bc_s32 dumX, bc_s32 dumY, int dumYaw, bc_s32 aEye[3], bc_s32 aTgt[3], bc_s32* aFocal);
/* ---- driver = CBeatEmUpGame::CameraUpdate + StopCameraAnimation.  Anchor/fixed per state (read from CameraUpdate): INTRO1/VICT1 -> P1 fixed, INTRO2/VICT2 -> P2 fixed, otherwise the human slot (not fixed).
   A camera starts when the anchor's NEW animation has a camera (cammap) and none was started for that animation yet; it is stopped on leaving INTRO1/INTRO2 and on entering
   READY(3), REPLAY(6), P1WIN(7), P2WIN(8), VICT1(12), VICT2(13), IDLE(14) (StopCameraAnimation / CBeatEmUpCamera::Restart calls in SetState/Update). */
struct BFWorld;
struct BCamDrv { int idx, seq[2], lastState, active; unsigned t0; bc_s32 dx, dy; int yaw; };
void BCamDrv_Reset(BCamDrv* d);
/* cammap = data/cammap.bin; setIdx[slot] = index (0..3) of the fighter's .set (brucelee, kungfu, karate, thai). returns 1 and fills eye/target/focal when the animated camera is on */
int  BCamDrv_Update(BCamDrv* d, const unsigned char* cams, const unsigned char* cammap, const BFWorld* w, const int setIdx[2], bc_s32 eye[3], bc_s32 tgt[3], bc_s32* focal);
int  BCam_Lookup(const unsigned char* cammap, int setIdx, int anim);   /* camera index of an animation of a set, -1 none */
#endif
