// bl4cps.cpp - Exact port of krm::phy::CConstrainedParticleSystem + CCurveGD + phyGeom body colliders.
// Zero STL, zero libc, pure C++98.
#include "bl4cps.h"

static inline float cps_fabs(float x) { return x < 0.0f ? -x : x; }

// Fast zero-fdiv reciprocal (IEEE 754 bit seed + 2 Newton steps -> ~23-bit precision, ~4x faster than __aeabi_fdiv on ARM11!)
static inline float cps_rcpf(float x) {
    union { float f; u32 u; } v;
    v.f = x;
    v.u = 0x7EEEEBB3u - v.u;
    float y = v.f;
    y = y * (2.0f - x * y);
    y = y * (2.0f - x * y);
    return y;
}

// 1-Newton-step reciprocal (~0.14% max rel error, saves 3 soft-float calls per constraint iteration!)
static inline float cps_rcpf1(float x) {
    union { float f; u32 u; } v;
    v.f = x;
    v.u = 0x7EF311C3u - v.u;
    float y = v.f;
    return y * (2.0f - x * y);
}

// Fast, accurate zero-libc sqrtf (x * rsqrtf(x), ZERO __aeabi_fdiv calls on no-VFP ARM11!)
static inline float cps_rsqrtf(float x) {
    if (x <= 1e-12f) return 0.0f;
    union { float f; u32 u; } v;
    v.f = x;
    float xh = 0.5f * x;
    v.u = 0x5f3759dfu - (v.u >> 1);
    float y = v.f;
    y = y * (1.5f - xh * y * y);
    y = y * (1.5f - xh * y * y);
    return y;
}

// 1-Newton-step inverse sqrt (~0.17% max rel error, saves 4 soft-float calls per particle collision / tangent normalize!)
static inline float cps_rsqrtf1(float x) {
    if (x <= 1e-12f) return 0.0f;
    union { float f; u32 u; } v;
    v.f = x;
    float xh = 0.5f * x;
    v.u = 0x5f375a86u - (v.u >> 1);
    float y = v.f;
    return y * (1.5f - xh * y * y);
}

static inline float cps_sqrtf(float x) {
    if (x <= 0.0f) return 0.0f;
    return x * cps_rsqrtf(x);
}

static inline u32 rd_u32(const u8* p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}
static inline u16 rd_u16(const u8* p) {
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}
static inline float rd_f32(const u8* p) {
    union { u32 u; float f; } v;
    v.u = rd_u32(p);
    return v.f;
}

static void q2m(const float q[4], float R[9]) {
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float xx = x*x, yy = y*y, zz = z*z;
    float xy = x*y, xz = x*z, yz = y*z;
    float wx = w*x, wy = w*y, wz = w*z;
    R[0] = 1.0f - 2.0f*(yy + zz); R[1] = 2.0f*(xy - wz);        R[2] = 2.0f*(xz + wy);
    R[3] = 2.0f*(xy + wz);        R[4] = 1.0f - 2.0f*(xx + zz); R[5] = 2.0f*(yz - wx);
    R[6] = 2.0f*(xz - wy);        R[7] = 2.0f*(yz + wx);        R[8] = 1.0f - 2.0f*(xx + yy);
}

static void m2q(const float R[9], float q[4]) {
    float tr = R[0] + R[4] + R[8];
    if (tr > 0.0f) {
        float s = cps_sqrtf(tr + 1.0f) * 2.0f;
        float inv = cps_rcpf(s);
        q[3] = 0.25f * s;
        q[0] = (R[7] - R[5]) * inv;
        q[1] = (R[2] - R[6]) * inv;
        q[2] = (R[3] - R[1]) * inv;
    } else if (R[0] > R[4] && R[0] > R[8]) {
        float s = cps_sqrtf(1.0f + R[0] - R[4] - R[8]) * 2.0f;
        float inv = cps_rcpf(s);
        q[3] = (R[7] - R[5]) * inv;
        q[0] = 0.25f * s;
        q[1] = (R[1] + R[3]) * inv;
        q[2] = (R[2] + R[6]) * inv;
    } else if (R[4] > R[8]) {
        float s = cps_sqrtf(1.0f + R[4] - R[0] - R[8]) * 2.0f;
        float inv = cps_rcpf(s);
        q[3] = (R[2] - R[6]) * inv;
        q[0] = (R[1] + R[3]) * inv;
        q[1] = 0.25f * s;
        q[2] = (R[5] + R[7]) * inv;
    } else {
        float s = cps_sqrtf(1.0f + R[8] - R[0] - R[4]) * 2.0f;
        float inv = cps_rcpf(s);
        q[3] = (R[3] - R[1]) * inv;
        q[0] = (R[2] + R[6]) * inv;
        q[1] = (R[5] + R[7]) * inv;
        q[2] = 0.25f * s;
    }
    float l2 = q[0]*q[0] + q[1]*q[1] + q[2]*q[2] + q[3]*q[3];
    if (l2 > 1e-12f) {
        float inv = cps_rsqrtf(l2);
        q[0] *= inv; q[1] *= inv; q[2] *= inv; q[3] *= inv;
    } else {
        q[0] = q[1] = q[2] = 0.0f; q[3] = 1.0f;
    }
}

