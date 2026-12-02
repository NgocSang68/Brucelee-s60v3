// bl4cps.h - Authentic port of krm::phy::CConstrainedParticleSystem + CCurveGD + phyGeom
// (libdefault.so: Integrate @ 0x25ab58, ConstraintRelaxation @ 0x25ac58, SetRootPQ @ 0x25c678,
//  SetAirDragCoeff @ 0x25c3e4, CCurveGD::ComputeGD @ 0x2b6cc8, CFighter::LoadVisuals gravity=(0,0,-980) @ 0x1b5650).
// Pure C++98, zero STL, zero libc.
#ifndef BL4CPS_H
#define BL4CPS_H
#include "bl4.h"

#define BL4_CPS_MAXCHAINS 4
#define BL4_CPS_MAXPARTS  12
#define BL4_CPS_MAXDC     12
#define BL4_CPS_MAXGEOMS  8

struct BL4CPSDC {
    u16 a, b;
    float restLen, restLen2, wA;
};

struct BL4CPSChainDef {
    s32 rootParentBone;
    s32 nParticles, nKP, crIter;
    s32 nDC0, nDC1;
    float dragFactor;
    float radius;
    float intensity0, intensity1;
    float discontSq;
    float rootLocalPos[3];
    float rootLocalQuat[4];
    float rootLocalMat[12];
    s32 boneIdx[BL4_CPS_MAXPARTS];
    float localPos[BL4_CPS_MAXPARTS][3];
    BL4CPSDC dc0[BL4_CPS_MAXDC];
    BL4CPSDC dc1[BL4_CPS_MAXDC];
};

struct BL4CPSGeomDef {
    s32 parentBone;
    s32 type;         // 0 = sphere, 1 = capsule (axis = local Y)
    float radius, halfHeight;
    float localMat[12];
};

struct BL4CPSChainState {
    float curPos[BL4_CPS_MAXPARTS][3];
    float prevPos[BL4_CPS_MAXPARTS][3];
    float tgtPos[BL4_CPS_MAXPARTS][3];
    float lastRootPos[3];
    float lastRootQuat[4];
    float accumSec;
    int initialized;
};

struct BL4CPSRig {
    int active;
    int nChains, nGeoms;
    BL4CPSChainDef chains[BL4_CPS_MAXCHAINS];
    BL4CPSGeomDef  geoms[BL4_CPS_MAXGEOMS];
    BL4CPSChainState st[BL4_CPS_MAXCHAINS];
};

// Load PHY1 chunk from BL4Model into rig. Safe for models without physics (sets active = 0).
void BL4_CPS_Init(BL4CPSRig* rig, const BL4Model* m);
// Reset particle positions to bind/root pose on next step (call on round/match/character change).
void BL4_CPS_Reset(BL4CPSRig* rig);
// Advance hair/belt physics by dtMs and write simulated bone world matrices back into pose (model space).
void BL4_CPS_Step(BL4CPSRig* rig, const BL4Model* m, BL4Pose* pose, const s32* place3x4, int dtMs, float floorZ);

#endif