static void qmul(const float a[4], const float b[4], float out[4]) {
    float x = a[3]*b[0] + a[0]*b[3] + a[1]*b[2] - a[2]*b[1];
    float y = a[3]*b[1] - a[0]*b[2] + a[1]*b[3] + a[2]*b[0];
    float z = a[3]*b[2] + a[0]*b[1] - a[1]*b[0] + a[2]*b[3];
    float w = a[3]*b[3] - a[0]*b[0] - a[1]*b[1] - a[2]*b[2];
    out[0] = x; out[1] = y; out[2] = z; out[3] = w;
}

static void mat34_from_s32(const s32 m[12], float out[12]) {
    const float k = 1.0f / 65536.0f;
    for (int i = 0; i < 12; ++i) out[i] = (float)m[i] * k;
}

static void mat34_mul(const float a[12], const float b[12], float o[12]) {
    float t[12];
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c)
            t[r*4 + c] = a[r*4]*b[c] + a[r*4+1]*b[4+c] + a[r*4+2]*b[8+c];
        t[r*4 + 3] = a[r*4]*b[3] + a[r*4+1]*b[7] + a[r*4+2]*b[11] + a[r*4+3];
    }
    for (int i = 0; i < 12; ++i) o[i] = t[i];
}

static void mat34_inv_rigid(const float m[12], float o[12]) {
    o[0] = m[0]; o[1] = m[4]; o[2] = m[8];
    o[4] = m[1]; o[5] = m[5]; o[6] = m[9];
    o[8] = m[2]; o[9] = m[6]; o[10] = m[10];
    float tx = m[3], ty = m[7], tz = m[11];
    o[3]  = -(o[0]*tx + o[1]*ty + o[2]*tz);
    o[7]  = -(o[4]*tx + o[5]*ty + o[6]*tz);
    o[11] = -(o[8]*tx + o[9]*ty + o[10]*tz);
}

static void rot_vec(const float q[4], const float v[3], float o[3]) {
    float R[9]; q2m(q, R);
    o[0] = R[0]*v[0] + R[1]*v[1] + R[2]*v[2];
    o[1] = R[3]*v[0] + R[4]*v[1] + R[5]*v[2];
    o[2] = R[6]*v[0] + R[7]*v[1] + R[8]*v[2];
}

void BL4_CPS_Init(BL4CPSRig* rig, const BL4Model* m) {
    rig->active = 0;
    rig->nChains = 0;
    rig->nGeoms = 0;
    if (!m || !m->phyData || m->phyLen < 16) return;
    const u8* p = m->phyData;
    const u8* end = m->phyData + m->phyLen;
    if (rd_u32(p) != 0x31594850u) return;
    int nc = (int)rd_u32(p + 4);
    int ng = (int)rd_u32(p + 8);
    p += 16;
    if (nc <= 0 || nc > BL4_CPS_MAXCHAINS || ng < 0 || ng > BL4_CPS_MAXGEOMS) return;

    const int chainBytes = 6*4 + 5*4 + 3*4 + 4*4 + 12*4 + 12*12 + 12*12 + 12*12; // 552 bytes
    const int geomBytes  = 2*4 + 2*4 + 12*4; // 64 bytes
    if (p + nc * chainBytes + ng * geomBytes > end) return;

    rig->nChains = nc;
    rig->nGeoms = ng;
    for (int ci = 0; ci < nc; ++ci) {
        BL4CPSChainDef& c = rig->chains[ci];
        c.rootParentBone = (s32)rd_u32(p); p += 4;
        c.nParticles     = (s32)rd_u32(p); p += 4;
        c.nKP            = (s32)rd_u32(p); p += 4;
        c.crIter         = (s32)rd_u32(p); p += 4;
        c.nDC0           = (s32)rd_u32(p); p += 4;
        c.nDC1           = (s32)rd_u32(p); p += 4;
        c.dragFactor     = rd_f32(p); p += 4;
        c.radius         = rd_f32(p); p += 4;
        c.intensity0     = rd_f32(p); p += 4;
        c.intensity1     = rd_f32(p); p += 4;
        c.discontSq      = rd_f32(p); p += 4;
        for (int k = 0; k < 3; ++k) { c.rootLocalPos[k] = rd_f32(p); p += 4; }
        for (int k = 0; k < 4; ++k) { c.rootLocalQuat[k] = rd_f32(p); p += 4; }
        {
            float rlR[9];
            q2m(c.rootLocalQuat, rlR);
            c.rootLocalMat[0]=rlR[0]; c.rootLocalMat[1]=rlR[1]; c.rootLocalMat[2]=rlR[2]; c.rootLocalMat[3]=c.rootLocalPos[0];
            c.rootLocalMat[4]=rlR[3]; c.rootLocalMat[5]=rlR[4]; c.rootLocalMat[6]=rlR[5]; c.rootLocalMat[7]=c.rootLocalPos[1];
            c.rootLocalMat[8]=rlR[6]; c.rootLocalMat[9]=rlR[7]; c.rootLocalMat[10]=rlR[8]; c.rootLocalMat[11]=c.rootLocalPos[2];
        }
        for (int k = 0; k < BL4_CPS_MAXPARTS; ++k) { c.boneIdx[k] = (s32)rd_u32(p); p += 4; }
        for (int k = 0; k < BL4_CPS_MAXPARTS; ++k)
            for (int j = 0; j < 3; ++j) { c.localPos[k][j] = rd_f32(p); p += 4; }
        for (int k = 0; k < BL4_CPS_MAXDC; ++k) {
            c.dc0[k].a = rd_u16(p); c.dc0[k].b = rd_u16(p + 2);
            c.dc0[k].restLen = rd_f32(p + 4); c.dc0[k].restLen2 = c.dc0[k].restLen * c.dc0[k].restLen;
            c.dc0[k].wA = rd_f32(p + 8);
            p += 12;
        }
        for (int k = 0; k < BL4_CPS_MAXDC; ++k) {
            c.dc1[k].a = rd_u16(p); c.dc1[k].b = rd_u16(p + 2);
            c.dc1[k].restLen = rd_f32(p + 4); c.dc1[k].restLen2 = c.dc1[k].restLen * c.dc1[k].restLen;
            c.dc1[k].wA = rd_f32(p + 8);
            p += 12;
        }
        rig->st[ci].initialized = 0;
        rig->st[ci].accumSec = 0.0f;
    }
    for (int gi = 0; gi < ng; ++gi) {
        BL4CPSGeomDef& g = rig->geoms[gi];
        g.parentBone = (s32)rd_u32(p); p += 4;
        g.type       = (s32)rd_u32(p); p += 4;
        g.radius     = rd_f32(p); p += 4;
        g.halfHeight = rd_f32(p); p += 4;
        for (int k = 0; k < 12; ++k) { g.localMat[k] = rd_f32(p); p += 4; }
    }
    rig->active = 1;
}

void BL4_CPS_Reset(BL4CPSRig* rig) {
    if (!rig) return;
    for (int ci = 0; ci < BL4_CPS_MAXCHAINS; ++ci) {
        rig->st[ci].initialized = 0;
        rig->st[ci].accumSec = 0.0f;
    }
}

// Exact CConstrainedParticleSystem::ConstraintRelaxation @ 0x25ac58 (algebraically simplified: ZERO fdiv, 1-Newton rcpf1, skip wA==0/1!)
static void relax_constraints(const BL4CPSChainDef& c, BL4CPSChainState& s) {
    for (int it = 0; it < c.crIter; ++it) {
        // Group 1 (bend / anti-collapse): only pushes apart when d2 < L^2 (intensity1)
        if (c.intensity1 > 0.0f && c.nDC1 > 0) {
            for (int i = 0; i < c.nDC1; ++i) {
                const BL4CPSDC& dc = c.dc1[i];
                if (dc.a >= c.nParticles || dc.b >= c.nParticles) continue;
                float* pA = s.curPos[dc.a];
                float* pB = s.curPos[dc.b];
                float dx = pB[0] - pA[0], dy = pB[1] - pA[1], dz = pB[2] - pA[2];
                float L2 = dc.restLen2;
                if (L2 <= 1e-10f) continue;
                float d2 = dx*dx + dy*dy + dz*dz;
                if (d2 < L2) {
                    float corr = c.intensity1 * (d2 - L2) * cps_rcpf1(d2 + L2);
                    if (dc.wA <= 0.0f) {
                        pB[0] -= dx * corr; pB[1] -= dy * corr; pB[2] -= dz * corr;
                    } else if (dc.wA >= 1.0f) {
                        pA[0] += dx * corr; pA[1] += dy * corr; pA[2] += dz * corr;
                    } else {
                        float wA = dc.wA * corr;
                        float wB = corr - wA;
                        pA[0] += dx * wA; pA[1] += dy * wA; pA[2] += dz * wA;
                        pB[0] -= dx * wB; pB[1] -= dy * wB; pB[2] -= dz * wB;
                    }
                }
            }
        }
        // Group 0 (stretch): enforces exact segment length (intensity0)
        if (c.intensity0 > 0.0f && c.nDC0 > 0) {
            for (int i = 0; i < c.nDC0; ++i) {
                const BL4CPSDC& dc = c.dc0[i];
                if (dc.a >= c.nParticles || dc.b >= c.nParticles) continue;
                float* pA = s.curPos[dc.a];
                float* pB = s.curPos[dc.b];
                float dx = pB[0] - pA[0], dy = pB[1] - pA[1], dz = pB[2] - pA[2];
                float L2 = dc.restLen2;
                if (L2 <= 1e-10f) continue;
                float d2 = dx*dx + dy*dy + dz*dz;
                float corr = c.intensity0 * (d2 - L2) * cps_rcpf1(d2 + L2);
                if (dc.wA <= 0.0f) {
                    pB[0] -= dx * corr; pB[1] -= dy * corr; pB[2] -= dz * corr;
                } else if (dc.wA >= 1.0f) {
                    pA[0] += dx * corr; pA[1] += dy * corr; pA[2] += dz * corr;
                } else {
                    float wA = dc.wA * corr;
                    float wB = corr - wA;
                    pA[0] += dx * wA; pA[1] += dy * wA; pA[2] += dz * wA;
                    pB[0] -= dx * wB; pB[1] -= dy * wB; pB[2] -= dz * wB;
                }
            }
        }
        // Keep kinematic particles pinned strictly at target positions
        for (int k = 0; k < c.nKP; ++k) {
            s.curPos[k][0] = s.tgtPos[k][0];
            s.curPos[k][1] = s.tgtPos[k][1];
            s.curPos[k][2] = s.tgtPos[k][2];
        }
    }
}

struct WorldGeom {
    int type;         // 0=sphere, 1=capsule
    float ctr[3];
    float axisY[3];   // unit capsule axis (local Y in world)
    float radius, halfHeight;
};

static void collide_particles(const BL4CPSChainDef& c, BL4CPSChainState& s,
                              const WorldGeom* geoms, int nGeoms, float floorZ) {
    const float minZ = floorZ + c.radius;
    float gMinR[BL4_CPS_MAXGEOMS], gMinR2[BL4_CPS_MAXGEOMS], gPad[BL4_CPS_MAXGEOMS];
    for (int gi = 0; gi < nGeoms; ++gi) {
        float mr = geoms[gi].radius + c.radius;
        gMinR[gi] = mr;
        gMinR2[gi] = mr * mr;
        gPad[gi] = mr + ((geoms[gi].type == 1 && geoms[gi].halfHeight > 0.0f) ? geoms[gi].halfHeight : 0.0f);
    }
    for (int i = c.nKP; i < c.nParticles; ++i) {
        float* p = s.curPos[i];
        // Arena floor clamp
        if (p[2] < minZ) p[2] = minZ;
        // Body colliders (phyGeom sphere / capsule, collision class 1 <-> CPS class 2)
        for (int gi = 0; gi < nGeoms; ++gi) {
            const WorldGeom& g = geoms[gi];
            const float pad = gPad[gi];
            float cx = g.ctr[0], cy = g.ctr[1], cz = g.ctr[2];
            if (cps_fabs(p[2] - cz) > pad || cps_fabs(p[0] - cx) > pad || cps_fabs(p[1] - cy) > pad) continue;
            if (g.type == 1 && g.halfHeight > 0.0f) {
                // Closest point on capsule segment [ctr - h*axisY, ctr + h*axisY]
                float vx = p[0] - cx, vy = p[1] - cy, vz = p[2] - cz;
                float t = vx*g.axisY[0] + vy*g.axisY[1] + vz*g.axisY[2];
                if (t < -g.halfHeight) t = -g.halfHeight;
                else if (t > g.halfHeight) t = g.halfHeight;
                cx += g.axisY[0] * t;
                cy += g.axisY[1] * t;
                cz += g.axisY[2] * t;
            }
            float dx = p[0] - cx, dy = p[1] - cy, dz = p[2] - cz;
            float d2 = dx*dx + dy*dy + dz*dz;
            if (d2 < gMinR2[gi]) {
                const float minR = gMinR[gi];
                if (d2 > 1e-6f) {
                    float inv = cps_rsqrtf1(d2);
                    float push = minR - d2 * inv;
                    float scale = inv * push;
                    p[0] += dx * scale;
                    p[1] += dy * scale;
                    p[2] += dz * scale;
                } else {
                    p[2] += minR;
                }
            }
        }
        if (p[2] < minZ) p[2] = minZ;
    }
}

// Exact CCurveGD::ComputeGD @ 0x2b6cc8 (parallel transport quaternion frame along particle curve)
static void compute_curve_gd(int nPts, const float rootQuat[4], const float pts[][3],
                             float outPos[][3], float outQuat[][4]) {
    float q[4] = { rootQuat[0], rootQuat[1], rootQuat[2], rootQuat[3] };
    float qx = q[0], qy = q[1], qz = q[2], qw = q[3];
    float tPrev[3] = {
        1.0f - 2.0f*(qy*qy + qz*qz),
        2.0f*(qx*qy + qw*qz),
        2.0f*(qx*qz - qw*qy)
    };
    for (int i = 0; i < nPts - 1; ++i) {
        float dx = pts[i+1][0] - pts[i][0];
        float dy = pts[i+1][1] - pts[i][1];
        float dz = pts[i+1][2] - pts[i][2];
        float d2 = dx*dx + dy*dy + dz*dz;
        float inv = cps_rsqrtf1(d2);
        if (inv > 0.0f) { dx *= inv; dy *= inv; dz *= inv; }
        else { dx = tPrev[0]; dy = tPrev[1]; dz = tPrev[2]; }

        float dot = tPrev[0]*dx + tPrev[1]*dy + tPrev[2]*dz;
        if (dot < -1.0f) dot = -1.0f;
        else if (dot > 1.0f) dot = 1.0f;

        float cx = tPrev[1]*dz - tPrev[2]*dy;
        float cy = tPrev[2]*dx - tPrev[0]*dz;
        float cz = tPrev[0]*dy - tPrev[1]*dx;
        float c2 = cx*cx + cy*cy + cz*cz;

        float dq[4];
        if (c2 < 0.0002f) {
            if (dot <= 0.0f) { dq[0] = 0.0f; dq[1] = 1.0f; dq[2] = 0.0f; dq[3] = 0.0f; }
            else             { dq[0] = 0.0f; dq[1] = 0.0f; dq[2] = 0.0f; dq[3] = 1.0f; }
        } else {
            float s = cps_sqrtf((1.0f - dot) * 0.5f) * cps_rsqrtf1(c2);
            dq[0] = cx * s;
            dq[1] = cy * s;
            dq[2] = cz * s;
            dq[3] = cps_sqrtf((1.0f + dot) * 0.5f);
        }
        float nq[4];
        qmul(dq, q, nq);
        // Normalize to prevent drift across 9 segments
        float n2 = nq[0]*nq[0] + nq[1]*nq[1] + nq[2]*nq[2] + nq[3]*nq[3];
        if (n2 > 1e-12f) {
            float ni = cps_rsqrtf1(n2);
            q[0] = nq[0]*ni; q[1] = nq[1]*ni; q[2] = nq[2]*ni; q[3] = nq[3]*ni;
        }
        outPos[i][0] = pts[i][0]; outPos[i][1] = pts[i][1]; outPos[i][2] = pts[i][2];
        outQuat[i][0] = q[0]; outQuat[i][1] = q[1]; outQuat[i][2] = q[2]; outQuat[i][3] = q[3];
        tPrev[0] = dx; tPrev[1] = dy; tPrev[2] = dz;
    }
    if (nPts > 0) {
        int last = nPts - 1;
        outPos[last][0] = pts[last][0]; outPos[last][1] = pts[last][1]; outPos[last][2] = pts[last][2];
        outQuat[last][0] = q[0]; outQuat[last][1] = q[1]; outQuat[last][2] = q[2]; outQuat[last][3] = q[3];
    }
}

void BL4_CPS_Step(BL4CPSRig* rig, const BL4Model* m, BL4Pose* pose, const s32* place3x4, int dtMs, float floorZ) {
    if (!rig || !rig->active || !m || !pose || !place3x4) return;
    if (dtMs < 0) dtMs = 0;
    if (dtMs > 65) dtMs = 65; // Matches original 65 ms match dt clamp

    const float kInv65536 = 1.0f / 65536.0f;
    float placeF[12], invPlaceF[12], invPlaceS[12];
    mat34_from_s32(place3x4, placeF);
    mat34_inv_rigid(placeF, invPlaceF);
    for (int i = 0; i < 12; ++i) invPlaceS[i] = invPlaceF[i] * 65536.0f;

    // Precompute world-space body collider spheres & capsules (vector-only transform: 4x fewer soft-float ops for spheres, 2x for capsules!)
    WorldGeom wGeoms[BL4_CPS_MAXGEOMS];
    int nWGeoms = 0;
    for (int gi = 0; gi < rig->nGeoms; ++gi) {
        const BL4CPSGeomDef& g = rig->geoms[gi];
        if (g.parentBone < 0 || g.parentBone >= m->nBones) continue;
        const s32* pw = pose->W[g.parentBone];
        const float lx = g.localMat[3], ly = g.localMat[7], lz = g.localMat[11];
        float mcx = ((float)pw[0]*lx + (float)pw[1]*ly + (float)pw[2]*lz + (float)pw[3]) * kInv65536;
        float mcy = ((float)pw[4]*lx + (float)pw[5]*ly + (float)pw[6]*lz + (float)pw[7]) * kInv65536;
        float mcz = ((float)pw[8]*lx + (float)pw[9]*ly + (float)pw[10]*lz + (float)pw[11]) * kInv65536;
        WorldGeom& wg = wGeoms[nWGeoms++];
        wg.type = g.type;
        wg.ctr[0] = placeF[0]*mcx + placeF[1]*mcy + placeF[2]*mcz + placeF[3];
        wg.ctr[1] = placeF[4]*mcx + placeF[5]*mcy + placeF[6]*mcz + placeF[7];
        wg.ctr[2] = placeF[8]*mcx + placeF[9]*mcy + placeF[10]*mcz + placeF[11];
        if (g.type == 1 && g.halfHeight > 0.0f) {
            const float ax = g.localMat[1], ay = g.localMat[5], az = g.localMat[9];
            float max_ = ((float)pw[0]*ax + (float)pw[1]*ay + (float)pw[2]*az) * kInv65536;
            float may_ = ((float)pw[4]*ax + (float)pw[5]*ay + (float)pw[6]*az) * kInv65536;
            float maz_ = ((float)pw[8]*ax + (float)pw[9]*ay + (float)pw[10]*az) * kInv65536;
            float wx = placeF[0]*max_ + placeF[1]*may_ + placeF[2]*maz_;
            float wy = placeF[4]*max_ + placeF[5]*may_ + placeF[6]*maz_;
            float wz = placeF[8]*max_ + placeF[9]*may_ + placeF[10]*maz_;
            float a2 = wx*wx + wy*wy + wz*wz;
            if (a2 > 1e-8f) {
                float ai = cps_rsqrtf1(a2);
                wg.axisY[0] = wx * ai; wg.axisY[1] = wy * ai; wg.axisY[2] = wz * ai;
            } else {
                wg.axisY[0] = 0.0f; wg.axisY[1] = 1.0f; wg.axisY[2] = 0.0f;
            }
        } else {
            wg.axisY[0] = wg.axisY[1] = wg.axisY[2] = 0.0f;
        }
        wg.radius = g.radius;
        wg.halfHeight = g.halfHeight;
    }

    // Exact fixed dt = 1/32 s (0x3d000000 @ 0x25e25c), gravity = (0, 0, -980.0f) @ 0x1b5650
    const float kFixedDt = 0.03125f;
    const float kGravDt2 = -980.0f * kFixedDt * kFixedDt; // -0.95703125 cm per step

    for (int ci = 0; ci < rig->nChains; ++ci) {
        const BL4CPSChainDef& c = rig->chains[ci];
        BL4CPSChainState& s = rig->st[ci];
        if (c.rootParentBone < 0 || c.rootParentBone >= m->nBones || c.nParticles <= 1) continue;

        // Compute world (pos, quat) of chain root bone = place * W_model[rootParentBone] * rootLocalMat (precomputed in Init!)
        float pM[12], pW[12], rootW[12];
        mat34_from_s32(pose->W[c.rootParentBone], pM);
        mat34_mul(placeF, pM, pW);
        mat34_mul(pW, c.rootLocalMat, rootW);

        float rootPos[3] = { rootW[3], rootW[7], rootW[11] };
        float rootR[9] = { rootW[0], rootW[1], rootW[2], rootW[4], rootW[5], rootW[6], rootW[8], rootW[9], rootW[10] };
        float rootQuat[4];
        m2q(rootR, rootQuat);

        // Compute kinematic particle targets ONLY (skip dead dynamic particles k >= nKP after frame 0!)
        s.tgtPos[0][0] = rootPos[0]; s.tgtPos[0][1] = rootPos[1]; s.tgtPos[0][2] = rootPos[2];
        const int nTgt = s.initialized ? c.nKP : c.nParticles;
        for (int k = 1; k < nTgt; ++k) {
            const float* lp = c.localPos[k];
            s.tgtPos[k][0] = rootPos[0] + rootR[0]*lp[0] + rootR[1]*lp[1] + rootR[2]*lp[2];
            s.tgtPos[k][1] = rootPos[1] + rootR[3]*lp[0] + rootR[4]*lp[1] + rootR[5]*lp[2];
            s.tgtPos[k][2] = rootPos[2] + rootR[6]*lp[0] + rootR[7]*lp[1] + rootR[8]*lp[2];
        }

        if (!s.initialized) {
            // Reset @ 0x25cc04
            for (int k = 0; k < c.nParticles; ++k) {
                for (int j = 0; j < 3; ++j) {
                    s.curPos[k][j] = s.prevPos[k][j] = s.tgtPos[k][j];
                }
            }
            for (int j = 0; j < 3; ++j) s.lastRootPos[j] = rootPos[j];
            for (int j = 0; j < 4; ++j) s.lastRootQuat[j] = rootQuat[j];
            s.accumSec = 0.0f;
            s.initialized = 1;
        } else {
            // SetRootPQ @ 0x25c678: discontinuity check on root / KPs
            float maxD2 = 0.0f;
            {
                float dx = rootPos[0] - s.lastRootPos[0];
                float dy = rootPos[1] - s.lastRootPos[1];
                float dz = rootPos[2] - s.lastRootPos[2];
                maxD2 = dx*dx + dy*dy + dz*dz;
            }
            for (int k = 1; k < c.nKP; ++k) {
                float dx = s.tgtPos[k][0] - s.curPos[k][0];
                float dy = s.tgtPos[k][1] - s.curPos[k][1];
                float dz = s.tgtPos[k][2] - s.curPos[k][2];
                float d2 = dx*dx + dy*dy + dz*dz;
                if (d2 > maxD2) maxD2 = d2;
            }
            if (maxD2 > c.discontSq * 4.0f) {
                // Large discontinuity (camera cut, round reset, huge animation snap): teleport rigidly with root delta
                float invLastQ[4] = { -s.lastRootQuat[0], -s.lastRootQuat[1], -s.lastRootQuat[2], s.lastRootQuat[3] };
                float dq[4]; qmul(rootQuat, invLastQ, dq);
                for (int k = c.nKP; k < c.nParticles; ++k) {
                    float rel[3] = { s.curPos[k][0] - s.lastRootPos[0], s.curPos[k][1] - s.lastRootPos[1], s.curPos[k][2] - s.lastRootPos[2] };
                    float rot[3]; rot_vec(dq, rel, rot);
                    s.curPos[k][0] = s.prevPos[k][0] = rootPos[0] + rot[0];
                    s.curPos[k][1] = s.prevPos[k][1] = rootPos[1] + rot[1];
                    s.curPos[k][2] = s.prevPos[k][2] = rootPos[2] + rot[2];
                }
            }
            for (int k = 0; k < c.nKP; ++k) {
                for (int j = 0; j < 3; ++j) s.curPos[k][j] = s.tgtPos[k][j];
            }
            for (int j = 0; j < 3; ++j) s.lastRootPos[j] = rootPos[j];
            for (int j = 0; j < 4; ++j) s.lastRootQuat[j] = rootQuat[j];
        }

        // Fixed-step Verlet integration + relaxation + body/floor collision
        s.accumSec += (float)dtMs * 0.001f;
        int steps = 0;
        while (s.accumSec >= kFixedDt && steps < 3) {
            s.accumSec -= kFixedDt;
            steps++;
            // Integrate @ 0x25ab58
            for (int k = 0; k < c.nKP; ++k) {
                for (int j = 0; j < 3; ++j) s.prevPos[k][j] = s.curPos[k][j];
            }
            for (int k = c.nKP; k < c.nParticles; ++k) {
                float cx = s.curPos[k][0], cy = s.curPos[k][1], cz = s.curPos[k][2];
                float vx = (cx - s.prevPos[k][0]) * c.dragFactor;
                float vy = (cy - s.prevPos[k][1]) * c.dragFactor;
                float vz = (cz - s.prevPos[k][2]) * c.dragFactor;
                s.prevPos[k][0] = cx;
                s.prevPos[k][1] = cy;
                s.prevPos[k][2] = cz;
                s.curPos[k][0] = cx + vx;
                s.curPos[k][1] = cy + vy;
                s.curPos[k][2] = cz + vz + kGravDt2;
            }
            relax_constraints(c, s);
            collide_particles(c, s, wGeoms, nWGeoms, floorZ);
            relax_constraints(c, s);
        }
        if (steps == 0) {
            relax_constraints(c, s);
            collide_particles(c, s, wGeoms, nWGeoms, floorZ);
        }

        // UpdateGD @ 0x25b368 -> CCurveGD::ComputeGD @ 0x2b6cc8
        float outPos[BL4_CPS_MAXPARTS][3];
        float outQuat[BL4_CPS_MAXPARTS][4];
        compute_curve_gd(c.nParticles, rootQuat, s.curPos, outPos, outQuat);

        // Write simulated world bone transforms directly into Q16 model space using pre-scaled invPlaceS (kills 120+ soft-float muls/chain!)
        for (int k = 0; k < c.nParticles; ++k) {
            int bi = c.boneIdx[k];
            if (bi < 0 || bi >= m->nBones) continue;
            float bR[9];
            q2m(outQuat[k], bR);
            const float px = outPos[k][0], py = outPos[k][1], pz = outPos[k][2];
            s32* dst = pose->W[bi];
            for (int r = 0; r < 3; ++r) {
                const float* ir = invPlaceS + r * 4;
                const float ir0 = ir[0], ir1 = ir[1], ir2 = ir[2];
                for (int col = 0; col < 3; ++col) {
                    float v = ir0*bR[col] + ir1*bR[3+col] + ir2*bR[6+col];
                    dst[r*4 + col] = (s32)(v >= 0.0f ? (v + 0.5f) : (v - 0.5f));
                }
                float vt = ir0*px + ir1*py + ir2*pz + ir[3];
                dst[r*4 + 3] = (s32)(vt >= 0.0f ? (vt + 0.5f) : (vt - 0.5f));
            }
        }
    }
}
