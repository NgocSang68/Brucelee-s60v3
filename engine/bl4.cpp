/* bl4.cpp - see bl4.h. Fixed-point only. */
#include "bl4.h"
#include "bl4_sin.h"
#include "bl4_tab.h"

#define NEAR16 (20<<16)      /* near plane 20 cm */
typedef s32 M34[12];

/* ------------------------------------------------------------ helpers */
static inline s32 mulf(s32 a, s32 b) { return (s32)(((s64)a * b) >> 16); }
#if defined(__GNUC__)
#define BL4_NOINLINE __attribute__((noinline))
#define BL4_FORCEINLINE __attribute__((always_inline)) inline
#if (__GNUC__ >= 8)
#define BL4_NOIPA __attribute__((noinline, noipa))
#else
#define BL4_NOIPA __attribute__((noinline))
#endif
#else
#define BL4_NOINLINE
#define BL4_FORCEINLINE inline
#define BL4_NOIPA
#endif
#if defined(__GNUC__) && !defined(__thumb__) && (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || defined(__ARM_ARCH_6Z__) || defined(__ARM_ARCH_6ZK__))
#define BL4_ARMV6 1
#define BL4_HOT      __attribute__((section(".text.hot")))
#define BL4_OPT_COLD __attribute__((optimize("Os"), noinline))
#else
#define BL4_ARMV6 0
#define BL4_HOT
#define BL4_OPT_COLD BL4_NOINLINE
#endif
#if defined(__GNUC__) && (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || defined(__ARM_ARCH_6Z__) || defined(__ARM_ARCH_6ZK__))
static inline int usat8(int x) { int r; __asm__("usat %0, #8, %1" : "=r"(r) : "r"(x)); return r; }
static inline int usat6(int x) { int r; __asm__("usat %0, #6, %1" : "=r"(r) : "r"(x)); return r; }
static inline int usat5(int x) { int r; __asm__("usat %0, #5, %1" : "=r"(r) : "r"(x)); return r; }
static inline int usat6_s12(int x) { int r; __asm__("usat %0, #6, %1, asr #12" : "=r"(r) : "r"(x)); return r; }
static inline int usat5_s12(int x) { int r; __asm__("usat %0, #5, %1, asr #12" : "=r"(r) : "r"(x)); return r; }
static inline int usat6_s2(int x)  { int r; __asm__("usat %0, #6, %1, asr #2"  : "=r"(r) : "r"(x)); return r; }
static inline int usat5_s3(int x)  { int r; __asm__("usat %0, #5, %1, asr #3"  : "=r"(r) : "r"(x)); return r; }
static inline s32 smulwb(s32 a, s32 b) { s32 r; __asm__("smulwb %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 smulwt(s32 a, s32 b) { s32 r; __asm__("smulwt %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 smlawb(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlawb %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smlawt(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlawt %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smulbb(s32 a, s32 b) { s32 r; __asm__("smulbb %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 smulbt(s32 a, s32 b) { s32 r; __asm__("smulbt %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 smlabb(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlabb %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smlabt(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlabt %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smlatb(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlatb %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smlatt(s32 acc, s32 a, s32 b) { s32 r; __asm__("smlatt %0, %1, %2, %3" : "=r"(r) : "r"(a), "r"(b), "r"(acc)); return r; }
static inline s32 smmul(s32 a, s32 b) { s32 r; __asm__("smmul %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 ssub16(s32 a, s32 b) { s32 r; __asm__("ssub16 %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
static inline s32 smusdx(s32 a, s32 b) { s32 r; __asm__("smusdx %0, %1, %2" : "=r"(r) : "r"(a), "r"(b)); return r; }
#else
static inline int usat8(int x) { return x < 0 ? 0 : (x > 255 ? 255 : x); }
static inline int usat6(int x) { return x < 0 ? 0 : (x > 63 ? 63 : x); }
static inline int usat5(int x) { return x < 0 ? 0 : (x > 31 ? 31 : x); }
static inline int usat6_s12(int x) { int v = x >> 12; return v < 0 ? 0 : (v > 63 ? 63 : v); }
static inline int usat5_s12(int x) { int v = x >> 12; return v < 0 ? 0 : (v > 31 ? 31 : v); }
static inline int usat6_s2(int x)  { int v = x >> 2;  return v < 0 ? 0 : (v > 63 ? 63 : v); }
static inline int usat5_s3(int x)  { int v = x >> 3;  return v < 0 ? 0 : (v > 31 ? 31 : v); }
static inline s32 smulwb(s32 a, s32 b) { return (s32)(((s64)a * (s16)b) >> 16); }
static inline s32 smulwt(s32 a, s32 b) { return (s32)(((s64)a * (s16)(b >> 16)) >> 16); }
static inline s32 smlawb(s32 acc, s32 a, s32 b) { return acc + (s32)(((s64)a * (s16)b) >> 16); }
static inline s32 smlawt(s32 acc, s32 a, s32 b) { return acc + (s32)(((s64)a * (s16)(b >> 16)) >> 16); }
static inline s32 smulbb(s32 a, s32 b) { return (s32)(s16)a * (s32)(s16)b; }
static inline s32 smulbt(s32 a, s32 b) { return (s32)(s16)a * (s32)(s16)(b >> 16); }
static inline s32 smlabb(s32 acc, s32 a, s32 b) { return acc + (s32)(s16)a * (s32)(s16)b; }
static inline s32 smlabt(s32 acc, s32 a, s32 b) { return acc + (s32)(s16)a * (s32)(s16)(b >> 16); }
static inline s32 smlatb(s32 acc, s32 a, s32 b) { return acc + (s32)(s16)(a >> 16) * (s32)(s16)b; }
static inline s32 smlatt(s32 acc, s32 a, s32 b) { return acc + (s32)(s16)(a >> 16) * (s32)(s16)(b >> 16); }
static inline s32 smmul(s32 a, s32 b) { return (s32)(((s64)a * b) >> 32); }
static inline s32 ssub16(s32 a, s32 b) {
    s32 lo = ((s32)(s16)a - (s32)(s16)b) & 0xFFFF;
    s32 hi = ((s32)(s16)(a >> 16) - (s32)(s16)(b >> 16)) << 16;
    return lo | hi;
}
static inline s32 smusdx(s32 a, s32 b) {
    return (s32)(s16)a * (s32)(s16)(b >> 16) - (s32)(s16)(a >> 16) * (s32)(s16)b;
}
#endif
/* Exact 32-byte (1 ARM1176 L1D cache line!) packed Q15/Q14 3x4 matrix (v0.39.0: -33% L1D, 5 loads vs 9, 0 cache splits!) */
struct M34Q15 { s32 rp[5]; s32 t[3]; };
static inline s32 clamp15(s32 v) { s32 q = (v + 1) >> 1; return q > 32767 ? 32767 : (q < -32767 ? -32767 : q); }
static inline s32 clamp16s(s32 v) { return v > 32767 ? 32767 : (v < -32767 ? -32767 : v); }
static inline s32 pack2s16(s32 lo, s32 hi) { return (lo & 0xFFFF) | (hi << 16); }
static inline void packM34Q15(const s32* m, M34Q15* q) {
    q->rp[0] = pack2s16(clamp15(m[0]), clamp15(m[1]));
    q->rp[1] = pack2s16(clamp15(m[2]), clamp15(m[4]));
    q->rp[2] = pack2s16(clamp15(m[5]), clamp15(m[6]));
    q->rp[3] = pack2s16(clamp15(m[8]), clamp15(m[9]));
    q->rp[4] = clamp15(m[10]);
    q->t[0] = m[3]; q->t[1] = m[7]; q->t[2] = m[11];
}
static inline void packM34Q14(const s32* m, M34Q15* q) {
    q->rp[0] = pack2s16(clamp16s(m[0] >> 2), clamp16s(m[1] >> 2));
    q->rp[1] = pack2s16(clamp16s(m[2] >> 2), clamp16s(m[4] >> 2));
    q->rp[2] = pack2s16(clamp16s(m[5] >> 2), clamp16s(m[6] >> 2));
    q->rp[3] = pack2s16(clamp16s(m[8] >> 2), clamp16s(m[9] >> 2));
    q->rp[4] = clamp16s(m[10] >> 2);
    q->t[0] = m[3]; q->t[1] = m[7]; q->t[2] = m[11];
}
/* Character local pos (|p| <= 3.35e7): 5 loads + 9x 1-cycle DSP SMULW/SMLAW, 1 cache line, ZERO overflow */
static inline void xformChar32(const M34Q15* q, s32 px, s32 py, s32 pz, s32 out[3]) {
    const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
    out[0] = (smlawb(smlawt(smulwb(px, p0), py, p0), pz, p1) << 1) + q->t[0];
    out[1] = (smlawt(smlawb(smulwt(px, p1), py, p2), pz, p2) << 1) + q->t[1];
    out[2] = (smlawb(smlawt(smulwb(px, p3), py, p3), pz, p4) << 1) + q->t[2];
}
/* Static arena world pos (|p| < 9000 cm => |p>>1| < 2.95e8): 5 loads + 9x 1-cycle DSP SMULW/SMLAW, ZERO overflow */
static inline void xformScene32(const M34Q15* q, s32 px, s32 py, s32 pz, s32 out[3]) {
    const s32 x1 = px >> 1, y1 = py >> 1, z1 = pz >> 1;
    const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
    out[0] = (smlawb(smlawt(smulwb(x1, p0), y1, p0), z1, p1) << 2) + q->t[0];
    out[1] = (smlawt(smlawb(smulwt(x1, p1), y1, p2), z1, p2) << 2) + q->t[1];
    out[2] = (smlawb(smlawt(smulwb(x1, p3), y1, p3), z1, p4) << 2) + q->t[2];
}
static inline u32 rgb565_to_888(u16 p) {
    u32 x = (((u32)p & 0xF800u) << 8) | (((u32)p & 0x07E0u) << 5) | (((u32)p & 0x001Fu) << 3);
    return x | ((x >> 5) & 0x00070007u) | ((x >> 6) & 0x00000300u);
}
static inline u16 rgb888_to_565(u32 p) {
    return (u16)(((p >> 8) & 0xF800u) | ((p >> 5) & 0x07E0u) | ((p >> 3) & 0x001Fu));
}
static inline u16 rgb_to_565(int r, int g, int b) {
    return (u16)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}
/* 4x4 tile index (32 bytes = 1 ARM11 L1 cache line per 4x4 RGB565 block). Requires w>=4, h>=4 (lw>=2, lh>=2). */
static inline int tile4x4_idx(int x, int y, int lw) {
    return ((y & ~3) << lw) | ((x & ~3) << 2) | ((y & 3) << 2) | (x & 3);
}
/* Zero-LUT ARMv6 inline 4x4 tile indices & pre-scaled byte offsets directly from 0.32 wrapped UV.
 * Every mask is a valid ARMv6 8-bit rotated immediate -> 0 literal pools, 2 scratch regs, 0 lsl #1 / lsl #3! */
static inline u32 tile4x4_uv128(u32 uu, u32 vv) {
    return ((vv >> 18) & 0x3E00u) | ((uu >> 23) & 0x01F0u) | ((vv >> 23) & 0x000Cu) | ((uu >> 25) & 0x0003u);
}
static inline u32 tile4x4_uv256(u32 uu, u32 vv) {
    return ((vv >> 16) & 0xFC00u) | ((uu >> 22) & 0x03F0u) | ((vv >> 22) & 0x000Cu) | ((uu >> 24) & 0x0003u);
}
static inline u32 tile4x4_uv512(u32 uu, u32 vv) {
    return ((vv >> 14) & 0x0003F800u) | ((uu >> 21) & 0x000007F0u) | ((vv >> 21) & 0x0000000Cu) | ((uu >> 23) & 0x00000003u);
}
/* 8-instruction byte-offset helpers (RGB565: *2, Lit8B: *8, Lin128 RGB565: *2) -> zero extra shift before ldrh/ldr!
 * ARMv6 inline asm preserves barrel-shifted ORR fusion (8 insns vs GCC's 11, 4 insns vs 5 for lin128 -> -3 cycles/px!). */
#if defined(__GNUC__) && (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || defined(__ARM_ARCH_6Z__) || defined(__ARM_ARCH_6ZK__))
static inline u32 tile4x4_off128(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xF8000000\n\t"
        "and %1, %2, #0xF8000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "and %1, %3, #0x06000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "and %1, %2, #0x06000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "lsr %0, %0, #17"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off256(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFC000000\n\t"
        "and %1, %2, #0xFC000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %3, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %2, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #8\n\t"
        "lsr %0, %0, #15"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off512(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFE000000\n\t"
        "and %1, %2, #0xFE000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "and %1, %3, #0x01800000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "and %1, %2, #0x01800000\n\t"
        "orr %0, %0, %1, lsr #9\n\t"
        "lsr %0, %0, #13"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off1024(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFF000000\n\t"
        "and %1, %2, #0xFF000000\n\t"
        "orr %0, %0, %1, lsr #8\n\t"
        "and %1, %3, #0x00C00000\n\t"
        "orr %0, %0, %1, lsr #8\n\t"
        "and %1, %2, #0x00C00000\n\t"
        "orr %0, %0, %1, lsr #10\n\t"
        "lsr %0, %0, #11"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off128_8b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xF8000000\n\t"
        "and %1, %2, #0xF8000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "and %1, %3, #0x06000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "and %1, %2, #0x06000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "lsr %0, %0, #15"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off256_8b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFC000000\n\t"
        "and %1, %2, #0xFC000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %3, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %2, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #8\n\t"
        "lsr %0, %0, #13"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin128_off(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFE000000\n\t"
        "and %1, %2, #0xFE000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "lsr %0, %0, #17"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin64_off(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFC000000\n\t"
        "and %1, %2, #0xFC000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "lsr %0, %0, #19"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin32_off(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xF8000000\n\t"
        "and %1, %2, #0xF8000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "lsr %0, %0, #21"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin16_off(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xF0000000\n\t"
        "and %1, %2, #0xF0000000\n\t"
        "orr %0, %0, %1, lsr #4\n\t"
        "lsr %0, %0, #23"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin128_off_4b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFE000000\n\t"
        "and %1, %2, #0xFE000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "lsr %0, %0, #16"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin64_off_4b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFC000000\n\t"
        "and %1, %2, #0xFC000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "lsr %0, %0, #18"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 lin32_off_4b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xF8000000\n\t"
        "and %1, %2, #0xF8000000\n\t"
        "orr %0, %0, %1, lsr #5\n\t"
        "lsr %0, %0, #20"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off256_4b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFC000000\n\t"
        "and %1, %2, #0xFC000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %3, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #6\n\t"
        "and %1, %2, #0x03000000\n\t"
        "orr %0, %0, %1, lsr #8\n\t"
        "lsr %0, %0, #14"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
static inline u32 tile4x4_off512_4b(u32 uu, u32 vv) {
    u32 r, t;
    __asm__(
        "and %0, %3, #0xFE000000\n\t"
        "and %1, %2, #0xFE000000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "and %1, %3, #0x01800000\n\t"
        "orr %0, %0, %1, lsr #7\n\t"
        "and %1, %2, #0x01800000\n\t"
        "orr %0, %0, %1, lsr #9\n\t"
        "lsr %0, %0, #12"
        : "=&r"(r), "=&r"(t) : "r"(uu), "r"(vv));
    return r;
}
#else
static inline u32 tile4x4_off128(u32 uu, u32 vv) {
    return ((vv & 0xF8000000u) | ((uu & 0xF8000000u) >> 5) | ((vv & 0x06000000u) >> 5) | ((uu & 0x06000000u) >> 7)) >> 17;
}
static inline u32 tile4x4_off256(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6) | ((vv & 0x03000000u) >> 6) | ((uu & 0x03000000u) >> 8)) >> 15;
}
static inline u32 tile4x4_off512(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7) | ((vv & 0x01800000u) >> 7) | ((uu & 0x01800000u) >> 9)) >> 13;
}
static inline u32 tile4x4_off1024(u32 uu, u32 vv) {
    return ((vv & 0xFF000000u) | ((uu & 0xFF000000u) >> 8) | ((vv & 0x00C00000u) >> 8) | ((uu & 0x00C00000u) >> 10)) >> 11;
}
static inline u32 tile4x4_off128_8b(u32 uu, u32 vv) {
    return ((vv & 0xF8000000u) | ((uu & 0xF8000000u) >> 5) | ((vv & 0x06000000u) >> 5) | ((uu & 0x06000000u) >> 7)) >> 15;
}
static inline u32 tile4x4_off256_8b(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6) | ((vv & 0x03000000u) >> 6) | ((uu & 0x03000000u) >> 8)) >> 13;
}
static inline u32 lin128_off(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7)) >> 17;
}
static inline u32 lin64_off(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6)) >> 19;
}
static inline u32 lin32_off(u32 uu, u32 vv) {
    return ((vv & 0xF8000000u) | ((uu & 0xF8000000u) >> 5)) >> 21;
}
static inline u32 lin16_off(u32 uu, u32 vv) {
    return ((vv & 0xF0000000u) | ((uu & 0xF0000000u) >> 4)) >> 23;
}
static inline u32 lin128_off_4b(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7)) >> 16;
}
static inline u32 lin64_off_4b(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6)) >> 18;
}
static inline u32 lin32_off_4b(u32 uu, u32 vv) {
    return ((vv & 0xF8000000u) | ((uu & 0xF8000000u) >> 5)) >> 20;
}
static inline u32 tile4x4_off256_4b(u32 uu, u32 vv) {
    return ((vv & 0xFC000000u) | ((uu & 0xFC000000u) >> 6) | ((vv & 0x03000000u) >> 6) | ((uu & 0x03000000u) >> 8)) >> 14;
}
static inline u32 tile4x4_off512_4b(u32 uu, u32 vv) {
    return ((vv & 0xFE000000u) | ((uu & 0xFE000000u) >> 7) | ((vv & 0x01800000u) >> 7) | ((uu & 0x01800000u) >> 9)) >> 12;
}
#endif
static inline u32 unpackAlphaPK(u32 pk) {
    u32 a5 = pk >> 27;
    u32 a8 = (a5 << 3) | (a5 >> 2);
    u32 s32v = pk & 0x07E0F81Fu;
    return (a8 << 24) | rgb565_to_888((u16)(s32v | (s32v >> 16)));
}
/* 3-channel packed RGB565 bilinear (f5 = 0..31, pre-rounded): direct full 8-bit RGB888 output (no 565 re-quantization)! */
static inline u32 bilerp565_to_888(u16 c00, u16 c10, u16 c01, u16 c11, u32 fx5, u32 fy5) {
    u32 ifx = 32u - fx5, ify = 32u - fy5;
    u32 p00 = ((u32)c00 | ((u32)c00 << 16)) & 0x07E0F81Fu;
    u32 p10 = ((u32)c10 | ((u32)c10 << 16)) & 0x07E0F81Fu;
    u32 p01 = ((u32)c01 | ((u32)c01 << 16)) & 0x07E0F81Fu;
    u32 p11 = ((u32)c11 | ((u32)c11 << 16)) & 0x07E0F81Fu;
    u32 t0 = ((p00 * ifx + p10 * fx5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
    u32 t1 = ((p01 * ifx + p11 * fx5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
    u32 m  = t0 * ify + t1 * fy5;
    u32 rgb = ((m << 3) & 0x00FF0000u) | ((m >> 16) & 0x0000FF00u) | ((m >> 2) & 0x000000FFu);
    return rgb + ((rgb >> 5) & 0x00070007u) + ((rgb >> 6) & 0x00000300u);
}
static inline u16 bilerp565_to_565(u16 c00, u16 c10, u16 c01, u16 c11, u32 fx5, u32 fy5) {
    u32 ifx = 32u - fx5, ify = 32u - fy5;
    u32 p00 = ((u32)c00 | ((u32)c00 << 16)) & 0x07E0F81Fu;
    u32 p10 = ((u32)c10 | ((u32)c10 << 16)) & 0x07E0F81Fu;
    u32 p01 = ((u32)c01 | ((u32)c01 << 16)) & 0x07E0F81Fu;
    u32 p11 = ((u32)c11 | ((u32)c11 << 16)) & 0x07E0F81Fu;
    u32 t0 = ((p00 * ifx + p10 * fx5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
    u32 t1 = ((p01 * ifx + p11 * fx5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
    u32 m  = ((t0 * ify + t1 * fy5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
    return (u16)(m | (m >> 16));
}
static u32 udiv64(u64 n, u32 d) {                 /* floor(n/d), result assumed < 2^32 ; own loop, no libgcc 64-bit div */
    if (!(n >> 32)) return (u32)n / d;
    u64 r = 0; u32 q = 0;
    for (int i = 63; i >= 0; --i) {
        r = (r << 1) | ((n >> i) & 1);
        if (r >= d) { r -= d; if (i < 32) q |= 1u << i; else return 0xFFFFFFFFu; }
    }
    return q;
}
static s32 sdiv64(s64 n, s32 d) {                 /* n/d (truncating) */
    int neg = 0; if (n < 0) { n = -n; neg ^= 1; } if (d < 0) { d = -d; neg ^= 1; }
    s32 q = (s32)udiv64((u64)n, (u32)d); return neg ? -q : q;
}
static u32 isqrt32(u32 x) { u32 r = 0, b = 1u << 30; while (b > x) b >>= 2;
    while (b) { if (x >= r + b) { x -= r + b; r = (r >> 1) + b; } else r >>= 1; b >>= 2; } return r; }
#if defined(__GNUC__)
static inline int clz32(u32 x) { return x ? __builtin_clz(x) : 32; }            /* single CLZ instruction on ARMv5+ */
#else
static int clz32(u32 x) { if (!x) return 32; int n = 0;
    if (!(x & 0xFFFF0000u)) { n += 16; x <<= 16; } if (!(x & 0xFF000000u)) { n += 8; x <<= 8; } if (!(x & 0xF0000000u)) { n += 4; x <<= 4; }
    if (!(x & 0xC0000000u)) { n += 2; x <<= 2; } if (!(x & 0x80000000u)) { n += 1; } return n; }
#endif
/* r ~= 2^61 / d for d in [2^31, 2^32) (MSB-normalised) via 64-entry table + 2 Newton steps (no division) */
static u32 g_rcpTab[64]; static u32 g_rcpTabF[256]; static u32 g_spanRcp[321]; static u32 g_rcp4[512]; static s16 g_normLut[256]; static u8 g_specSmall[12 * 64]; static int g_rcpInit = 0;
static void rcpInit() {
    for (int i = 0; i < 64; ++i) { u64 d = ((u64)(64 + i) << 25) + (1u << 24); g_rcpTab[i] = (u32)(((u64)1 << 61) / d); }
    for (int i = 0; i < 256; ++i) { u64 d = ((u64)(256 + i) << 23) + (1u << 22); g_rcpTabF[i] = (u32)(((u64)1 << 61) / d); }
    g_spanRcp[0] = 0;
    for (int i = 1; i <= 320; ++i) g_spanRcp[i] = (u32)(((1u << 24) + (u32)(i >> 1)) / (u32)i);
    g_rcp4[0] = 0;
    for (int i = 1; i < 512; ++i) g_rcp4[i] = (u32)(((1u << 30) + (u32)(i >> 1)) / (u32)i);
    for (int i = 0; i < 256; ++i) g_normLut[i] = (s16)(((i * 2 - 255) * 257) >> 8);
    /* 768-byte L1D-resident specular LUT (32x smaller than 24KB BL4_SPEC -> zero E72 L1D thrash, >46 dB PSNR!) */
    for (int gr = 0; gr < 12; ++gr) {
        int gl = gr * 8 + 4; if (gl >= BL4_SPEC_ROWS) gl = BL4_SPEC_ROWS - 1;
        for (int nr = 0; nr < 64; ++nr) {
            int nh = nr * 4 + 2; if (nh > 255) nh = 255;
            g_specSmall[gr * 64 + nr] = BL4_SPEC[gl * 256 + nh];
        }
    }
    g_rcpInit = 1;
}
static inline s32 rcpSpan(s32 a, int n) {
    return (s32)(((s64)a * (s64)(s32)g_spanRcp[n]) >> 24);
}
static inline s64 rcpSpan40(s32 a, int n) {
    return (s64)a * (s64)(s32)g_spanRcp[n];
}
static BL4_NOINLINE u32 rcp61(u32 d) {
    u32 r = g_rcpTab[(d >> 25) - 64];
    for (int it = 0; it < 2; ++it) { s64 e = ((s64)1 << 62) - (s64)d * r; r = (u32)(((s64)r * (e >> 31)) >> 30); }
    return r;
}
/* FAST reciprocal: 256-entry table + 1 Newton step, ~17 correct bits (enough for uv, 1/z, unit vectors); rcp61 (2 steps, ~24 bits) is kept for triangle setup */
static BL4_FORCEINLINE u32 rcp61f(u32 d) {
    u32 r = g_rcpTabF[(d >> 23) - 256];
    u64 e = ((u64)1 << 62) - (u64)d * r;
    return (u32)(((u64)r * (u32)(e >> 31)) >> 30);
}
/* n/d in 16.16 (= n*65536/d) without any division: normalise |d| to [2^31,2^32), reciprocal via rcp61f. d != 0 */
static BL4_NOINLINE s32 ratio16(s32 n, s32 d) {
    int neg = 0; u32 un = (u32)n, ud = (u32)d;
    if (n < 0) { un = (u32)(-n); neg ^= 1; } if (d < 0) { ud = (u32)(-d); neg ^= 1; }
    if (!ud) return 0;
    int lz = clz32(ud); u32 r = rcp61f(ud << lz);
    s64 v = ((s64)un * r) >> (45 - lz);
    return neg ? -(s32)v : (s32)v;
}
/* 64-bit safe 16.16 ratio for huge arena frustum-clipping spans (e.g. 24,000 cm Harbour sea water; 0 __aeabi_ldivmod!) */
static BL4_NOINLINE s32 ratio16_64(s64 n, s64 d) {
    int neg = 0; u64 un, ud;
    if (n < 0) { un = (u64)(-n); neg ^= 1; } else un = (u64)n;
    if (d < 0) { ud = (u64)(-d); neg ^= 1; } else ud = (u64)d;
    if (!ud) return 0;
    while ((un | ud) > 0x7FFFFFFFull) { un >>= 1; ud >>= 1; }
    if (!ud) return neg ? -0x7FFFFFFF : 0x7FFFFFFF;
    int lz = clz32((u32)ud); u32 r = rcp61f((u32)ud << lz);
    s64 v = ((s64)un * r) >> (45 - lz);
    return neg ? -(s32)v : (s32)v;
}
/* Tiny leaf for tall edges (dy4 >= 512, >32px tall): promoted back to BL4_HOT in v0.46.0 with 2.4KB spare L1I! */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) BL4_HOT s32 edgeSlope4Big(s32 dx4, s32 dy4) __asm__("bl4_edge_slope4_big");
#endif
static BL4_NOIPA BL4_HOT s32 edgeSlope4Big(s32 dx4, s32 dy4) {
    const u32 ud = (u32)dy4;
    const int lz = clz32(ud);
    const s32 rq = (s32)rcp61f(ud << lz);
    return (s32)(((s64)dx4 * (s64)rq) >> (45 - lz));
}
/* Lean inline edge slope dx/dy in 16.16 for sorted 28.4 vertices (v0.42.0):
 * dy4 in 1..511 (<=32px, ~85% of tris) -> 1 SMULL via g_rcp4 (4 insns); dy4 >= 512 -> 72B BL4_HOT leaf edgeSlope4Big! */
static inline s32 edgeSlope4(s32 dx4, s32 dy4) {
    if (dy4 <= 0) return 0;
    if (__builtin_expect(dy4 < 512, 1)) return (s32)(((s64)dx4 * (s64)(s32)g_rcp4[dy4]) >> 14);
    return edgeSlope4Big(dx4, dy4);
}
static inline s32 edgeSlope16(s32 dx, s32 dy) {
    if (dy <= 0) return 0;
    u32 dy4 = (u32)(dy >> 12);
    if (dy4 > 0u && dy4 < 512u && (((dx | dy) & 0xFFF) == 0))
        return (s32)(((s64)(dx >> 12) * (s64)(s32)g_rcp4[dy4]) >> 14);
    return ratio16(dx, dy);
}
static int bitlen64(u64 x) { u32 hi = (u32)(x >> 32); return hi ? 64 - clz32(hi) : 32 - clz32((u32)x); }
/* log2(x)*16 for x>0 (linear-mantissa + 16-entry correction) */
static int ilog2q4(u64 x) {
    static const unsigned char T[17] = {0,1,3,4,6,7,9,10,11,13,14,15,16,17,18,19,20}; /* log2(1+i/16)*16 rounded .. */
    if (!x) return -1000; int n = bitlen64(x) - 1; u32 f = (n >= 4) ? (u32)((x >> (n - 4)) & 15) : (u32)((x << (4 - n)) & 15);
    return n * 16 + T[f];
}
int BL4_Sin(int a) { return bl_sintab[a & 1023]; }
int BL4_Cos(int a) { return bl_sintab[(a + 256) & 1023]; }

void BL4_MatMul(const s32* a, const s32* b, s32* o) {
    s32 t[12];
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c)
            t[r*4+c] = (s32)(((s64)a[r*4]*b[c] + (s64)a[r*4+1]*b[4+c] + (s64)a[r*4+2]*b[8+c]) >> 16);
        t[r*4+3] = (s32)(((s64)a[r*4]*b[3] + (s64)a[r*4+1]*b[7] + (s64)a[r*4+2]*b[11]) >> 16) + a[r*4+3];
    }
    for (int i = 0; i < 12; ++i) o[i] = t[i];
}
/* 100% bit-exact yaw-matrix multiply (place = {c,-s,0,tx; s,c,0,ty; 0,0,65536,tz} -> 16 muls vs 36, 0 muls on row 2!) */
static inline void matMulYaw(const s32* y, const s32* b, s32* o) {
    const s64 c = y[0], ms = y[1], s = y[4], c1 = y[5];
    for (int j = 0; j < 3; ++j) {
        const s64 b0 = b[j], b1 = b[4 + j];
        o[j]     = (s32)((c * b0 + ms * b1) >> 16);
        o[4 + j] = (s32)((s * b0 + c1 * b1) >> 16);
        o[8 + j] = b[8 + j];
    }
    const s64 bt0 = b[3], bt1 = b[7];
    o[3]  = (s32)((c * bt0 + ms * bt1) >> 16) + y[3];
    o[7]  = (s32)((s * bt0 + c1 * bt1) >> 16) + y[7];
    o[11] = b[11] + y[11];
}
/* 1-cycle ARMv6 DSP camM * boneSW -> packed 32B M34Q15 (27x SMULW/SMLAW vs 36x 5-cycle 64-bit SMULL + packM34Q15!) */
static inline void matMulCamBoneQ15(const M34Q15* camMQ, const s32* camM, const s32* sm, M34Q15* outQ) {
    const s32 t0 = sm[3], t1 = sm[7], t2 = sm[11];
    if ((u32)(t0 + (1 << 28)) < (1u << 29) && (u32)(t1 + (1 << 28)) < (1u << 29) && (u32)(t2 + (1 << 28)) < (1u << 29)) {
        const s32 p0 = camMQ->rp[0], p1 = camMQ->rp[1], p2 = camMQ->rp[2], p3 = camMQ->rp[3], p4 = camMQ->rp[4];
        const s32 r00 = clamp16s(smlawb(smlawt(smulwb(sm[0], p0), sm[4], p0), sm[8],  p1));
        const s32 r01 = clamp16s(smlawb(smlawt(smulwb(sm[1], p0), sm[5], p0), sm[9],  p1));
        const s32 r02 = clamp16s(smlawb(smlawt(smulwb(sm[2], p0), sm[6], p0), sm[10], p1));
        const s32 r10 = clamp16s(smlawt(smlawb(smulwt(sm[0], p1), sm[4], p2), sm[8],  p2));
        const s32 r11 = clamp16s(smlawt(smlawb(smulwt(sm[1], p1), sm[5], p2), sm[9],  p2));
        const s32 r12 = clamp16s(smlawt(smlawb(smulwt(sm[2], p1), sm[6], p2), sm[10], p2));
        const s32 r20 = clamp16s(smlawb(smlawt(smulwb(sm[0], p3), sm[4], p3), sm[8],  p4));
        const s32 r21 = clamp16s(smlawb(smlawt(smulwb(sm[1], p3), sm[5], p3), sm[9],  p4));
        const s32 r22 = clamp16s(smlawb(smlawt(smulwb(sm[2], p3), sm[6], p3), sm[10], p4));
        outQ->rp[0] = pack2s16(r00, r01);
        outQ->rp[1] = pack2s16(r02, r10);
        outQ->rp[2] = pack2s16(r11, r12);
        outQ->rp[3] = pack2s16(r20, r21);
        outQ->rp[4] = r22;
        const s32 x1 = t0 >> 1, y1 = t1 >> 1, z1 = t2 >> 1;
        outQ->t[0] = (smlawb(smlawt(smulwb(x1, p0), y1, p0), z1, p1) << 2) + camMQ->t[0];
        outQ->t[1] = (smlawt(smlawb(smulwt(x1, p1), y1, p2), z1, p2) << 2) + camMQ->t[1];
        outQ->t[2] = (smlawb(smlawt(smulwb(x1, p3), y1, p3), z1, p4) << 2) + camMQ->t[2];
        return;
    }
    M34 cbm; BL4_MatMul(camM, sm, cbm); packM34Q15(cbm, outQ);
}
void BL4_MatYaw(s32* m, int yaw, s32 tx, s32 ty, s32 tz) {
    s32 s = BL4_Sin(yaw), c = BL4_Cos(yaw);
    m[0]=c; m[1]=-s; m[2]=0; m[3]=tx;  m[4]=s; m[5]=c; m[6]=0; m[7]=ty;  m[8]=0; m[9]=0; m[10]=65536; m[11]=tz;
}
static void normalize16(s32* v) {                  /* 16.16 vector -> unit (1.0 = 65536); rsqrt table + 1 Newton step, no loops, no division */
    s64 l2 = (s64)v[0]*v[0] + (s64)v[1]*v[1] + (s64)v[2]*v[2];
    if (l2 < 16) { v[0] = v[1] = 0; v[2] = 65536; return; }
    u32 hi = (u32)(l2 >> 32); int e = hi ? 64 - clz32(hi) : 32 - clz32((u32)l2);       /* bit length 5..64 */
    int s0 = e - 32, s = s0 + (s0 & 1);                                                 /* even shift: m = l2 >> s in [2^30, 2^32) */
    u32 m = s >= 0 ? (u32)(l2 >> s) : (u32)(l2 << (-s));
    u32 R0 = BL4_RSQ[(m >> 24) - 64];                                                   /* ~ 2^46 / sqrt(m) */
    s64 u = ((s64)m * R0) >> 32, w = u * (s64)R0;                                        /* w ~ 2^60 * (m * r0^2) */
    u32 f = (u32)(((s64)3 << 60) - w >> 31);                                             /* (3 - m r0^2)/2 in Q30 */
    u32 R1 = (u32)(((s64)R0 * f) >> 30);                                                 /* 1/sqrt(m) * 2^46 */
    int sh = 30 + (s >> 1);                                                              /* c/|v| *65536 = (c*R1) >> (30 + s/2) */
    v[0] = (s32)(((s64)v[0] * R1) >> sh); v[1] = (s32)(((s64)v[1] * R1) >> sh); v[2] = (s32)(((s64)v[2] * R1) >> sh);
}
void BL4_CamLookAt(BL4Cam* c, const s32 eye[3], const s32 tgt[3], int foc) {
    s32 f[3] = { tgt[0]-eye[0], tgt[1]-eye[1], tgt[2]-eye[2] }; normalize16(f);
    s32 r[3] = { f[1], -f[0], 0 };   /* f x (0,0,1) */
    if ((s64)r[0]*r[0] + (s64)r[1]*r[1] < 64) { r[0] = 65536; r[1] = 0; r[2] = 0; } /* guard near-vertical camera look */
    else normalize16(r);
    s32 u[3] = { (s32)(((s64)r[1]*f[2] - (s64)r[2]*f[1]) >> 16), (s32)(((s64)r[2]*f[0] - (s64)r[0]*f[2]) >> 16), (s32)(((s64)r[0]*f[1] - (s64)r[1]*f[0]) >> 16) };
    normalize16(u);
    for (int i = 0; i < 3; ++i) { c->eye[i] = eye[i]; c->rot[i] = r[i]; c->rot[3+i] = u[i]; c->rot[6+i] = f[i]; }
    c->foc = foc; c->cx = (BL4_SW/2) << 16; c->cy = (BL4_SH/2) << 16;
}
void BL4_CamLookAtUp(BL4Cam* c, const s32 eye[3], const s32 tgt[3], const s32 up[3], int foc) {
    s32 f[3] = { tgt[0]-eye[0], tgt[1]-eye[1], tgt[2]-eye[2] }; normalize16(f);
    s32 r[3] = {
        (s32)(((s64)f[1]*up[2] - (s64)f[2]*up[1]) >> 16),
        (s32)(((s64)f[2]*up[0] - (s64)f[0]*up[2]) >> 16),
        (s32)(((s64)f[0]*up[1] - (s64)f[1]*up[0]) >> 16)
    };
    if ((s64)r[0]*r[0] + (s64)r[1]*r[1] + (s64)r[2]*r[2] < 64) {
        r[0] = f[1]; r[1] = -f[0]; r[2] = 0;
        if ((s64)r[0]*r[0] + (s64)r[1]*r[1] < 64) { r[0] = 65536; r[1] = 0; r[2] = 0; }
        else normalize16(r);
    } else normalize16(r);
    s32 u[3] = {
        (s32)(((s64)r[1]*f[2] - (s64)r[2]*f[1]) >> 16),
        (s32)(((s64)r[2]*f[0] - (s64)r[0]*f[2]) >> 16),
        (s32)(((s64)r[0]*f[1] - (s64)r[1]*f[0]) >> 16)
    };
    normalize16(u);
    for (int i = 0; i < 3; ++i) { c->eye[i] = eye[i]; c->rot[i] = r[i]; c->rot[3+i] = u[i]; c->rot[6+i] = f[i]; }
    c->foc = foc; c->cx = (BL4_SW/2) << 16; c->cy = (BL4_SH/2) << 16;
}

/* ------------------------------------------------------------ model */
static u32 rd32(const u8* p) { return (u32)p[0] | ((u32)p[1]<<8) | ((u32)p[2]<<16) | ((u32)p[3]<<24); }
static int ilog2i(int v) { int n = 0; while ((1 << n) < v) ++n; return n; }
/* Fast 2-cycle CLZ mip-level helper: exact to 1/16th mip level, zero 64-bit muls, zero ilog2q4! */
static const u8 g_lodMul[16] = { 128, 134, 140, 146, 152, 159, 166, 174, 181, 189, 198, 207, 216, 225, 235, 246 };
static inline int fastMipClz(s32 dux, s32 duy, s32 dvx, s32 dvy, int lw, int lh, int nlev, int lodBias) {
    u32 adx = (u32)(dux < 0 ? -dux : dux), ady = (u32)(duy < 0 ? -duy : duy);
    u32 bdx = (u32)(dvx < 0 ? -dvx : dvx), bdy = (u32)(dvy < 0 ? -dvy : dvy);
    int shU = 10 - lw; if (shU < 0) shU = 0;
    int shV = 10 - lh; if (shV < 0) shV = 0;
    u32 tx_x = adx >> shU, tx_y = ady >> shU;
    u32 ty_x = bdx >> shV, ty_y = bdy >> shV;
    u32 mx = (tx_x > ty_x) ? (tx_x + (ty_x >> 1)) : (ty_x + (tx_x >> 1));
    u32 my = (tx_y > ty_y) ? (tx_y + (ty_y >> 1)) : (ty_y + (tx_y >> 1));
    u32 dm = mx > my ? mx : my;
    int lbi = 8 + lodBias;
    int lsh = (lbi >= 0) ? (lbi >> 4) : -((-lbi + 15) >> 4);
    int lf = lbi - (lsh << 4);
    u32 dms = (dm > 0x00FFFFFFu ? 0x00FFFFFFu : dm) * (u32)g_lodMul[lf];
    int lev = (dms ? (14 - clz32(dms)) : -17) + lsh;
    if (lev < 0) lev = 0;
    if (lev >= nlev) lev = nlev - 1;
    return lev;
}
/* Same for span derivatives du, dv in Q16 (16.16 UV/px) + optional vertical myyQ10 */
static inline int fastSpanMipClz(s32 du, s32 dv, u32 myQ10, int lw, int lh, int nlev, int lodBias) {
    u32 ad = (u32)(du < 0 ? -du : du), bd = (u32)(dv < 0 ? -dv : dv);
    if (ad > 0x00FFFFFFu) ad = 0x00FFFFFFu;
    if (bd > 0x00FFFFFFu) bd = 0x00FFFFFFu;
    u32 tx = (lw >= 6) ? (ad << (lw - 6)) : (ad >> (6 - lw));
    u32 ty = (lh >= 6) ? (bd << (lh - 6)) : (bd >> (6 - lh));
    u32 mx = (tx > ty) ? (tx + (ty >> 1)) : (ty + (tx >> 1));
    u32 dm = mx > myQ10 ? mx : myQ10;
    int lbi = 8 + lodBias;
    int lsh = (lbi >= 0) ? (lbi >> 4) : -((-lbi + 15) >> 4);
    int lf = lbi - (lsh << 4);
    u32 dms = (dm > 0x00FFFFFFu ? 0x00FFFFFFu : dm) * (u32)g_lodMul[lf];
    int lev = (dms ? (14 - clz32(dms)) : -17) + lsh;
    if (lev < 0) lev = 0;
    if (lev >= nlev) lev = nlev - 1;
    return lev;
}

BL4_NOINLINE BL4_OPT_COLD int BL4_Load(BL4Model* m, const u8* d, int len) {
    if (!g_rcpInit) rcpInit();
    if (len < 64 || rd32(d) != 0x324D4C42u) return 1;
    int nb = (int)rd32(d+8), np = (int)rd32(d+12);
    if (nb > BL4_MAXBONES || np > BL4_MAXPARTS) return 2;
    u32 offB = rd32(d+20), offP = rd32(d+24), offT = rd32(d+28), offN = rd32(d+32);
    m->nBones = nb; m->nParts = np; m->names = d + offN;
    m->pelvisBone = 0;
    m->boneUsed[0] = m->boneUsed[1] = m->boneUsed[2] = 0u;
    m->cpsMask[0]  = m->cpsMask[1]  = m->cpsMask[2]  = 0u;
    m->coreMask[0] = m->coreMask[1] = m->coreMask[2] = 0u;
    for (int i = 0; i < nb; ++i) {
        const u8* nm = m->names + i * 24;
        char low[25];
        for (int k = 0; k < 24; ++k) {
            u8 ch = nm[k];
            if (ch >= 'A' && ch <= 'Z') ch = (u8)(ch + 32);
            low[k] = (char)ch;
            if (!ch) break;
        }
        low[24] = 0;
        /* Match core torso/head bones: pelvis, spine*, neck, head */
        int isPelvis = (low[0]=='p'&&low[1]=='e'&&low[2]=='l'&&low[3]=='v'&&low[4]=='i'&&low[5]=='s'&&low[6]==0);
        int isSpine  = (low[0]=='s'&&low[1]=='p'&&low[2]=='i'&&low[3]=='n'&&low[4]=='e');
        int isNeck   = (low[0]=='n'&&low[1]=='e'&&low[2]=='c'&&low[3]=='k');
        int isHead   = (low[0]=='h'&&low[1]=='e'&&low[2]=='a'&&low[3]=='d'&&low[4]==0);
        if (isPelvis) m->pelvisBone = (s16)i;
        if (isPelvis || isSpine || isNeck || isHead) m->coreMask[i >> 5] |= 1u << (i & 31);
    }
    m->nSkel = 0; m->nExtra = 0; m->skel = 0; m->extra = 0;
    m->phyData = 0; m->phyLen = 0;
    { u32 offS = rd32(d+36); if (offS && (int)offS + 8 <= len) { int ns = (int)rd32(d+offS), ne = (int)rd32(d+offS+4);
        if (ns <= BL4_MAXSKEL && (int)offS + 8 + ns*80 + ne*8 <= len) { m->nSkel = ns; m->nExtra = ne; m->skel = (const BL4SkelBone*)(d + offS + 8); m->extra = (const BL4ExtraBone*)(d + offS + 8 + ns*80); } } }
    { u32 offPhy = rd32(d+40); if (offPhy && (int)offPhy + 16 <= len && rd32(d+offPhy) == 0x31594850u) { m->phyData = d + offPhy; m->phyLen = len - (int)offPhy; } }
    /* Populate cpsMask from both extra cloth bones AND PHY1 CPS chains (Master beard, Shen Lo hair/sash, Chief hair!) */
    for (int e = 0; e < m->nExtra; ++e) {
        int mb = m->extra[e].meshBone;
        if (mb >= 0 && mb < nb) m->cpsMask[mb >> 5] |= 1u << (mb & 31);
    }
    if (m->phyData && m->phyLen >= 16) {
        const u8* pp = m->phyData;
        int nc = (int)rd32(pp + 4);
        if (nc > 0 && nc <= 16 && 16 + nc * 552 <= m->phyLen) {
            for (int ci = 0; ci < nc; ++ci) {
                const u8* cp = pp + 16 + ci * 552;
                int nPart = (int)rd32(cp + 4);
                if (nPart > 12) nPart = 12;
                for (int k = 0; k < nPart; ++k) {
                    int bi = (int)(s32)rd32(cp + 72 + k * 4);
                    if (bi >= 0 && bi < nb) m->cpsMask[bi >> 5] |= 1u << (bi & 31);
                }
            }
        }
    }
    for (int k = 0; k < 3; ++k) m->coreMask[k] &= ~m->cpsMask[k];
    for (int i = 0; i < nb; ++i) {
        const u8* b = d + offB + i*100; m->parent[i] = (s32)rd32(b);
        for (int k = 0; k < 12; ++k) { m->invBind[i][k] = (s32)rd32(b+4+k*4); m->local[i][k] = (s32)rd32(b+52+k*4); }
    }
    u16 domUsed = 0;
    for (int i = 0; i < BL4_MAXPARTS; ++i) m->domBoneOff[i] = 0xFFFFu;
    for (int i = 0; i < np; ++i) {
        const u8* p = d + offP + i*128; BL4Part* P = &m->part[i];
        P->nv = (int)rd32(p); P->nt = (int)rd32(p+4); P->tex = (int)rd32(p+8); P->flags = (int)rd32(p+12); P->rigidBone = (s32)rd32(p+16);
        for (int k = 0; k < 12; ++k) P->rigid[k] = (s32)rd32(p+20+k*4);
        P->vtx = d + rd32(p+68); P->idx = (const u16*)(d + rd32(p+72));
        /* Record which mesh bones are actually referenced by vertices (skips ~25% unused helper/facial bones in skin & shadow!) */
        if (P->flags & 2) {
            if (P->rigidBone >= 0 && P->rigidBone < nb) m->boneUsed[P->rigidBone >> 5] |= 1u << (P->rigidBone & 31);
        } else {
            int nvLim = P->nv <= 3000 ? P->nv : 3000;
            u8* db = 0;
            if ((int)domUsed + nvLim <= 3200) {
                m->domBoneOff[i] = domUsed;
                db = m->domBone + domUsed;
                domUsed = (u16)(domUsed + nvLim);
            }
            for (int vi = 0; vi < nvLim; ++vi) {
                const u8* vp = P->vtx + vi * 20;
                int b0 = vp[10], bw = vp[14];
                if (vp[15] > bw) { bw = vp[15]; b0 = vp[11]; }
                if (vp[16] > bw) { bw = vp[16]; b0 = vp[12]; }
                if (vp[17] > bw) { b0 = vp[13]; }
                if (db) db[vi] = (u8)b0;
                for (int j = 0; j < 4; ++j) {
                    if (vp[14 + j]) {
                        int b = vp[10 + j];
                        if (b < nb) m->boneUsed[b >> 5] |= 1u << (b & 31);
                    }
                }
            }
        }
        const u8* t = d + offT + i*64; BL4Tex* T = &m->tex[i];
        T->w = (int)rd32(t); T->h = (int)rd32(t+4); T->nlev = (int)rd32(t+8); T->flags = (int)rd32(t+12);
        T->lw = ilog2i(T->w); T->lh = ilog2i(T->h);
        T->tiled = 0; T->dif565Shift = 0;
        for (int k = 0; k < BL4_MAXLEV; ++k) {
            T->lev[k] = k < T->nlev ? d + rd32(t+16+k*4) : 0;
            T->alpha[k] = (T->flags & 1) && k < T->nlev ? d + rd32(p+76+k*4) : 0;
            T->dif565[k] = 0;
        }
        /* Detect at load time if texture actually uses specular (Sp != 0): Bruce Lee has 0% specular -> lossless H/VV skip! */
        T->hasSpec = 0;
        if (T->lev[0] && T->w > 0 && T->h > 0) {
            const u32* px = (const u32*)T->lev[0];
            const int np = T->w * T->h;
            for (int k = 0; k < np; ++k) {
                if (px[k * 2] >> 24) { T->hasSpec = 1; break; }
            }
        }
    }
    /* Compute exact conservative per-model max vertex-to-bone distance (+6 cm margin, clamped [42..72] cm):
     * keeps closeup combat (d=120..185 cm) on 0-clip skinFastVtxAllIn_ARM + drawFastTrisAllIn! */
    {
        s32 bw[BL4_MAXBONES][12];
        for (int i = 0; i < nb; ++i) {
            if (m->parent[i] < 0) { for (int k = 0; k < 12; ++k) bw[i][k] = m->local[i][k]; }
            else BL4_MatMul(bw[m->parent[i]], m->local[i], bw[i]);
        }
        u32 maxD2 = 0u;
        for (int pi = 0; pi < np; ++pi) {
            const BL4Part* P = &m->part[pi];
            if (P->flags & 3) continue;
            int nvLim = P->nv <= 3000 ? P->nv : 3000;
            for (int vi = 0; vi < nvLim; ++vi) {
                const u8* vp = P->vtx + vi * 20;
                s32 vx = ((s32)(*(const s16*)(vp)) << 10) >> 16;
                s32 vy = ((s32)(*(const s16*)(vp + 2)) << 10) >> 16;
                s32 vz = ((s32)(*(const s16*)(vp + 4)) << 10) >> 16;
                for (int j = 0; j < 4; ++j) {
                    if (!vp[14 + j]) continue;
                    int b = vp[10 + j];
                    if (b >= nb) continue;
                    s32 dx = vx - (bw[b][3] >> 16);
                    s32 dy = vy - (bw[b][7] >> 16);
                    s32 dz = vz - (bw[b][11] >> 16);
                    u32 d2 = (u32)(dx * dx + dy * dy + dz * dz);
                    if (d2 > maxD2) maxD2 = d2;
                }
            }
        }
        int padCm = (int)isqrt32(maxD2) + 6;
        if (padCm < 42) padCm = 42;
        else if (padCm > 72) padCm = 72;
        m->maxBoneDist = padCm << 16;
    }
    return 0;
}
/* In-place 4x4 tile swizzle for BLM2 character textures (ZERO extra RAM, 100% bit-exact!).
 * Eliminates 4 KB power-of-2 row-stride cache-set aliasing on Nokia E72's 32 KB 4-way ARM1176 L1D cache! */
static u32 g_tileBand[4 * 512 * 2];
static u8  g_tileBandA[4 * 512];
BL4_NOINLINE void BL4_TileModelTex(BL4Model* m, u8* writableBase, int len) {
    if (!m || !writableBase || len <= 0) return;
    const u8* donePtr[BL4_MAXPARTS * BL4_MAXLEV * 2];
    int nDone = 0;
    for (int i = 0; i < m->nParts; ++i) {
        BL4Tex* T = &m->tex[i];
        if (T->tiled) continue;
        for (int k = 0; k < T->nlev; ++k) {
            int mw = T->w >> k, mh = T->h >> k;
            if (mw < 4 || mh < 4 || mw > 512) continue;
            int lw = T->lw - k;
            if (T->lev[k]) {
                int dup = 0;
                for (int d = 0; d < nDone; ++d) if (donePtr[d] == T->lev[k]) { dup = 1; break; }
                if (!dup && T->lev[k] >= writableBase && T->lev[k] + (mw * mh * 8) <= writableBase + len) {
                    if (nDone < (int)(sizeof(donePtr) / sizeof(donePtr[0]))) donePtr[nDone++] = T->lev[k];
                    u32* lp = (u32*)(writableBase + (T->lev[k] - writableBase));
                    for (int y0 = 0; y0 < mh; y0 += 4) {
                        u32* band = lp + (y0 << lw) * 2;
                        for (int dy = 0; dy < 4; ++dy) {
                            const u32* src = band + (dy << lw) * 2;
                            for (int x = 0; x < mw; ++x) {
                                int ti = ((x & ~3) << 2) | (dy << 2) | (x & 3);
                                g_tileBand[ti * 2]     = src[x * 2];
                                g_tileBand[ti * 2 + 1] = src[x * 2 + 1];
                            }
                        }
                        int nW = mw * 4 * 2;
                        for (int q = 0; q < nW; ++q) band[q] = g_tileBand[q];
                    }
                }
            }
            if (T->alpha[k]) {
                int dup = 0;
                for (int d = 0; d < nDone; ++d) if (donePtr[d] == T->alpha[k]) { dup = 1; break; }
                if (!dup && T->alpha[k] >= writableBase && T->alpha[k] + (mw * mh) <= writableBase + len) {
                    if (nDone < (int)(sizeof(donePtr) / sizeof(donePtr[0]))) donePtr[nDone++] = T->alpha[k];
                    u8* ap = writableBase + (T->alpha[k] - writableBase);
                    for (int y0 = 0; y0 < mh; y0 += 4) {
                        u8* band = ap + (y0 << lw);
                        for (int dy = 0; dy < 4; ++dy) {
                            const u8* src = band + (dy << lw);
                            for (int x = 0; x < mw; ++x) {
                                int ti = ((x & ~3) << 2) | (dy << 2) | (x & 3);
                                g_tileBandA[ti] = src[x];
                            }
                        }
                        int nB = mw * 4;
                        for (int q = 0; q < nB; ++q) band[q] = g_tileBandA[q];
                    }
                }
            }
        }
        T->tiled = 1;
    }
}
/* Builds <=256px RGB565 diffuse mip pyramid for L1 turbo mode (v0.41.0):
 * - 128x128 stays LINEAR (real E72: TEX_LIN_128=7.0ms < TEX_TILE_128=11.0ms, 32KB fits L1D, 4-insn fetch!)
 * - 256x256 is 4x4 TILED (real E72: TEX_TILE_256=16.0ms vs TEX_LIN_256=71.0ms -> 4.44x faster in close combat, 0 extra RAM!) */
BL4_NOINLINE int BL4_BuildCharDif565(BL4Model* m, u16* buf, int maxU16) {
    if (!m || !buf || maxU16 <= 0) return 0;
    int used = 0;
    for (int i = 0; i < m->nParts; ++i) {
        BL4Tex* T = &m->tex[i];
        int sh = 0;
        while (sh + 1 < T->nlev && ((T->w >> sh) > 256 || (T->h >> sh) > 256)) ++sh;
        T->dif565Shift = sh;
        for (int k = 0; k < BL4_MAXLEV; ++k) T->dif565[k] = 0;
        for (int k = sh; k < T->nlev; ++k) {
            if (!T->lev[k]) continue;
            int mw = T->w >> k, mh = T->h >> k;
            if (mw <= 0 || mh <= 0) continue;
            int np = mw * mh;
            if (used + np > maxU16) break;
            u16* dst = buf + used;
            const u32* src = (const u32*)T->lev[k];
            const int wantTiled = (mw == 256 && mh == 256);
            if (wantTiled) {
                if (T->tiled) {
                    for (int q = 0; q < np; ++q) {
                        u32 lo = src[q * 2];
                        dst[q] = (u16)(((lo & 0xF8u) << 8) | ((lo & 0xFC00u) >> 5) | ((lo >> 19) & 0x1Fu));
                    }
                } else {
                    for (int y = 0; y < 256; ++y) {
                        for (int x = 0; x < 256; ++x) {
                            u32 lo = src[((y << 8) + x) * 2];
                            dst[tile4x4_idx(x, y, 8)] = (u16)(((lo & 0xF8u) << 8) | ((lo & 0xFC00u) >> 5) | ((lo >> 19) & 0x1Fu));
                        }
                    }
                }
            } else if (T->tiled && mw >= 4 && mh >= 4) {
                int lw = T->lw - k;
                for (int y = 0; y < mh; ++y) {
                    for (int x = 0; x < mw; ++x) {
                        u32 lo = src[tile4x4_idx(x, y, lw) * 2];
                        dst[(y << lw) + x] = (u16)(((lo & 0xF8u) << 8) | ((lo & 0xFC00u) >> 5) | ((lo >> 19) & 0x1Fu));
                    }
                }
            } else {
                for (int q = 0; q < np; ++q) {
                    u32 lo = src[q * 2];
                    dst[q] = (u16)(((lo & 0xF8u) << 8) | ((lo & 0xFC00u) >> 5) | ((lo >> 19) & 0x1Fu));
                }
            }
            T->dif565[k] = dst;
            used += np;
        }
    }
    return used;
}
void BL4_PoseFromLocal(const BL4Model* m, BL4Pose* p, const s32 (*loc)[12]) {
    for (int i = 0; i < m->nBones; ++i) {
        if (m->parent[i] < 0) { for (int k = 0; k < 12; ++k) p->W[i][k] = loc[i][k]; }
        else BL4_MatMul(p->W[m->parent[i]], loc[i], p->W[i]);
    }
}
void BL4_PoseBind(const BL4Model* m, BL4Pose* p) { BL4_PoseFromLocal(m, p, m->local); }

/* Float-free, sink-free floor-contact Z placement (16.16 cm):
 * - Standing/jumping (model-space pelvisZ >= 68 cm): returns exact floorZ (0.000 ms fast path, seats fighters flush on Harbour B -9.37 cm & Temple Yard!).
 * - Laying/knockdown/KO: scans ONLY core torso/head bones (pelvis/spine/neck/head, excluding PHY1 CPS beard/hair/robe & loose limbs!),
 *   smoothly fades out over pelvisZ [45..68 cm] and caps rigid lift <= 3.5 cm so fighters NEVER float/levitate in mid-air.
 * - Combined with world-Z floor contact clamping (ctx->floorClampOn) in BL4_DrawModelPass, guarantees 0.00 cm sinking AND 0.00 cm floating! */
BL4_NOINLINE s32 BL4_ComputeFloorLift(const BL4Model* m, const BL4Pose* P, s32 floorZ) {
    if (!m || !P || m->nBones <= 0) return floorZ;
    int pb = (m->pelvisBone >= 0 && m->pelvisBone < m->nBones) ? (int)m->pelvisBone : 0;
    const s32 pelZ = P->W[pb][11]; /* model-space pelvis height above soles (16.16 cm) */
    if (pelZ >= (68 << 16)) return floorZ;

    const int nb = m->nBones;
    s32 r0[BL4_MAXBONES], r1[BL4_MAXBONES], r2[BL4_MAXBONES], tz[BL4_MAXBONES];
    for (int b = 0; b < nb; ++b) {
        if (!(m->coreMask[b >> 5] & (1u << (b & 31)))) continue;
        const s32* pw = P->W[b];
        const s32* ib = m->invBind[b];
        r0[b] = clamp15((s32)(((s64)pw[8] * ib[0] + (s64)pw[9] * ib[4] + (s64)pw[10] * ib[8]) >> 16));
        r1[b] = clamp15((s32)(((s64)pw[8] * ib[1] + (s64)pw[9] * ib[5] + (s64)pw[10] * ib[9]) >> 16));
        r2[b] = clamp15((s32)(((s64)pw[8] * ib[2] + (s64)pw[9] * ib[6] + (s64)pw[10] * ib[10]) >> 16));
        tz[b] = (s32)(((s64)pw[8] * ib[3] + (s64)pw[9] * ib[7] + (s64)pw[10] * ib[11]) >> 16) + pw[11];
    }

    s32 minCoreZ = 0x7FFFFFFF;
    for (int pi = 0; pi < m->nParts; ++pi) {
        const BL4Part* part = &m->part[pi];
        if (part->flags & 3) continue; /* skip alpha & rigid hair/fx parts */
        const int nv = part->nv <= 3000 ? part->nv : 3000;
        const u8* domB = (m->domBoneOff[pi] != 0xFFFFu) ? (m->domBone + m->domBoneOff[pi]) : 0;
        for (int vi = 0; vi < nv; ++vi) {
            int b0;
            if (domB) {
                b0 = domB[vi];
            } else {
                const u8* vp0 = part->vtx + vi * 20;
                b0 = vp0[10];
                if (vp0[14] < 128) {
                    int bw = vp0[14];
                    if (vp0[15] > bw) { bw = vp0[15]; b0 = vp0[11]; }
                    if (vp0[16] > bw) { bw = vp0[16]; b0 = vp0[12]; }
                    if (vp0[17] > bw) { b0 = vp0[13]; }
                }
            }
            if (b0 >= nb || !(m->coreMask[b0 >> 5] & (1u << (b0 & 31)))) continue;
            const u8* vp = part->vtx + vi * 20;
            s32 px = (s32)(*(const s16*)(vp)) << 10;
            s32 py = (s32)(*(const s16*)(vp + 2)) << 10;
            s32 pz = (s32)(*(const s16*)(vp + 4)) << 10;
            s32 vz = (smlawb(smlawb(smulwb(px, r0[b0]), py, r1[b0]), pz, r2[b0]) << 1) + tz[b0];
            if (vz < minCoreZ) minCoreZ = vz;
        }
    }

    const s32 wantModelZ = 36045; /* +0.55 cm clearance above floor (and safely above +0.20 cm shadow plane!) */
    if (minCoreZ >= wantModelZ) return floorZ;
    s32 coreLift = wantModelZ - minCoreZ;
    if (coreLift > (3 << 16) + 32768) coreLift = (3 << 16) + 32768; /* hard cap <= 3.5 cm -> ZERO floating! */
    if (pelZ > (45 << 16)) {
        /* Smooth linear ramp out across pelvisZ [45..68 cm] (eliminates abrupt mid-fall/getup step pop!) */
        s32 w = ((68 << 16) - pelZ) / 23;
        coreLift = (s32)(((s64)coreLift * w) >> 16);
    }
    return floorZ + coreLift;
}
static inline void fastFill32(u32* dst, int words, u32 val) {
#if BL4_ARMV6
    int blk = words >> 3;
    if (blk > 0) {
        register u32* r_d __asm__("r0") = dst;
        register int  r_n __asm__("r1") = blk;
        register u32  r_v __asm__("r2") = val;
        __asm__ __volatile__(
            "mov    r3, r2\n\t"
            "mov    r4, r2\n\t"
            "mov    r5, r2\n\t"
            "mov    r6, r2\n\t"
            "mov    r7, r2\n\t"
            "mov    r8, r2\n\t"
            "mov    r12, r2\n\t"
            "1:\n\t"
            "stmia  r0!, {r2, r3, r4, r5, r6, r7, r8, r12}\n\t"
            "subs   r1, r1, #1\n\t"
            "bne    1b\n\t"
            : "+r"(r_d), "+r"(r_n)
            : "r"(r_v)
            : "r3", "r4", "r5", "r6", "r7", "r8", "r12", "cc", "memory"
        );
        dst = r_d;
        words &= 7;
    }
#endif
    for (int i = 0; i < words; ++i) dst[i] = val;
}
void BL4_BeginFrame(BL4Ctx* /*C*/);
static int g_zbCleanCleared = 0;
void BL4_Clear(BL4Ctx* c, u32 color) {
    BL4_BeginFrame(c);
    const int n = c->w * c->h;
    if (c->fb16) {
        u16 c16 = rgb888_to_565(color);
        u32 p32 = (u32)c16 | ((u32)c16 << 16);
        fastFill32((u32*)c->fb16, n >> 1, p32);
        if (n & 1) c->fb16[n - 1] = c16;
    } else {
        fastFill32(c->fb, n, color);
    }
    fastFill32((u32*)c->zb, n >> 1, 0u);
    if (n & 1) c->zb[n - 1] = 0;
    g_zbCleanCleared = (c->w > 0 && c->h > 0 && c->w <= BL4_MAX_W && c->h <= BL4_MAX_H && (c->w & 7) == 0 && (c->h & 7) == 0) ? 1 : 0;
}
void BL4_ClearScene(BL4Ctx* c, u32 color, int clearColor) {
    BL4_BeginFrame(c);
    const int sw = (c->sceneScale >= 1) ? (c->w >> 1) : c->w;
    const int sh = (c->sceneScale >= 2) ? (c->h >> 1) : c->h;
    const int n = sw * sh;
    if (clearColor) {
        if (c->fb16) {
            u16 c16 = rgb888_to_565(color);
            u32 p32 = (u32)c16 | ((u32)c16 << 16);
            fastFill32((u32*)c->fb16, n >> 1, p32);
            if (n & 1) c->fb16[n - 1] = c16;
        } else {
            fastFill32(c->fb, n, color);
        }
    }
    fastFill32((u32*)c->zb, n >> 1, 0u);
    if (n & 1) c->zb[n - 1] = 0;
    g_zbCleanCleared = (sw > 0 && sh > 0 && sw <= BL4_MAX_W && sh <= BL4_MAX_H && (sw & 7) == 0 && (sh & 7) == 0) ? 1 : 0;
}
void BL4_ExpandScene(BL4Ctx* c) {
    if (c->sceneScale <= 0) return;
    const int w = c->w, h = c->h, hw = w >> 1;
    if (c->sceneScale == 1) {
        for (int y = h - 1; y >= 0; --y) {
            const u32* sf = c->fb + y * hw;
            const u16* sz = c->zb + y * hw;
            u32* df = c->fb + y * w;
            u32* dz = (u32*)(c->zb + y * w);
            for (int x = hw - 1; x >= 0; --x) {
                const u32 col = sf[x];
                df[x * 2 + 1] = col;
                df[x * 2]     = col;
                const u32 z = sz[x];
                dz[x] = z | (z << 16);
            }
        }
    } else {
        const int hh = h >> 1;
        for (int y = hh - 1; y >= 0; --y) {
            const u32* sf = c->fb + y * hw;
            const u16* sz = c->zb + y * hw;
            u32* df0 = c->fb + (y * 2) * w;
            u32* df1 = df0 + w;
            u32* dz0 = (u32*)(c->zb + (y * 2) * w);
            u32* dz1 = (u32*)(c->zb + (y * 2 + 1) * w);
            for (int x = hw - 1; x >= 0; --x) {
                const u32 col = sf[x];
                df0[x * 2 + 1] = col; df0[x * 2] = col;
                df1[x * 2 + 1] = col; df1[x * 2] = col;
                const u32 z = sz[x];
                const u32 zp = z | (z << 16);
                dz0[x] = zp; dz1[x] = zp;
            }
        }
    }
}
BL4_NOINLINE void BL4_Resolve(const BL4Ctx* c, u32* out, int ss) {
    int sh = ss == 1 ? 0 : (ss == 2 ? 2 : -1), n = ss*ss;
    int ow = c->w / ss, oh = c->h / ss;
    for (int y = 0; y < oh; ++y) for (int x = 0; x < ow; ++x) {
        u32 r = 0, g = 0, b = 0;
        for (int j = 0; j < ss; ++j) for (int i = 0; i < ss; ++i) { u32 p = c->fb[(y*ss+j)*c->w + x*ss+i]; r += (p>>16)&255; g += (p>>8)&255; b += p&255; }
        if (sh >= 0) { r = (r + (n>>1)) >> sh; g = (g + (n>>1)) >> sh; b = (b + (n>>1)) >> sh; } else { r = (r + n/2)/n; g = (g + n/2)/n; b = (b + n/2)/n; }
        out[y*ow+x] = (r<<16)|(g<<8)|b;
    }
}

/* ------------------------------------------------------------ transformed vertex (EXACT 32 bytes = 1 ARM11 L1D cache line!) */
struct TV { s32 sx, sy, iz, u, v; s16 L[3]; s16 oc; s32 pad; };
struct FastVtx { s16 sx4, sy4; s32 iz; s16 u12, v12; s16 Lz, oc; };      /* 16 bytes: 2 verts per ARM11 L1D line! */
struct LitVtx  { s16 sx4, sy4; s32 iz; s16 u12, v12; s16 oc; u8 b0, pad; }; /* 16 bytes (halved from 32B!): dominant bone b0 -> zero per-vtx L/H blend! */
struct ShVtx   { s16 sx4, sy4; u16 zq, ok; };                             /* 8 bytes: 3000 verts = 24 KB -> fits 100% in 32 KB L1D! */
struct TVClip { s32 c[3]; s32 u, v; s16 L[3], H[3]; };
static TV  g_tv[3000];       /* aliased cleanly by FastVtx/LitVtx/ShVtx during their exclusive passes -> ZERO extra BSS RAM! */
static s32 g_tvCam[3000][3]; /* cold: sequential write-only (ARM1176 no-write-allocate!), only read on rare ~0.2% clipped tris */
static s16 g_tvH[3000][3];   /* cold: ONLY used by 32-bit bilinear L5..L8 path */

/* Lightweight closeup-only 8x8 Hi-Z (up to 40x40 = 3.2 KB, supports both 320x240 landscape & 240x320 portrait!):
 * Encodes (w<<16)|h in g_hizValid when active (0 when off) -> single-compare check in ARMv6 ASM with 0 extra cycles! */
static int g_hizValid = 0;
static int g_hizTilesX = 40, g_hizTilesY = 30;
static u16 g_tileMinZ[40 * 40];
static int g_chBx0 = 320, g_chBy0 = 320, g_chBx1 = -1, g_chBy1 = -1;

static inline void expandCharBbox(int x0, int y0, int x1, int y1) {
    if (x0 < g_chBx0) g_chBx0 = x0;
    if (y0 < g_chBy0) g_chBy0 = y0;
    if (x1 > g_chBx1) g_chBx1 = x1;
    if (y1 > g_chBy1) g_chBy1 = y1;
}

void BL4_UpdateHiZ(const BL4Ctx* C) {
    g_hizValid = 0;
    if (!C || !C->zb || !g_zbCleanCleared) return;
    const int cw = C->w, ch = C->h;
    if (cw <= 0 || ch <= 0 || cw > BL4_MAX_W || ch > BL4_MAX_H || (cw & 7) || (ch & 7)) return;
    if (g_chBx0 > g_chBx1 || g_chBy0 > g_chBy1) return;
    int bw = g_chBx1 - g_chBx0 + 1, bh = g_chBy1 - g_chBy0 + 1;
    if (bw * bh < ((cw * ch) * 12) / 25) return; /* only worth tile checks during closeups (>=48% screen)! */
    const int tilesX = cw >> 3, tilesY = ch >> 3;
    const int nTileWords = (tilesX * tilesY + 1) >> 1;
    u32* mn32 = (u32*)g_tileMinZ;
    for (int i = 0; i < nTileWords; ++i) mn32[i] = 0u;
    int tx0 = g_chBx0 >> 3, tx1 = g_chBx1 >> 3;
    int ty0 = g_chBy0 >> 3, ty1 = g_chBy1 >> 3;
    if (tx0 < 0) tx0 = 0; if (tx1 >= tilesX) tx1 = tilesX - 1;
    if (ty0 < 0) ty0 = 0; if (ty1 >= tilesY) ty1 = tilesY - 1;
    int solidTiles = 0;
    for (int ty = ty0; ty <= ty1; ++ty) {
        const u16* rowBase = C->zb + (ty << 3) * cw;
        u16* mnRow = g_tileMinZ + ty * tilesX;
        for (int tx = tx0; tx <= tx1; ++tx) {
            const u16* p = rowBase + (tx << 3);
            u32 mn = 0xFFFFu;
            for (int r = 0; r < 8; ++r, p += cw) {
                const u32* p32 = (const u32*)p;
                u32 w0 = p32[0], w1 = p32[1], w2 = p32[2], w3 = p32[3];
                if (!w0 || !w1 || !w2 || !w3) { mn = 0u; goto hiz_tile_done; }
                u32 a = w0 & 0xFFFFu, b = w0 >> 16; if (!a || !b) { mn = 0u; goto hiz_tile_done; }
                if (a < mn) mn = a; if (b < mn) mn = b;
                a = w1 & 0xFFFFu; b = w1 >> 16; if (!a || !b) { mn = 0u; goto hiz_tile_done; }
                if (a < mn) mn = a; if (b < mn) mn = b;
                a = w2 & 0xFFFFu; b = w2 >> 16; if (!a || !b) { mn = 0u; goto hiz_tile_done; }
                if (a < mn) mn = a; if (b < mn) mn = b;
                a = w3 & 0xFFFFu; b = w3 >> 16; if (!a || !b) { mn = 0u; goto hiz_tile_done; }
                if (a < mn) mn = a; if (b < mn) mn = b;
            }
            solidTiles++;
            hiz_tile_done:
            mnRow[tx] = (u16)mn;
        }
    }
    if (solidTiles >= 40) {
        g_hizTilesX = tilesX;
        g_hizTilesY = tilesY;
        g_hizValid = (cw << 16) | ch;
    }
}

#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) int hizOccluded16(int X0, int X1, int ys, int ye, s32 izMax) __asm__("bl4_hiz_occ16");
#endif
static BL4_NOIPA int hizOccluded16(int X0, int X1, int ys, int ye, s32 izMax) {
    const int tilesX = g_hizTilesX, tilesY = g_hizTilesY;
    int tx0 = X0 >> 3, tx1 = X1 >> 3, ty0 = ys >> 3, ty1 = (ye - 1) >> 3;
    if (tx0 < 0) tx0 = 0; if (tx1 >= tilesX) tx1 = tilesX - 1;
    if (ty0 < 0) ty0 = 0; if (ty1 >= tilesY) ty1 = tilesY - 1;
    const int zTriMax = (izMax >> 10) + 2;
    for (int ty = ty0; ty <= ty1; ++ty) {
        const u16* mnRow = g_tileMinZ + ty * tilesX;
        for (int tx = tx0; tx <= tx1; ++tx) {
            if ((int)mnRow[tx] < zTriMax) return 0;
        }
    }
    return 1;
}

#if BL4_ARMV6
struct Bl4AsmTabs {
    const u32* rcpTabF;   /* +0  */
    const u32* rcp4;      /* +4  */
    const u8*  lodMul;    /* +8  */
    const int* hizValid;  /* +12 */
    TV*        tv;        /* +16 */
    s32*       tvCam;     /* +20 */
};
static const Bl4AsmTabs g_asmTabs = { g_rcpTabF, g_rcp4, g_lodMul, &g_hizValid, g_tv, &g_tvCam[0][0] };
#define BL4_CHK_OFF(T, F, OFF) typedef char bl4_chk_off_##T##_##F[(__builtin_offsetof(T, F) == (OFF)) ? 1 : -1]
BL4_CHK_OFF(BL4Ctx, zb, 4);
BL4_CHK_OFF(BL4Ctx, w, 8);
BL4_CHK_OFF(BL4Ctx, h, 12);
BL4_CHK_OFF(BL4Ctx, st, 120);
BL4_CHK_OFF(BL4Ctx, lodBias, 136);
BL4_CHK_OFF(BL4Ctx, fb16, 160);
BL4_CHK_OFF(BL4Cam, foc, 48);
BL4_CHK_OFF(BL4Cam, cx, 52);
BL4_CHK_OFF(BL4Cam, cy, 56);
BL4_CHK_OFF(BL4STex, nlev, 8);
BL4_CHK_OFF(BL4STex, lw, 12);
BL4_CHK_OFF(BL4STex, lh, 16);
BL4_CHK_OFF(BL4STex, flags, 20);
BL4_CHK_OFF(BL4STex, lev, 24);
BL4_CHK_OFF(TV, iz, 8);
BL4_CHK_OFF(TV, u, 12);
BL4_CHK_OFF(TV, v, 16);
BL4_CHK_OFF(TV, oc, 26);
BL4_CHK_OFF(FastVtx, iz, 4);
BL4_CHK_OFF(FastVtx, u12, 8);
BL4_CHK_OFF(FastVtx, v12, 10);
BL4_CHK_OFF(FastVtx, Lz, 12);
#endif

static inline void finishVtx(const BL4Cam* cam, const s32 c[3], TV* t) {   /* requires c[2] >= NEAR16; skips uz/vz (computed lazily on large tris!) */
    int lz = clz32((u32)c[2]); s32 iz = (s32)(rcp61f((u32)c[2] << lz) >> (15 - lz));      /* 2^46 / z16 = 2^30 / z_cm */
    if (iz < 1088) iz = 1088;                                                              /* guarantees zq = iz4>>14 >= 1 at EVERY pixel */
    t->iz = iz;
    if ((u32)(c[0] + (1 << 28)) < (1u << 29) && (u32)(c[1] + (1 << 28)) < (1u << 29)) {
        t->sx = cam->cx + smmul(c[0] << 2, iz) * cam->foc;
        t->sy = cam->cy - smmul(c[1] << 2, iz) * cam->foc;
    } else {
        t->sx = cam->cx + (s32)((((s64)c[0]*iz) >> 30) * cam->foc);
        t->sy = cam->cy - (s32)((((s64)c[1]*iz) >> 30) * cam->foc);
    }
    t->sx = (t->sx + 0x800) & ~0xFFF; t->sy = (t->sy + 0x800) & ~0xFFF;     /* snap to 1/16 pixel (28.4) */
}
static void lerpTVClip(const TVClip* a, const TVClip* b, s32 t, TVClip* o) {
    for (int i = 0; i < 3; ++i) {
        o->c[i] = a->c[i] + (s32)((((s64)b->c[i] - (s64)a->c[i]) * t) >> 16);
        o->L[i] = (s16)(a->L[i] + (s32)(((s32)(b->L[i] - a->L[i]) * t) >> 16));
        o->H[i] = (s16)(a->H[i] + (s32)(((s32)(b->H[i] - a->H[i]) * t) >> 16));
    }
    o->u = a->u + (s32)((((s64)b->u - (s64)a->u) * t) >> 16);
    o->v = a->v + (s32)((((s64)b->v - (s64)a->v) * t) >> 16);
}

/* ------------------------------------------------------------ per-triangle raster */
static inline int tc8(int u, int lg) { return lg <= 8 ? (u >> (8 - lg)) : (u << (lg - 8)); }   /* 16.16 tex coord -> 8.8 texel coord (lg = log2 size, up to 12) */
#if defined(__GNUC__) && (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || defined(__ARM_ARCH_6Z__) || defined(__ARM_ARCH_6ZK__))
static inline u32 lerp8(u32 a, u32 b, u32 f) {      /* ARMv6 UXTB16 per-byte-lane lerp, f = 0..256 */
    u32 ae, be, ao, bo, nf = 256u - f;
    __asm__("uxtb16 %0, %1" : "=r"(ae) : "r"(a));
    __asm__("uxtb16 %0, %1" : "=r"(be) : "r"(b));
    __asm__("uxtb16 %0, %1, ror #8" : "=r"(ao) : "r"(a));
    __asm__("uxtb16 %0, %1, ror #8" : "=r"(bo) : "r"(b));
    return (((ae * nf + be * f) >> 8) & 0x00FF00FFu) | ((ao * nf + bo * f) & 0xFF00FF00u);
}
#else
static inline u32 lerp8(u32 a, u32 b, u32 f) {      /* per-byte-lane lerp, f = 0..256 */
    u32 ae = a & 0x00FF00FFu, be = b & 0x00FF00FFu, ao = (a >> 8) & 0x00FF00FFu, bo = (b >> 8) & 0x00FF00FFu;
    return (((ae*(256-f) + be*f) >> 8) & 0x00FF00FFu) | ((ao*(256-f) + bo*f) & 0xFF00FF00u);
}
#endif
struct Shade { int ambR, ambG, ambB, dltR, dltG, dltB, lcR, lcG, lcB, litR, litG, litB; };
struct TriTex { const u8* lev; const u8* alpha; int lw, lh; int blend; };

static s32 gradq_slow(s64 n, u32 recip, int k, int fr, int neg) {   /* general path (tiny triangles) */
    if (!n) return 0;
    int sg = 0; if (n < 0) { n = -n; sg = 1; }
    int p = bitlen64((u64)n) - 31; if (p < 0) p = 0;
    s64 prod = ((s64)(n >> p)) * (s64)recip; int sh = 43 + k - fr - p;
    s64 r; if (sh >= 62) r = 0; else if (sh >= 0) r = prod >> sh; else if (sh < -30) r = 0x7FFFFFFF; else r = prod << (-sh);
    if (r > 0x7FFFFFFF) r = 0x7FFFFFFF;
    if (sg ^ neg) r = -r; return (s32)r;
}
/* (n/area)*2^fr ; area = (neg?-1:1)*an*2^k, recip = 2^59/an.  Fast path: |n| split in hi/lo 32 bits so no pre-shift/bit-length is needed:
   n*recip >> sh = ((hi*recip) >> (sh-32)) + ((lo*recip) >> sh)   (sh = 43+k-fr; 59-16 because screen coords are 16.16) */
static BL4_NOINLINE s32 gradq(s64 n, u32 recip, int k, int fr, int neg) {
    int sh = 43 + k - fr;
    if (sh < 33 || sh >= 62) return gradq_slow(n, recip, k, fr, neg);        /* tiny / huge triangles: general path */
    int sg = 0; u64 un = (u64)n; if (n < 0) { un = (u64)(-n); sg = 1; }
    u32 hi = (u32)(un >> 32), lo = (u32)un;
    s64 r = (s64)((((u64)hi * recip) >> (sh - 32)) + (((u64)lo * recip) >> sh));
    if (r > 0x7FFFFFFF) r = 0x7FFFFFFF;
    if (sg ^ neg) r = -r; return (s32)r;
}
static BL4_NOINLINE s32 grad32_aff_slow(s64 num, u32 rq, int sh) {
    int sg = 0; u64 un = (u64)num; if (num < 0) { un = (u64)(-num); sg = 1; }
    u32 hi = (u32)(un >> 32), lo = (u32)un;
    u64 r = (sh >= 32) ? ((((u64)hi * rq) >> (sh - 32)) + (((u64)lo * rq) >> sh))
                       : ((((u64)hi * rq) << (32 - sh)) + (((u64)lo * rq) >> sh));
    if (r > 0x7FFFFFFFu) r = 0x7FFFFFFFu;
    return sg ? (s32)r : -(s32)r;
}
/* Inline 4-cycle ARMv6 affine gradient: computes -(num * rq) >> sh where rq = rcp61f(ua << lz) and sh = 57 - lz - fr.
 * Cold >31-bit overflow path split out -> shrinks rasterSceneAff16 / CharFast / CharLit / Alpha16 by ~500 insns & ~150 spills each! */
static inline s32 grad32_aff(s64 num, u32 rq, int sh) {
    if ((s64)(s32)num == num) return (s32)((-(s64)(s32)num * (s64)(s32)rq) >> sh);
    return grad32_aff_slow(num, rq, sh);
}
/* Zero-branch single-SMULL gradient when negated numerator (-num) fits in s32 (rq = rcp61f <= 2^30 < 2^31 -> pure SMULL, 0 MLA!) */
static inline s32 grad32_pos(s32 negNum, u32 rq, int sh) {
    return (s32)(((s64)negNum * (s64)(s32)rq) >> sh);
}
static void uvdiv(s32 uz, s32 vz, s32 iz, s32* u, s32* v) {
    if (iz <= 0) { *u = 0; *v = 0; return; }
    int lz = clz32((u32)iz); u32 izn = (u32)iz << lz; s32 rq = (s32)rcp61f(izn);
    *u = (s32)(((s64)uz * rq) >> (45 - lz)); *v = (s32)(((s64)vz * rq) >> (45 - lz));
}

/* original character pixel shader (HANDOFF 4.2): compile-time specialized for BIL/BLEND/SPEC/TILED */
template<int BIL, int BLEND, int SPEC, int TILED>
static inline u32 shadeCharT(const Shade* S, const u8* lp, const u8* ap, int lw, int lh, int wmask, int hmask,
                             s32 u, s32 v, s32 Lx, s32 Ly, s32 Lz, s32 Hx, s32 Hy, s32 Hz, u32 dst) {
    u32 lo, hi; int alv = 0;
    if (BIL) {
        int ut = tc8(u, lw) - 128, vt = tc8(v, lh) - 128;    /* 8.8 texel coords, centres at +0.5 */
        int xa0 = (ut >> 8) & wmask, xa1 = (xa0 + 1) & wmask, ya0 = (vt >> 8) & hmask, ya1 = (ya0 + 1) & hmask; u32 fx = ut & 255, fy = vt & 255;
        const u32 *p00, *p10, *p01, *p11;
        int i00, i10, i01, i11;
        if (TILED) {
            if (((xa0 & 3) < 3) & ((ya0 & 3) < 3)) {
                i00 = tile4x4_idx(xa0, ya0, lw);
                i10 = i00 + 1; i01 = i00 + 4; i11 = i00 + 5;
            } else {
                i00 = tile4x4_idx(xa0, ya0, lw); i10 = tile4x4_idx(xa1, ya0, lw);
                i01 = tile4x4_idx(xa0, ya1, lw); i11 = tile4x4_idx(xa1, ya1, lw);
            }
        } else {
            const int r0 = ya0 << lw, r1 = ya1 << lw;
            i00 = r0 + xa0; i10 = r0 + xa1; i01 = r1 + xa0; i11 = r1 + xa1;
        }
        p00 = (const u32*)(lp + i00 * 8); p10 = (const u32*)(lp + i10 * 8);
        p01 = (const u32*)(lp + i01 * 8); p11 = (const u32*)(lp + i11 * 8);
        lo = lerp8(lerp8(p00[0], p10[0], fx), lerp8(p01[0], p11[0], fx), fy);
        hi = lerp8(lerp8(p00[1], p10[1], fx), lerp8(p01[1], p11[1], fx), fy);
        if (BLEND) { int a00 = ap[i00], a10 = ap[i10], a01 = ap[i01], a11 = ap[i11];
            int t0 = a00 + (((a10 - a00) * (int)fx) >> 8), t1 = a01 + (((a11 - a01) * (int)fx) >> 8); alv = t0 + (((t1 - t0) * (int)fy) >> 8); }
    } else {
        int tx = (u >> (16 - lw)) & wmask, ty = (v >> (16 - lh)) & hmask;
        int ti = TILED ? tile4x4_idx(tx, ty, lw) : ((ty << lw) + tx);
        const u32* tp = (const u32*)(lp + ti * 8); lo = tp[0]; hi = tp[1]; if (BLEND) alv = ap[ti];
    }
    int Dr = lo & 255, Dg = (lo >> 8) & 255, Db = (lo >> 16) & 255;
    int nx = g_normLut[hi & 255], ny = g_normLut[(hi >> 8) & 255], nz = g_normLut[(hi >> 16) & 255];
    int t16 = (nx*(Lx >> 10) + ny*(Ly >> 10) + nz*(Lz >> 10) + (1 << 22)) >> 7;
    int r = ((S->ambR + ((t16 * S->dltR) >> 16)) * Dr) >> 12;
    int g = ((S->ambG + ((t16 * S->dltG) >> 16)) * Dg) >> 12;
    int b = ((S->ambB + ((t16 * S->dltB) >> 16)) * Db) >> 12;
    if (SPEC) {
        int Sp = lo >> 24;
        if (Sp) {
            int nh = (nx*(Hx >> 10) + ny*(Hy >> 10) + nz*(Hz >> 10)) >> 14;
            if (nh > 0) {
                if (nh > 255) nh = 255;
                int gl = hi >> 24;
                int sv = (gl < 96) ? (int)g_specSmall[((gl >> 3) << 6) | (nh >> 2)] : (int)BL4_SPEC[95 * 256 + nh];
                int sp = (sv * Sp * 257) >> 16;
                r += (sp * S->lcR) >> 16;
                g += (sp * S->lcG) >> 16;
                b += (sp * S->lcB) >> 16;
            }
        }
    }
    r = usat8(r); g = usat8(g); b = usat8(b);
    if (BLEND) {
        int al = alv; int dr = (dst >> 16) & 255, dg = (dst >> 8) & 255, db = dst & 255; int ia = 255 - al;
        int t1 = r*al + dr*ia + 128, t2 = g*al + dg*ia + 128, t3 = b*al + db*ia + 128;
        r = (t1 + (t1 >> 8)) >> 8; g = (t2 + (t2 >> 8)) >> 8; b = (t3 + (t3 >> 8)) >> 8;
    }
    return ((u32)r << 16) | ((u32)g << 8) | (u32)b;
}
static inline u32 shadeCharFastLit(int litR, int litG, int litB, const u8* lp, const u8* ap, int lw, int lh, int wmask, int hmask, int tiled, int blend,
                                   s32 u, s32 v, u32 dst) {
    int tx = (u >> (16 - lw)) & wmask, ty = (v >> (16 - lh)) & hmask;
    int ti = tiled ? tile4x4_idx(tx, ty, lw) : ((ty << lw) + tx);
    u32 lo = *(const u32*)(lp + ti * 8);
    int r = usat8(((lo & 255) * litR) >> 12);
    int g = usat8((((lo >> 8) & 255) * litG) >> 12);
    int b = usat8((((lo >> 16) & 255) * litB) >> 12);
    if (blend) {
        int al = ap[ti]; int dr = (dst >> 16) & 255, dg = (dst >> 8) & 255, db = dst & 255; int ia = 255 - al;
        int t1 = r*al + dr*ia + 128, t2 = g*al + dg*ia + 128, t3 = b*al + db*ia + 128;
        r = (t1 + (t1 >> 8)) >> 8; g = (t2 + (t2 >> 8)) >> 8; b = (t3 + (t3 >> 8)) >> 8;
    }
    return ((u32)r << 16) | ((u32)g << 8) | (u32)b;
}
/* L1 Turbo RGB565 diffuse sampler (256x256 4x4-tiled, others linear; fallback when fb16==NULL) */
static inline u32 shadeCharFastLit565(int litR, int litG, int litB, const u16* dp16, const u8* ap, int lw, int lh, int wmask, int hmask, int tiled, int blend,
                                      s32 u, s32 v, u32 dst) {
    int tx = (u >> (16 - lw)) & wmask, ty = (v >> (16 - lh)) & hmask;
    u16 p = (lw == 8 && lh == 8) ? dp16[tile4x4_idx(tx, ty, 8)] : dp16[(ty << lw) + tx];
    int dr = (p >> 8) & 0xF8; dr |= dr >> 5;
    int dg = (p >> 3) & 0xFC; dg |= dg >> 6;
    int db = (p << 3) & 0xF8; db |= db >> 5;
    int r = usat8((dr * litR) >> 12);
    int g = usat8((dg * litG) >> 12);
    int b = usat8((db * litB) >> 12);
    if (blend && ap) {
        int ti = tiled ? tile4x4_idx(tx, ty, lw) : ((ty << lw) + tx);
        int al = ap[ti]; int bdr = (dst >> 16) & 255, bdg = (dst >> 8) & 255, bdb = dst & 255; int ia = 255 - al;
        int t1 = r*al + bdr*ia + 128, t2 = g*al + bdg*ia + 128, t3 = b*al + bdb*ia + 128;
        r = (t1 + (t1 >> 8)) >> 8; g = (t2 + (t2 >> 8)) >> 8; b = (t3 + (t3 >> 8)) >> 8;
    }
    return ((u32)r << 16) | ((u32)g << 8) | (u32)b;
}
static inline void triLitFromLz(const Shade* S, const TV* A, const TV* B, const TV* D, int* litR, int* litG, int* litB) {
    s32 lzAvg = ((s32)A->L[2] + (s32)B->L[2] + (s32)D->L[2]) * 341; /* Q24 average tangent L.z */
    int t16 = ((256 * (lzAvg >> 10)) + (1 << 22)) >> 7;
    if (t16 < 0) t16 = 0; else if (t16 > 65536) t16 = 65536;
    *litR = S->ambR + ((t16 * S->dltR) >> 16);
    *litG = S->ambG + ((t16 * S->dltG) >> 16);
    *litB = S->ambB + ((t16 * S->dltB) >> 16);
}
static inline u32 shadeChar(const Shade* S, const u8* lp, const u8* ap, int lw, int lh, int wmask, int hmask, int bil, int blend, int spec, int tiled,
                            s32 u, s32 v, s32 Lx, s32 Ly, s32 Lz, s32 Hx, s32 Hy, s32 Hz, u32 dst) {
    if (tiled) {
        if (!blend) {
            if (spec) return bil ? shadeCharT<1,0,1,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst)
                                 : shadeCharT<0,0,1,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
            return bil ? shadeCharT<1,0,0,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst)
                       : shadeCharT<0,0,0,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst);
        }
        if (spec) return bil ? shadeCharT<1,1,1,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst)
                             : shadeCharT<0,1,1,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
        return bil ? shadeCharT<1,1,0,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst)
                   : shadeCharT<0,1,0,1>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst);
    }
    if (!blend) {
        if (spec) return bil ? shadeCharT<1,0,1,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst)
                             : shadeCharT<0,0,1,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
        return bil ? shadeCharT<1,0,0,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst)
                   : shadeCharT<0,0,0,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst);
    }
    if (spec) return bil ? shadeCharT<1,1,1,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst)
                         : shadeCharT<0,1,1,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
    return bil ? shadeCharT<1,1,0,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst)
               : shadeCharT<0,1,0,0>(S, lp, ap, lw, lh, wmask, hmask, u, v, Lx, Ly, Lz, 0, 0, 0, dst);
}

#define GF 6   /* extra fraction bits for the gradients of the perspective channels (1/z, u/z, v/z): far geometry has tiny gradients */
/* evaluate a perspective channel (value*2^GF kept in s64 'row' part) at screen position dxp (16.16 px from vertex 0) */
#define PEVAL(rowv, dxp, gx8) ((s32)(((rowv) + (((s64)(dxp) * (gx8)) >> 16)) >> GF))

/* mip level of a character triangle from the true-uv affine gradients (as the reference: max of the x/y texel footprints, nearest level) */
static inline int triLevel(const BL4Ctx* C, const BL4Tex* T, const TV* A, const TV* B, const TV* D, u32 recip, int k) {
    s64 x0 = A->sx, y0 = A->sy, x1 = B->sx, y1 = B->sy, x2 = D->sx, y2 = D->sy;
    s64 ay = y2-y0, by = y1-y0, ax = x1-x0, bx = x2-x0;
    s64 du1=(s64)B->u-A->u, du2=(s64)D->u-A->u, dv1=(s64)B->v-A->v, dv2=(s64)D->v-A->v;
    s32 dudx=gradq(du1*ay-du2*by,recip,k,4,1), dudy=gradq(du2*ax-du1*bx,recip,k,4,1);
    s32 dvdx=gradq(dv1*ay-dv2*by,recip,k,4,1), dvdy=gradq(dv2*ax-dv1*bx,recip,k,4,1);
    s64 tux=((s64)dudx*T->w)>>16, tvx=((s64)dvdx*T->h)>>16, tuy=((s64)dudy*T->w)>>16, tvy=((s64)dvdy*T->h)>>16;
    s64 mx=tux*tux+tvx*tvx, my=tuy*tuy+tvy*tvy; s64 m = mx > my ? mx : my;     /* (texel*16/px)^2 */
    int l = (ilog2q4((u64)m) / 2) - 64 + C->lodBias, lev = (l + 8) >> 4;       /* log2(texel/px)*16 */
    if (l + 8 < 0 || lev < 0) lev = 0; if (lev >= T->nlev) lev = T->nlev - 1; return lev;
}

static BL4_NOINLINE BL4_OPT_COLD void rasterTri(BL4Ctx* C, const TV* A, const TV* B, const TV* D,
                      const s16* hA, const s16* hB, const s16* hD, const BL4Tex* T, int blend, const Shade* S) {
    const TV* V[3] = { A, B, D };
    s64 x0 = A->sx, y0 = A->sy, x1 = B->sx, y1 = B->sy, x2 = D->sx, y2 = D->sy;
    s64 area = (x1-x0)*(y2-y0) - (x2-x0)*(y1-y0);
    C->st.tris++;
    if (area >= 0) return;                                   /* back face (matches reference) */
    s32 minx = A->sx, maxx = A->sx, miny = A->sy, maxy = A->sy;
    for (int i = 1; i < 3; ++i) { if (V[i]->sx<minx) minx=V[i]->sx; if (V[i]->sx>maxx) maxx=V[i]->sx; if (V[i]->sy<miny) miny=V[i]->sy; if (V[i]->sy>maxy) maxy=V[i]->sy; }
    if (maxx < 0 || minx > (C->w<<16) || maxy < 0 || miny > (C->h<<16)) return;
    const int fastMode = C->charFast;
    const int needSpec = (fastMode == 0) && (T->hasSpec != 0) && (hA != 0);
    const int use16 = (C->fb16 != 0);
    int triLitR = S->litR, triLitG = S->litG, triLitB = S->litB;
    if (fastMode == 2) triLitFromLz(S, A, B, D, &triLitR, &triLitG, &triLitB);

    /* Early pixel-bbox reject + 1-cycle ARMv6 SMULWB/SMLAWB tiny-triangle path (~90% of all fighter tris!) */
    {
        int X0 = (minx + 0x7FFF) >> 16, X1 = (maxx - 0x8000) >> 16, Y0 = (miny + 0x7FFF) >> 16, Y1 = (maxy - 0x8000) >> 16;
        if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0; if (X1 >= C->w) X1 = C->w - 1; if (Y1 >= C->h) Y1 = C->h - 1;
        if (X1 < X0 || Y1 < Y0) return;
        if (!blend) expandCharBbox(X0, Y0, X1, Y1);
        if (X1 - X0 < 10 && Y1 - Y0 < 10 && (maxx - minx) < (11 << 16) && (maxy - miny) < (11 << 16)) {
            s32 X0q = A->sx >> 12, Y0q = A->sy >> 12, X1q = B->sx >> 12, Y1q = B->sy >> 12, X2q = D->sx >> 12, Y2q = D->sy >> 12;
            s32 ar = (X1q - X0q) * (Y2q - Y0q) - (X2q - X0q) * (Y1q - Y0q);                       /* < 0, -ar < 32768 */
            if (ar >= 0) return;
            C->st.trisDrawn++;
            int lev = -1, lw = 0, lh = 0, wmask = 0, hmask = 0, bil = C->bilinear, isTiled = 0; const u8 *lp = 0, *ap = 0; const u16* dp16 = 0;
            int tl0 = (Y2q - Y1q) > 0 || ((Y2q - Y1q) == 0 && (X2q - X1q) < 0), tl1 = (Y0q - Y2q) > 0 || ((Y0q - Y2q) == 0 && (X0q - X2q) < 0), tl2 = (Y1q - Y0q) > 0 || ((Y1q - Y0q) == 0 && (X1q - X0q) < 0);
            s32 ex0 = (Y1q - Y2q) << 4, ex1 = (Y2q - Y0q) << 4, ex2 = -(ex0 + ex1), ey0 = (X2q - X1q) << 4, ey1 = (X0q - X2q) << 4, ey2 = -(ey0 + ey1);
            s32 pxq = (X0 << 4) + 8, pyq = (Y0 << 4) + 8;
            s32 e0r = (X1q - pxq) * (Y2q - pyq) - (X2q - pxq) * (Y1q - pyq), e1r = (X2q - pxq) * (Y0q - pyq) - (X0q - pxq) * (Y2q - pyq), e2r = ar - e0r - e1r;
            int lzA = clz32((u32)(-ar)); u32 rA = rcp61f(((u32)(-ar)) << lzA); int shA = 45 - lzA;
            /* invAr ~= 2^30 / (-ar): fits in signed s32 even for -ar==1 -> 1-cycle SMULWB barycentrics in Q14 [0..16384]! */
            s32 invAr = (shA > 14) ? (s32)(rA >> (shA - 14)) : (s32)(rA << (14 - shA));
            e0r -= tl0; e1r -= tl1; e2r -= tl2;
            s32 izA = A->iz, diz1 = (B->iz - izA) << 2, diz2 = (D->iz - izA) << 2;
            int maxZq = izA; if (B->iz > maxZq) maxZq = B->iz; if (D->iz > maxZq) maxZq = D->iz; maxZq >>= 10;
            s32 uA = A->u, du1_2 = (B->u - uA) << 2, du2_2 = (D->u - uA) << 2;
            s32 vA = A->v, dv1_2 = (B->v - vA) << 2, dv2_2 = (D->v - vA) << 2;
            const int flatTinyL = (fastMode == 1 && (X1 - X0) <= 5 && (Y1 - Y0) <= 5);
            s32 fLx = 0, fLy = 0, fLz = 0;
            s32 L0[3] = {0,0,0}, dL1[3] = {0,0,0}, dL2[3] = {0,0,0};
            s32 H0[3] = {0,0,0}, dH1[3] = {0,0,0}, dH2[3] = {0,0,0};
            int pix = 0;
            for (int Y = Y0; Y <= Y1; ++Y, e0r += ey0, e1r += ey1, e2r += ey2) {
                s32 e0 = e0r, e1 = e1r, e2 = e2r;
                u32* fbr = use16 ? 0 : (C->fb + Y * C->w);
                u16* fbr16 = use16 ? (C->fb16 + Y * C->w) : 0;
                u16* zbr = C->zb + Y * C->w;
                for (int X = X0; X <= X1; ++X, e0 += ex0, e1 += ex1, e2 += ex2) {
                    if ((e0 & e1 & e2) >= 0 || maxZq <= zbr[X]) continue;
                    s32 w0 = smulwb(invAr, -(e0 + tl0));
                    s32 w1 = smulwb(invAr, -(e1 + tl1));
                    s32 w2 = 16384 - w0 - w1;
                    s32 iz = smlawb(smlawb(izA, diz1, w1), diz2, w2);
                    int zq = iz >> 10; if (zq <= zbr[X]) continue;
                    if (lev < 0) {
                        /* Fast 32-bit numerator + invAr mip level (zero 64-bit numerator muls!) */
                        s32 du1 = B->u - uA, du2 = D->u - uA;
                        s32 dv1 = B->v - vA, dv2 = D->v - vA;
                        s32 dy2 = Y2q - Y0q, dy1 = Y1q - Y0q, dx1 = X1q - X0q, dx2 = X2q - X0q;
                        s32 dudx = (s32)((-(s64)(du1 * dy2 - du2 * dy1) * (s64)invAr) >> 22);
                        s32 dudy = (s32)((-(s64)(du2 * dx1 - du1 * dx2) * (s64)invAr) >> 22);
                        s32 dvdx = (s32)((-(s64)(dv1 * dy2 - dv2 * dy1) * (s64)invAr) >> 22);
                        s32 dvdy = (s32)((-(s64)(dv2 * dx1 - dv1 * dx2) * (s64)invAr) >> 22);
                        s64 tux = ((s64)dudx * T->w) >> 16, tvx = ((s64)dvdx * T->h) >> 16;
                        s64 tuy = ((s64)dudy * T->w) >> 16, tvy = ((s64)dvdy * T->h) >> 16;
                        s64 mx = tux*tux + tvx*tvx, my = tuy*tuy + tvy*tvy; s64 m = mx > my ? mx : my;
                        int l = (ilog2q4((u64)m) / 2) - 64 + C->lodBias; lev = (l + 8) >> 4;
                        if (l + 8 < 0 || lev < 0) lev = 0; if (lev >= T->nlev) lev = T->nlev - 1;
                        if (fastMode == 2) {
                            int dLev = (lev < T->dif565Shift) ? T->dif565Shift : lev;
                            if (dLev < T->nlev && T->dif565[dLev]) { lev = dLev; dp16 = T->dif565[dLev]; }
                        }
                        lw = T->lw - lev; if (lw < 0) lw = 0; lh = T->lh - lev; if (lh < 0) lh = 0;
                        lp = T->lev[lev]; ap = T->alpha[lev]; wmask = (1 << lw) - 1; hmask = (1 << lh) - 1;
                        isTiled = ((dp16 != 0 || T->tiled != 0) && lw >= 2 && lh >= 2) ? 1 : 0;
                        if (fastMode < 2) {
                            if (flatTinyL) {
                                fLx = ((s32)A->L[0] + B->L[0] + D->L[0]) * 341;
                                fLy = ((s32)A->L[1] + B->L[1] + D->L[1]) * 341;
                                fLz = ((s32)A->L[2] + B->L[2] + D->L[2]) * 341;
                            } else {
                                for (int i = 0; i < 3; ++i) {
                                    L0[i] = (s32)A->L[i] << 10;
                                    dL1[i] = ((s32)B->L[i] - (s32)A->L[i]) << 12;
                                    dL2[i] = ((s32)D->L[i] - (s32)A->L[i]) << 12;
                                }
                                if (needSpec) for (int i = 0; i < 3; ++i) {
                                    H0[i] = (s32)hA[i] << 10;
                                    dH1[i] = ((s32)hB[i] - (s32)hA[i]) << 12;
                                    dH2[i] = ((s32)hD[i] - (s32)hA[i]) << 12;
                                }
                            }
                        }
                    }
                    s32 u = smlawb(smlawb(uA, du1_2, w1), du2_2, w2);
                    s32 v = smlawb(smlawb(vA, dv1_2, w1), dv2_2, w2);
                    u32 dst = blend ? (use16 ? rgb565_to_888(fbr16[X]) : fbr[X]) : 0u;
                    u32 col;
                    if (fastMode == 2) {
                        col = dp16 ? shadeCharFastLit565(triLitR, triLitG, triLitB, dp16, ap, lw, lh, wmask, hmask, isTiled, blend, u, v, dst)
                                   : shadeCharFastLit(triLitR, triLitG, triLitB, lp, ap, lw, lh, wmask, hmask, isTiled, blend, u, v, dst);
                    } else if (flatTinyL) {
                        col = shadeChar(S, lp, ap, lw, lh, wmask, hmask, bil, blend, 0, isTiled, u, v, fLx, fLy, fLz, 0, 0, 0, dst);
                    } else {
                        s32 Lx = smlawb(smlawb(L0[0], dL1[0], w1), dL2[0], w2);
                        s32 Ly = smlawb(smlawb(L0[1], dL1[1], w1), dL2[1], w2);
                        s32 Lz = smlawb(smlawb(L0[2], dL1[2], w1), dL2[2], w2);
                        s32 Hx = 0, Hy = 0, Hz = 0;
                        if (needSpec) {
                            Hx = smlawb(smlawb(H0[0], dH1[0], w1), dH2[0], w2);
                            Hy = smlawb(smlawb(H0[1], dH1[1], w1), dH2[1], w2);
                            Hz = smlawb(smlawb(H0[2], dH1[2], w1), dH2[2], w2);
                        }
                        col = shadeChar(S, lp, ap, lw, lh, wmask, hmask, bil, blend, needSpec, isTiled, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
                    }
                    if (use16) fbr16[X] = rgb888_to_565(col); else fbr[X] = col;
                    if (!blend) zbr[X] = (u16)zq;
                    ++pix;
                }
            }
            C->st.pixels += pix;
            return;
        }
    }
    u64 a = (u64)(-area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u<<29)) return;
    u32 recip = rcp61((u32)(an << 2));          /* = 2^59/an (an in [2^29,2^30)) */
    s64 ay = y2-y0, by = y1-y0, ax = x1-x0, bx = x2-x0;
    /* perspective channels: iz<<4, u*iz, v*iz (uz/vz computed lazily ONLY for large >10x10 tris!) */
    s32 p0[3] = { A->iz<<4, (s32)(((s64)A->u * A->iz) >> 16), (s32)(((s64)A->v * A->iz) >> 16) };
    s32 p1[3] = { B->iz<<4, (s32)(((s64)B->u * B->iz) >> 16), (s32)(((s64)B->v * B->iz) >> 16) };
    s32 p2[3] = { D->iz<<4, (s32)(((s64)D->u * D->iz) >> 16), (s32)(((s64)D->v * D->iz) >> 16) };
    s32 gx8[3], gy8[3];
    for (int c = 0; c < 3; ++c) { s64 d1 = (s64)p1[c]-p0[c], d2 = (s64)p2[c]-p0[c];
        gx8[c] = gradq(d1*ay - d2*by, recip, k, GF, 1); gy8[c] = gradq(d2*ax - d1*bx, recip, k, GF, 1); }
    /* affine channels: L(3), H(3) (Q14 << 10 = Q24) — skip unused channels for huge free ARM11 speedup! */
    s32 c0[6] = {0,0,0,0,0,0}, gx[6] = {0,0,0,0,0,0}, gy[6] = {0,0,0,0,0,0};
    if (fastMode < 2) {
        for (int i = 0; i < 3; ++i) {
            s32 l0 = (s32)A->L[i]<<10, l1 = (s32)B->L[i]<<10, l2 = (s32)D->L[i]<<10;
            c0[i] = l0;
            s64 d1 = (s64)l1-l0, d2 = (s64)l2-l0; gx[i] = gradq(d1*ay - d2*by, recip, k, 0, 1); gy[i] = gradq(d2*ax - d1*bx, recip, k, 0, 1);
            if (needSpec) {
                s32 h0 = (s32)hA[i]<<10, h1 = (s32)hB[i]<<10, h2 = (s32)hD[i]<<10;
                c0[3+i] = h0;
                d1 = (s64)h1-h0; d2 = (s64)h2-h0; gx[3+i] = gradq(d1*ay - d2*by, recip, k, 0, 1); gy[3+i] = gradq(d2*ax - d1*bx, recip, k, 0, 1);
            }
        }
    }
    int lev = triLevel(C, T, A, B, D, recip, k);
    const u16* dp16 = 0;
    if (fastMode == 2) {
        int dLev = (lev < T->dif565Shift) ? T->dif565Shift : lev;
        if (dLev < T->nlev && T->dif565[dLev]) { lev = dLev; dp16 = T->dif565[dLev]; }
    }
    int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
    const u8* lp = T->lev[lev]; const u8* ap = T->alpha[lev];
    int wmask = (1 << lw) - 1, hmask = (1 << lh) - 1, bil = C->bilinear;
    const int isTiled = (T->tiled != 0 && lw >= 2 && lh >= 2) ? 1 : 0;
    const TV *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy < a_->sy) { tmp=a_; a_=b_; b_=tmp; } if (c_->sy < b_->sy) { tmp=b_; b_=c_; c_=tmp; } if (b_->sy < a_->sy) { tmp=a_; a_=b_; b_=tmp; }
    s32 ys = (a_->sy + 0x7FFF) >> 16, ye = (c_->sy + 0x7FFF) >> 16;
    if (ys < 0) ys = 0; if (ye > C->h) ye = C->h; if (ys >= ye) return;
    s32 slAC = (c_->sy != a_->sy) ? ratio16(c_->sx - a_->sx, c_->sy - a_->sy) : 0;
    s32 slAB = (b_->sy != a_->sy) ? ratio16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    s32 slBC = (c_->sy != b_->sy) ? ratio16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    C->st.trisDrawn++;
    int pix = 0, lastY = -1; s64 r0 = 0, r1 = 0, r2 = 0; u32 lb[6] = {0,0,0,0,0,0};
    const int nAff = (fastMode == 2) ? 0 : (needSpec ? 6 : 3);
    for (int y = ys; y < ye; ++y) {
        s64 yc = ((s64)y << 16) + 0x8000;
        s32 xa = a_->sx + (s32)(((yc - a_->sy) * slAC) >> 16), xb;
        if (yc < b_->sy) xb = a_->sx + (s32)(((yc - a_->sy) * slAB) >> 16); else xb = b_->sx + (s32)(((yc - b_->sy) * slBC) >> 16);
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16; if (xi0 < 0) xi0 = 0; if (xi1 > C->w) xi1 = C->w; if (xi0 >= xi1) continue;
        if (lastY < 0) {
            s64 dyp = yc - y0, dx00 = 0x8000 - x0;
            r0 = ((s64)p0[0] << GF) + ((dyp * gy8[0]) >> 16); r1 = ((s64)p0[1] << GF) + ((dyp * gy8[1]) >> 16); r2 = ((s64)p0[2] << GF) + ((dyp * gy8[2]) >> 16);
            for (int c = 0; c < nAff; ++c) lb[c] = (u32)(c0[c] + (s32)((dx00 * gx[c]) >> 16) + (s32)((dyp * gy[c]) >> 16));
        } else {
            int dy = y - lastY; r0 += (s64)gy8[0] * dy; r1 += (s64)gy8[1] * dy; r2 += (s64)gy8[2] * dy;
            for (int c = 0; c < nAff; ++c) lb[c] += (u32)gy[c] * (u32)dy;
        }
        lastY = y;
        s64 dxp = (((s64)xi0 << 16) + 0x8000) - x0;
        s32 Lx = 0, Ly = 0, Lz = 0, Hx = 0, Hy = 0, Hz = 0;
        if (fastMode < 2) {
            Lx = (s32)(lb[0] + (u32)gx[0] * (u32)xi0); Ly = (s32)(lb[1] + (u32)gx[1] * (u32)xi0); Lz = (s32)(lb[2] + (u32)gx[2] * (u32)xi0);
            if (needSpec) { Hx = (s32)(lb[3] + (u32)gx[3] * (u32)xi0); Hy = (s32)(lb[4] + (u32)gx[4] * (u32)xi0); Hz = (s32)(lb[5] + (u32)gx[5] * (u32)xi0); }
        }
        s64 r0x = r0 + ((dxp * gx8[0]) >> 16), r1x = r1 + ((dxp * gx8[1]) >> 16), r2x = r2 + ((dxp * gx8[2]) >> 16);
        s32 izs = (s32)(r0x >> GF), us = 0, vs = 0; int haveStart = 0;
        u32* fbr = use16 ? 0 : (C->fb + y * C->w);
        u16* fbr16 = use16 ? (C->fb16 + y * C->w) : 0;
        u16* zbr = C->zb + y * C->w;
        int x = xi0;
        while (x < xi1) {
            int n = xi1 - x; if (n > 8) n = 8;
            s64 r0e = r0x + (s64)gx8[0] * n, r1e = r1x + (s64)gx8[1] * n, r2e = r2x + (s64)gx8[2] * n;
            s32 ize = (s32)(r0e >> GF);
            s32 diz = rcpSpan(ize - izs, n);
            int vis = 0; { s32 zz = izs; for (int i = 0; i < n; ++i) { if ((zz >> 14) > zbr[x+i]) { vis = 1; break; } zz += diz; } }
            if (!vis) {
                x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0;
                if (fastMode < 2) { Lx += gx[0]*n; Ly += gx[1]*n; Lz += gx[2]*n; if (needSpec) { Hx += gx[3]*n; Hy += gx[4]*n; Hz += gx[5]*n; } }
                continue;
            }
            s32 ue, ve;
            if (!haveStart) uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
            uvdiv((s32)(r1e >> GF), (s32)(r2e >> GF), ize >> 4, &ue, &ve);
            s32 du = rcpSpan(ue - us, n), dv = rcpSpan(ve - vs, n);
            s32 iz4 = izs, u = us, v = vs;
            C->st.spans++;
            if (fastMode == 2) {
                for (int i = 0; i < n; ++i, ++x) {
                    int zq = iz4 >> 14;
                    if (zq > zbr[x]) {
                        u32 dst = blend ? (use16 ? rgb565_to_888(fbr16[x]) : fbr[x]) : 0u;
                        u32 col = dp16 ? shadeCharFastLit565(triLitR, triLitG, triLitB, dp16, ap, lw, lh, wmask, hmask, isTiled, blend, u, v, dst)
                                       : shadeCharFastLit(triLitR, triLitG, triLitB, lp, ap, lw, lh, wmask, hmask, isTiled, blend, u, v, dst);
                        if (use16) fbr16[x] = rgb888_to_565(col); else fbr[x] = col;
                        if (!blend) zbr[x] = (u16)zq;
                        ++pix;
                    }
                    iz4 += diz; u += du; v += dv;
                }
            } else if (!needSpec) {
                for (int i = 0; i < n; ++i, ++x) {
                    int zq = iz4 >> 14;
                    if (zq > zbr[x]) {
                        u32 dst = blend ? (use16 ? rgb565_to_888(fbr16[x]) : fbr[x]) : 0u;
                        u32 col = shadeChar(S, lp, ap, lw, lh, wmask, hmask, bil, blend, 0, isTiled, u, v, Lx, Ly, Lz, 0, 0, 0, dst);
                        if (use16) fbr16[x] = rgb888_to_565(col); else fbr[x] = col;
                        if (!blend) zbr[x] = (u16)zq;
                        ++pix;
                    }
                    iz4 += diz; u += du; v += dv; Lx += gx[0]; Ly += gx[1]; Lz += gx[2];
                }
            } else {
                for (int i = 0; i < n; ++i, ++x) {
                    int zq = iz4 >> 14;
                    if (zq > zbr[x]) {
                        u32 dst = blend ? (use16 ? rgb565_to_888(fbr16[x]) : fbr[x]) : 0u;
                        u32 col = shadeChar(S, lp, ap, lw, lh, wmask, hmask, bil, blend, 1, isTiled, u, v, Lx, Ly, Lz, Hx, Hy, Hz, dst);
                        if (use16) fbr16[x] = rgb888_to_565(col); else fbr[x] = col;
                        if (!blend) zbr[x] = (u16)zq;
                        ++pix;
                    }
                    iz4 += diz; u += du; v += dv; Lx += gx[0]; Ly += gx[1]; Lz += gx[2]; Hx += gx[3]; Hy += gx[4]; Hz += gx[5];
                }
            }
            r0x = r0e; r1x = r1e; r2x = r2e; us = ue; vs = ve; izs = ize; haveStart = 1;
        }
    }
    C->st.pixels += pix;
}

/* frustum clip in camera space (near + 4 guard-band planes: |x|<=gx*z, |y|<=gy*z).
   ARMv6 1-cycle smulwb fast path when z < 4096 cm (99.9% of vertices -> zero 64-bit multiplies!). */
static inline s16 outcodeCam(const BL4Ctx* C, const s32 c[3]) {
    s32 z = c[2]; int oc = 0; if (z < NEAR16) oc |= 1;
    if ((u32)z < (1u << 28) && (u32)C->gx < (4u << 16) && (u32)C->gy < (4u << 16)) {
        s32 gx = smulwb(z, C->gx >> 3) << 3;
        s32 gy = smulwb(z, C->gy >> 3) << 3;
        if (c[0] > gx) oc |= 2; if (c[0] < -gx) oc |= 4; if (c[1] > gy) oc |= 8; if (c[1] < -gy) oc |= 16;
        return (s16)oc;
    }
    s64 gx64 = ((s64)C->gx * z) >> 16;
    s64 gy64 = ((s64)C->gy * z) >> 16;
    if ((s64)c[0] > gx64) oc |= 2; if ((s64)c[0] < -gx64) oc |= 4;
    if ((s64)c[1] > gy64) oc |= 8; if ((s64)c[1] < -gy64) oc |= 16;
    return (s16)oc;
}
static BL4_NOINLINE s16 outcodeCamExSlow(const BL4Ctx* C, s32 fx, s32 fy, const s32 c[3]) {
    const s32 z = c[2], x = c[0], y = c[1];
    int oc = 0;
    const s64 x64 = x, y64 = y;
    const s64 gx64 = ((s64)C->gx * z) >> 16;
    const s64 gy64 = ((s64)C->gy * z) >> 16;
    if (z < NEAR16) {
        oc |= 1;
        if (x64 > gx64) oc |= 2; if (x64 < -gx64) oc |= 4; if (y64 > gy64) oc |= 8; if (y64 < -gy64) oc |= 16;
        return (s16)oc;
    }
    const s64 sx64 = ((s64)fx * z) >> 16;
    const s64 sy64 = ((s64)fy * z) >> 16;
    if (x64 > gx64) oc |= (2 | 32); else if (x64 > sx64) oc |= 32;
    if (x64 < -gx64) oc |= (4 | 64); else if (x64 < -sx64) oc |= 64;
    if (y64 > gy64) oc |= (8 | 128); else if (y64 > sy64) oc |= 128;
    if (y64 < -gy64) oc |= (16 | 256); else if (y64 < -sy64) oc |= 256;
    return (s16)oc;
}
static BL4_FORCEINLINE s16 outcodeCamEx(const BL4Ctx* C, s32 fx, s32 fy, const s32 c[3]) {
    const s32 z = c[2], x = c[0], y = c[1];
    if ((u32)(z - NEAR16) < ((1u << 28) - (u32)NEAR16) && (u32)C->gx < (4u << 16) && (u32)C->gy < (4u << 16)) {
        const s32 sx = smulwb(z, fx >> 3) << 3;
        const s32 sy = smulwb(z, fy >> 3) << 3;
        if (x >= -sx && x <= sx && y >= -sy && y <= sy) return 0; /* >80% of visible scene verts: 2 SMULWB, 0 gx/gy! */
        const s32 gx = smulwb(z, C->gx >> 3) << 3;
        const s32 gy = smulwb(z, C->gy >> 3) << 3;
        int oc = 0;
        if (x > sx) oc |= (x > gx) ? (2 | 32) : 32;
        else if (x < -sx) oc |= (x < -gx) ? (4 | 64) : 64;
        if (y > sy) oc |= (y > gy) ? (8 | 128) : 128;
        else if (y < -sy) oc |= (y < -gy) ? (16 | 256) : 256;
        return (s16)oc;
    }
    return outcodeCamExSlow(C, fx, fy, c);
}
static s64 planeDistClip(const BL4Ctx* C, int pl, const TVClip* t) {
    s64 z = t->c[2];
    switch (pl) {
        case 0: return z - NEAR16;
        case 1: return (((s64)C->gx * z) >> 16) - (s64)t->c[0];
        case 2: return (((s64)C->gx * z) >> 16) + (s64)t->c[0];
        case 3: return (((s64)C->gy * z) >> 16) - (s64)t->c[1];
        default: return (((s64)C->gy * z) >> 16) + (s64)t->c[1];
    }
}
static BL4_NOINLINE int clipPoly5(const BL4Ctx* C, TVClip buf[2][10], int needH, TV* out, s16 outH[10][3]) {
    int n = 3, cur = 0;
    for (int pl = 0; pl < 5 && n >= 3; ++pl) {
        int m = 0; TVClip* in = buf[cur]; TVClip* o = buf[cur ^ 1];
        for (int i = 0; i < n; ++i) {
            TVClip* p = &in[i]; TVClip* q = &in[(i + 1 < n) ? (i + 1) : 0];
            s64 dp = planeDistClip(C, pl, p), dq = planeDistClip(C, pl, q);
            if (dp >= 0) o[m++] = *p;
            if ((dp >= 0) != (dq >= 0)) { s32 t = ratio16_64(dp, dp - dq); lerpTVClip(p, q, t, &o[m]); ++m; }
        }
        n = m; cur ^= 1;
    }
    if (n < 3) return 0;
    for (int i = 0; i < n; ++i) {
        TVClip* p = &buf[cur][i];
        if (p->c[2] < NEAR16) p->c[2] = NEAR16;
        out[i].u = p->u; out[i].v = p->v; out[i].oc = 0;
        out[i].L[0] = p->L[0]; out[i].L[1] = p->L[1]; out[i].L[2] = p->L[2];
        finishVtx(&C->cam, p->c, &out[i]);
        if (needH && outH) { outH[i][0] = p->H[0]; outH[i][1] = p->H[1]; outH[i][2] = p->H[2]; }
    }
    return n;
}
/* returns -1: all inside guard-band (draw i0,i1,i2 as is), 0: rejected (guard or true screen), n>=3: clipped polygon in out[]/outH[] */
static BL4_NOINLINE int clipTriIdx(const BL4Ctx* C, int i0, int i1, int i2, int needH, TV* out, s16 outH[10][3]) {
    const TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
    int o0 = a->oc, o1 = b->oc, o2 = c->oc;
    if (o0 & o1 & o2) return 0;
    if (!((o0 | o1 | o2) & 31)) return -1;
    TVClip buf[2][10]; int idx3[3] = { i0, i1, i2 };
    for (int j = 0; j < 3; ++j) {
        int vi = idx3[j]; const TV* v = &g_tv[vi];
        buf[0][j].c[0] = g_tvCam[vi][0]; buf[0][j].c[1] = g_tvCam[vi][1]; buf[0][j].c[2] = g_tvCam[vi][2];
        buf[0][j].u = v->u; buf[0][j].v = v->v;
        buf[0][j].L[0] = v->L[0]; buf[0][j].L[1] = v->L[1]; buf[0][j].L[2] = v->L[2];
        if (needH) { buf[0][j].H[0] = g_tvH[vi][0]; buf[0][j].H[1] = g_tvH[vi][1]; buf[0][j].H[2] = g_tvH[vi][2]; }
        else { buf[0][j].H[0] = buf[0][j].H[1] = buf[0][j].H[2] = 0; }
    }
    return clipPoly5(C, buf, needH, out, outH);
}
static BL4_NOINLINE int clipFastTri(const BL4Ctx* C, const FastVtx* fv, int i0, int i1, int i2, const s32 cam3[3][3], FastVtx* out) {
    TVClip buf[2][10]; int idx3[3] = { i0, i1, i2 };
    for (int j = 0; j < 3; ++j) {
        int vi = idx3[j]; const FastVtx* v = &fv[vi];
        buf[0][j].c[0] = cam3[j][0]; buf[0][j].c[1] = cam3[j][1]; buf[0][j].c[2] = cam3[j][2];
        buf[0][j].u = (s32)v->u12 << 4; buf[0][j].v = (s32)v->v12 << 4;
        buf[0][j].L[0] = 0; buf[0][j].L[1] = 0; buf[0][j].L[2] = v->Lz;
        buf[0][j].H[0] = buf[0][j].H[1] = buf[0][j].H[2] = 0;
    }
    TV poly[10];
    int n = clipPoly5(C, buf, 0, poly, 0);
    for (int i = 0; i < n; ++i) {
        out[i].sx4 = (s16)(poly[i].sx >> 12); out[i].sy4 = (s16)(poly[i].sy >> 12);
        out[i].iz = poly[i].iz;
        out[i].u12 = (s16)(poly[i].u >> 4); out[i].v12 = (s16)(poly[i].v >> 4);
        out[i].Lz = poly[i].L[2]; out[i].oc = 0;
    }
    return n;
}
static BL4_NOINLINE int clipLitTri(const BL4Ctx* C, const LitVtx* lv, int i0, int i1, int i2, const s32 cam3[3][3], LitVtx* out) {
    TVClip buf[2][10]; int idx3[3] = { i0, i1, i2 };
    for (int j = 0; j < 3; ++j) {
        int vi = idx3[j]; const LitVtx* v = &lv[vi];
        buf[0][j].c[0] = cam3[j][0]; buf[0][j].c[1] = cam3[j][1]; buf[0][j].c[2] = cam3[j][2];
        buf[0][j].u = (s32)v->u12 << 4; buf[0][j].v = (s32)v->v12 << 4;
        buf[0][j].L[0] = buf[0][j].L[1] = buf[0][j].L[2] = 0;
        buf[0][j].H[0] = buf[0][j].H[1] = buf[0][j].H[2] = 0;
    }
    TV poly[10];
    int n = clipPoly5(C, buf, 0, poly, 0);
    const u8 b0 = lv[i0].b0;
    for (int i = 0; i < n; ++i) {
        out[i].sx4 = (s16)(poly[i].sx >> 12); out[i].sy4 = (s16)(poly[i].sy >> 12);
        out[i].iz = poly[i].iz;
        out[i].u12 = (s16)(poly[i].u >> 4); out[i].v12 = (s16)(poly[i].v >> 4);
        out[i].oc = 0; out[i].b0 = b0; out[i].pad = 0;
    }
    return n;
}
static void submitChar(BL4Ctx* C, int i0, int i1, int i2, int needSpec, const BL4Tex* T, int blend, const Shade* S) {
    TV poly[10]; s16 polyH[10][3];
    int n = clipTriIdx(C, i0, i1, i2, needSpec, poly, needSpec ? polyH : 0);
    if (n < 0) {
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (!a->iz) finishVtx(&C->cam, g_tvCam[i0], a);
        if (!b->iz) finishVtx(&C->cam, g_tvCam[i1], b);
        if (!c->iz) finishVtx(&C->cam, g_tvCam[i2], c);
        rasterTri(C, a, b, c,
                  needSpec ? g_tvH[i0] : 0, needSpec ? g_tvH[i1] : 0, needSpec ? g_tvH[i2] : 0, T, blend, S);
        return;
    }
    for (int i = 1; i + 1 < n; ++i)
        rasterTri(C, &poly[0], &poly[i], &poly[i+1],
                  needSpec ? polyH[0] : 0, needSpec ? polyH[i] : 0, needSpec ? polyH[i+1] : 0, T, blend, S);
}

/* ------------------------------------------------------------ draw model + shared skin & bone-cam cache */
struct BL4SkinSlot {
    const BL4Model* m; const BL4Pose* P; s32 place[12]; int valid; M34 SW[BL4_MAXBONES];
    s32 WZ[BL4_MAXBONES][4]; /* packed Q15 world-Z row {r0,r1,r2,tz} for 4-cycle floor contact clamp! */
    int preValid; s32 preCam[12]; s32 preWL[3]; int preMode; int preNeedSpec; int preHasHB; int preAllIn;
    M34Q15 CBMQ[BL4_MAXBONES]; s16 LB[BL4_MAXBONES][3]; s16 HB[BL4_MAXBONES][3]; s32 EB[BL4_MAXBONES][3];
};
static BL4SkinSlot g_swCache[2];
static int g_swNext = 0;

/* Conservative 100%-exact fighter guard-band test (~35 active bone joints + 72 cm pad vs 49.3 cm max vert-to-joint!).
 * When 1 (~95% of combat frames), skips outcodeCam() on all ~5,400 verts & clip branches on all ~7,400 tris! */
static BL4_NOINLINE int computeSkinAllInGuard(const BL4Ctx* C, const BL4Model* m, const BL4Pose* P, const s32* place, const M34 camM) {
    if ((u32)C->gx >= (4u << 16) || (u32)C->gy >= (4u << 16)) return 0;
    M34 cp; BL4_MatMul(camM, place, cp);
    s32 x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF, z0 = 0x7FFFFFFF;
    int any = 0;
    const int nb = m->nBones;
    for (int i = 0; i < nb; ++i) {
        if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue;
        const s32* w = P->W[i];
        s32 jx = w[3], jy = w[7], jz = w[11];
        s32 cx = (s32)(((s64)cp[0]*jx + (s64)cp[1]*jy + (s64)cp[2]*jz) >> 16) + cp[3];
        s32 cy = (s32)(((s64)cp[4]*jx + (s64)cp[5]*jy + (s64)cp[6]*jz) >> 16) + cp[7];
        s32 cz = (s32)(((s64)cp[8]*jx + (s64)cp[9]*jy + (s64)cp[10]*jz) >> 16) + cp[11];
        if (cx < x0) x0 = cx; if (cx > x1) x1 = cx;
        if (cy < y0) y0 = cy; if (cy > y1) y1 = cy;
        if (cz < z0) z0 = cz;
        any = 1;
    }
    if (!any) return 0;
    const s32 pad = (m->maxBoneDist >= (42 << 16) && m->maxBoneDist <= (72 << 16)) ? m->maxBoneDist : (72 << 16);
    const s32 zSafe = z0 - pad;
    if (zSafe < NEAR16 || (u32)zSafe >= (1u << 27)) { expandCharBbox(0, 0, C->w - 1, C->h - 1); return 0; }
    /* Wide 2x guard band when zSafe >= 40 cm & foc <= 512: guarantees |sx4|,|sy4| <= 12,800 (s16 diff <= 25,600 < 32,767!)
     * Keeps live close-combat frames (d=120..185 cm) on 0-clip skinFastVtxAllIn_ARM + drawFastTrisAllIn! */
    const int wideOk = (zSafe >= (40 << 16) && C->cam.foc <= 512 && C->w <= BL4_MAX_W && C->h <= BL4_MAX_H);
    const s32 gxLim = wideOk ? (C->gx << 1) : C->gx;
    const s32 gyLim = wideOk ? (C->gy << 1) : C->gy;
    const s32 gx = (s32)(((s64)gxLim * zSafe) >> 16);
    const s32 gy = (s32)(((s64)gyLim * zSafe) >> 16);
    /* Project fighter camera bbox ONCE per fighter -> kills 21,000+ per-triangle expandCharBbox branches/frame! */
    if (zSafe < (160 << 16)) {
        const int lz = clz32((u32)zSafe);
        const s32 iz = (s32)(rcp61f((u32)zSafe << lz) >> (15 - lz));
        const s32 foc = C->cam.foc;
        int bx0 = (C->cam.cx + (s32)((((s64)(x0 - pad) * iz) >> 30) * foc)) >> 16;
        int bx1 = (C->cam.cx + (s32)((((s64)(x1 + pad) * iz) >> 30) * foc)) >> 16;
        int by0 = (C->cam.cy - (s32)((((s64)(y1 + pad) * iz) >> 30) * foc)) >> 16;
        int by1 = (C->cam.cy - (s32)((((s64)(y0 - pad) * iz) >> 30) * foc)) >> 16;
        if (bx0 < 0) bx0 = 0; if (bx1 >= C->w) bx1 = C->w - 1;
        if (by0 < 0) by0 = 0; if (by1 >= C->h) by1 = C->h - 1;
        if (bx0 <= bx1 && by0 <= by1) expandCharBbox(bx0, by0, bx1, by1);
    }
    if (x0 - pad < -gx || x1 + pad > gx || y0 - pad < -gy || y1 + pad > gy) return 0;
    return 1;
}

void BL4_BeginFrame(BL4Ctx* C) {
    g_swCache[0].valid = 0; g_swCache[1].valid = 0;
    g_swCache[0].preValid = 0; g_swCache[1].preValid = 0;
    g_hizValid = 0;
    g_zbCleanCleared = 0;
    g_chBx0 = (C && C->w > 0) ? C->w : BL4_MAX_W;
    g_chBy0 = (C && C->h > 0) ? C->h : BL4_MAX_H;
    g_chBx1 = -1; g_chBy1 = -1;
}

static BL4SkinSlot* getSkinSlot(const BL4Model* m, const BL4Pose* P, const s32* place) {
    for (int s = 0; s < 2; ++s) {
        if (g_swCache[s].valid && g_swCache[s].m == m && g_swCache[s].P == P) {
            int eq = 1;
            for (int k = 0; k < 12; ++k) if (g_swCache[s].place[k] != place[k]) { eq = 0; break; }
            if (eq) return &g_swCache[s];
        }
    }
    BL4SkinSlot* sl = &g_swCache[g_swNext & 1];
    g_swNext ^= 1;
    sl->m = m; sl->P = P; sl->valid = 1; sl->preValid = 0;
    for (int k = 0; k < 12; ++k) sl->place[k] = place[k];
    int nb = m->nBones;
    const int isYaw = (place[2] == 0 && place[6] == 0 && place[8] == 0 && place[9] == 0 && place[10] == 65536);
    for (int i = 0; i < nb; ++i) {
        if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue; /* skip unused facial/helper bones! */
        M34 t; BL4_MatMul(P->W[i], m->invBind[i], t);
        if (isYaw) matMulYaw(place, t, sl->SW[i]);
        else       BL4_MatMul(place, t, sl->SW[i]);
        const s32* sm = sl->SW[i];
        sl->WZ[i][0] = clamp15(sm[8]);
        sl->WZ[i][1] = clamp15(sm[9]);
        sl->WZ[i][2] = clamp15(sm[10]);
        sl->WZ[i][3] = sm[11];
    }
    return sl;
}

/* 4-cycle inline world-Z floor contact clamp in camera space (ONLY fires when C->floorClampOn && wz < floorClampZ!).
 * Guarantees 0.00 cm sinking underground on ALL vertices (back, cuffs, robes, heels, beard) with ZERO rigid floating! */
static BL4_FORCEINLINE void applyFloorClampCam(const s32 camZcol[3], s32 fz, s32 wz, s32 tc[3]) {
    if (wz < fz) {
        s32 dz = fz - wz;
        tc[0] += smulwb(dz, camZcol[0]) << 1;
        tc[1] += smulwb(dz, camZcol[1]) << 1;
        tc[2] += smulwb(dz, camZcol[2]) << 1;
    }
}

/* ============================================================ L1 Turbo 16-bit character kernels (16B FastVtx, 2-arg struct -> 0 spills!) */
static inline void finishFastVtx(const BL4Cam* cam, const s32 c[3], FastVtx* t) {
    int lz = clz32((u32)c[2]); s32 iz = (s32)(rcp61f((u32)c[2] << lz) >> (15 - lz));
    t->iz = iz;
    s32 sx, sy;
    if ((u32)(c[0] + (1 << 28)) < (1u << 29) && (u32)(c[1] + (1 << 28)) < (1u << 29)) {
        sx = cam->cx + smmul(c[0] << 2, iz) * cam->foc;
        sy = cam->cy - smmul(c[1] << 2, iz) * cam->foc;
    } else {
        sx = cam->cx + (s32)((((s64)c[0]*iz) >> 30) * cam->foc);
        sy = cam->cy - (s32)((((s64)c[1]*iz) >> 30) * cam->foc);
    }
    t->sx4 = (s16)((sx + 0x800) >> 12);
    t->sy4 = (s16)((sy + 0x800) >> 12);
}
static inline void triLitFromLzFast(const Shade* S, const FastVtx* A, const FastVtx* B, const FastVtx* D, int* litR, int* litG, int* litB) {
    s32 lzHalf = ((s32)A->Lz + (s32)B->Lz + (s32)D->Lz) >> 1; /* in [-24576..+24576], safe for s16 smulbb! */
    s32 lzAvg = smulbb(lzHalf, 341);
    int t16 = ((256 * (lzAvg >> 9)) + (1 << 22)) >> 7;
    if (t16 < 0) t16 = 0; else if (t16 > 65536) t16 = 65536;
    *litR = S->ambR + smulwb(t16, S->dltR);
    *litG = S->ambG + smulwb(t16, S->dltG);
    *litB = S->ambB + smulwb(t16, S->dltB);
}
struct FastTriCtx {
    const FastVtx *A, *B, *D;
    s32 ar;
    int X0, Y0, X1, Y1;
    const u16* dp16;
    int lw, lh;
    const Shade* S;
};
#if !BL4_ARMV6
static BL4_NOINLINE u16 shadeFast16MicroPx(const FastTriCtx* ft) {
    const FastVtx *A = ft->A, *B = ft->B, *D = ft->D;
    const int lw = ft->lw, lh = ft->lh;
    const int shU = 12 - lw, shV = 12 - lh, wm = (1 << lw) - 1, hm = (1 << lh) - 1;
    int tx = smulwb(((s32)A->u12 + (s32)B->u12 + (s32)D->u12) >> shU, 341 << 6) & wm;
    int ty = smulwb(((s32)A->v12 + (s32)B->v12 + (s32)D->v12) >> shV, 341 << 6) & hm;
    u16 p = (lw == 8 && lh == 8) ? ft->dp16[tile4x4_idx(tx, ty, 8)] : ft->dp16[(ty << lw) + tx];
    int lR, lG, lB; triLitFromLzFast(ft->S, A, B, D, &lR, &lG, &lB);
    int r5 = usat5_s12(smulbb((s32)(p >> 11), lR + (lR >> 5)));
    int g6 = usat6_s12(smulbb((s32)((p >> 5) & 63), lG + (lG >> 6)));
    int b5 = usat5_s12(smulbb((s32)(p & 31), lB + (lB >> 5)));
    return (u16)((r5 << 11) | (g6 << 5) | b5);
}
#endif
#if BL4_ARMV6
/* 0-spill ARMv6ZK micro-triangle (<=3x3) rasterizer + inline shade (v0.45.0):
 * Replaces 884B/50-spill rasterTriFast16Micro + 392B shadeFast16MicroPx (-800B in .text.hot!),
 * uses 12-bit register hitMask (0 hOff[9] stack array, 0 BL, branchless 4-insn top-left rule, 100% bit-exact!). */
static BL4_NOIPA __attribute__((used)) BL4_HOT int rasterTriFast16Micro_ARM(u16* fb16, u16* zb, int cw, const FastTriCtx* ft) __asm__("bl4_tri_micro16_arm");
static BL4_NOIPA __attribute__((used)) BL4_HOT int rasterTriFast16Micro_ARM(u16* fb16, u16* zb, int cw, const FastTriCtx* ft) {
    register u32 r0_v __asm__("r0") = (u32)fb16;
    register u32 r1_v __asm__("r1") = (u32)zb;
    register u32 r2_v __asm__("r2") = (u32)cw;
    register u32 r3_v __asm__("r3") = (u32)ft;
    __asm__ __volatile__(
        "sub    sp,  sp,  #48\n\t"
        "stmia  sp,  {r0, r1, r2, r3}\n\t"
        "ldmia  r3,  {r4, r5, r6, r7}\n\t"
        "ldr    r8,  [r4, #4]\n\t"
        "ldr    r9,  [r5, #4]\n\t"
        "ldr    r10, [r6, #4]\n\t"
        "asr    r8,  r8,  #10\n\t"
        "add    r8,  r8,  r9,  asr #10\n\t"
        "add    r8,  r8,  r10, asr #10\n\t"
        "mov    r9,  #0x5500\n\t"
        "orr    r9,  r9,  #0x40\n\t"
        "smulwb r8,  r8,  r9\n\t"
        "str    r8,  [sp, #16]\n\t"
        "add    lr,  r3,  #16\n\t"
        "ldmia  lr,  {r9, r10, r11, r12}\n\t"
        "mla    lr,  r10, r2,  r9\n\t"
        "str    lr,  [sp, #20]\n\t"
        "ldr    r4,  [r4]\n\t"
        "ldr    r5,  [r5]\n\t"
        "ldr    r6,  [r6]\n\t"
        "cmp    r9,  r11\n\t"
        "cmpeq  r10, r12\n\t"
        "bne    10f\n\t"
        /* Fast 1x1 path (callers already passed zq > zb[rowStart] -> 0 redundant DRAM Z-load!) */
        "lsl    r0,  r9,  #4\n\t"
        "add    r0,  r0,  #8\n\t"
        "lsl    r2,  r10, #4\n\t"
        "add    r2,  r2,  #8\n\t"
        "pkhbt  r0,  r0,  r2,  lsl #16\n\t"
        "ssub16 r2,  r6,  r5\n\t"
        "asr    r9,  r2,  #16\n\t"
        "sxth   r10, r2\n\t"
        "cmp    r9,  #0\n\t"
        "movgt  r9,  #1\n\t"
        "movlt  r9,  #0\n\t"
        "moveq  r9,  r10, lsr #31\n\t"
        "ssub16 r10, r5,  r0\n\t"
        "ssub16 r11, r6,  r0\n\t"
        "smusdx r10, r10, r11\n\t"
        "subs   r12, r10, r9\n\t"
        "movge  r0,  #0\n\t"
        "bge    99f\n\t"
        "ssub16 r2,  r4,  r6\n\t"
        "asr    r9,  r2,  #16\n\t"
        "sxth   r2,  r2\n\t"
        "cmp    r9,  #0\n\t"
        "movgt  r9,  #1\n\t"
        "movlt  r9,  #0\n\t"
        "moveq  r9,  r2,  lsr #31\n\t"
        "ssub16 r2,  r4,  r0\n\t"
        "smusdx r11, r11, r2\n\t"
        "subs   r12, r11, r9\n\t"
        "movge  r0,  #0\n\t"
        "bge    99f\n\t"
        "ssub16 r2,  r5,  r4\n\t"
        "asr    r9,  r2,  #16\n\t"
        "sxth   r2,  r2\n\t"
        "cmp    r9,  #0\n\t"
        "movgt  r9,  #1\n\t"
        "movlt  r9,  #0\n\t"
        "moveq  r9,  r2,  lsr #31\n\t"
        "sub    r7,  r7,  r10\n\t"
        "sub    r7,  r7,  r11\n\t"
        "subs   r7,  r7,  r9\n\t"
        "movge  r0,  #0\n\t"
        "bge    99f\n\t"
        "mov    r12, #1\n\t"
        "b      50f\n\t"
        /* General <=3x3 path (r9=X0, r10=Y0, r11=X1, r12=Y1, r4..r6=xy0..2, r7=ar, r8=zq, lr=rowStart) */
        "10:\n\t"
        "sub    r11, r11, r9\n\t"
        "add    r11, r11, #1\n\t"
        "sub    r12, r12, r10\n\t"
        "add    r12, r12, #1\n\t"
        "str    r11, [sp, #36]\n\t"
        "str    r12, [sp, #40]\n\t"
        "lsl    r0,  r9,  #4\n\t"
        "add    r0,  r0,  #8\n\t"
        "lsl    r2,  r10, #4\n\t"
        "add    r2,  r2,  #8\n\t"
        "pkhbt  r0,  r0,  r2,  lsl #16\n\t"
        /* Edge 0: xy1 -> xy2 */
        "ssub16 r2,  r6,  r5\n\t"
        "asr    r9,  r2,  #16\n\t"
        "sxth   r10, r2\n\t"
        "lsl    r11, r10, #4\n\t"
        "str    r11, [sp, #24]\n\t"
        "cmp    r9,  #0\n\t"
        "movgt  r12, #1\n\t"
        "movlt  r12, #0\n\t"
        "moveq  r12, r10, lsr #31\n\t"
        "rsb    r9,  r9,  #0\n\t"
        "lsl    r9,  r9,  #4\n\t"
        "ssub16 r10, r5,  r0\n\t"
        "ssub16 r11, r6,  r0\n\t"
        "smusdx r10, r10, r11\n\t"
        "sub    r3,  r10, r12\n\t"
        "sub    r7,  r7,  r10\n\t"
        /* Edge 1: xy2 -> xy0 (r9 = ex0, r11 = ssub16(xy2, pxy), r3 = e0r) */
        "ssub16 r2,  r4,  r6\n\t"
        "asr    r10, r2,  #16\n\t"
        "sxth   r2,  r2\n\t"
        "lsl    r12, r2,  #4\n\t"
        "str    r12, [sp, #28]\n\t"
        "ldr    r1,  [sp, #24]\n\t"
        "add    r1,  r1,  r12\n\t"
        "rsb    r1,  r1,  #0\n\t"
        "str    r1,  [sp, #32]\n\t"
        "cmp    r10, #0\n\t"
        "movgt  r12, #1\n\t"
        "movlt  r12, #0\n\t"
        "moveq  r12, r2,  lsr #31\n\t"
        "rsb    r10, r10, #0\n\t"
        "lsl    r10, r10, #4\n\t"
        "ssub16 r2,  r4,  r0\n\t"
        "smusdx r11, r11, r2\n\t"
        "sub    r7,  r7,  r11\n\t"
        /* Edge 2: xy0 -> xy1 (r4 STILL holds xy0! compute ssub16(xy1, xy0) before overwriting r4 = e1r!) */
        "ssub16 r2,  r5,  r4\n\t"
        "sub    r4,  r11, r12\n\t"
        "asr    r5,  r2,  #16\n\t"
        "sxth   r2,  r2\n\t"
        "cmp    r5,  #0\n\t"
        "movgt  r12, #1\n\t"
        "movlt  r12, #0\n\t"
        "moveq  r12, r2,  lsr #31\n\t"
        "sub    r5,  r7,  r12\n\t"
        /* Set up 0-spill <=3x3 scan: r0=zb+rowStart, r2=zq, r3=e0r, r4=e1r, r5=e2r, r6=ex0, r7=ex1, r12=hitMask=0 */
        "mov    r6,  r9\n\t"
        "mov    r7,  r10\n\t"
        "ldr    r0,  [sp, #4]\n\t"
        "ldr    r1,  [sp, #20]\n\t"
        "add    r0,  r0,  r1,  lsl #1\n\t"
        "ldr    r2,  [sp, #16]\n\t"
        "mov    r12, #0\n\t"
        "mov    r8,  #1\n\t"
        "str    r8,  [sp, #44]\n\t"
        "20:\n\t"
        "mov    r9,  r3\n\t"
        "mov    r10, r4\n\t"
        "mov    r11, r5\n\t"
        "ldr    r1,  [sp, #36]\n\t"
        "ldr    lr,  [sp, #44]\n\t"
        "22:\n\t"
        "and    r8,  r9,  r10\n\t"
        "ands   r8,  r8,  r11\n\t"
        "bpl    23f\n\t"
        "ldrh   r8,  [r0]\n\t"
        "cmp    r2,  r8\n\t"
        "orrgt  r12, r12, lr\n\t"
        "23:\n\t"
        "add    r0,  r0,  #2\n\t"
        "add    r9,  r9,  r6\n\t"
        "add    r10, r10, r7\n\t"
        "sub    r11, r11, r6\n\t"
        "sub    r11, r11, r7\n\t"
        "lsl    lr,  lr,  #1\n\t"
        "subs   r1,  r1,  #1\n\t"
        "bne    22b\n\t"
        "ldr    r1,  [sp, #40]\n\t"
        "subs   r1,  r1,  #1\n\t"
        "beq    29f\n\t"
        "str    r1,  [sp, #40]\n\t"
        "ldr    r8,  [sp, #8]\n\t"
        "ldr    r1,  [sp, #36]\n\t"
        "sub    r8,  r8,  r1\n\t"
        "add    r0,  r0,  r8,  lsl #1\n\t"
        "add    lr,  sp,  #24\n\t"
        "ldmia  lr,  {r8, r9, r10}\n\t"
        "add    r3,  r3,  r8\n\t"
        "add    r4,  r4,  r9\n\t"
        "add    r5,  r5,  r10\n\t"
        "ldr    r8,  [sp, #44]\n\t"
        "lsl    r8,  r8,  #4\n\t"
        "str    r8,  [sp, #44]\n\t"
        "b      20b\n\t"
        "29:\n\t"
        "cmp    r12, #0\n\t"
        "moveq  r0,  #0\n\t"
        "beq    99f\n\t"
        /* Shared inline shadeFast16MicroPx (r12 = non-zero hitMask!) */
        "50:\n\t"
        "ldr    r3,  [sp, #12]\n\t"
        "ldmia  r3,  {r4, r5, r6}\n\t"
        "add    lr,  r3,  #32\n\t"
        "ldmia  lr,  {r7, r8, r9, r10}\n\t"
        "ldrsh  r0,  [r4, #8]\n\t"
        "ldrsh  r1,  [r5, #8]\n\t"
        "ldrsh  r2,  [r6, #8]\n\t"
        "add    r0,  r0,  r1\n\t"
        "add    r0,  r0,  r2\n\t"
        "rsb    r1,  r8,  #12\n\t"
        "mov    r0,  r0,  asr r1\n\t"
        "mov    lr,  #0x5500\n\t"
        "orr    lr,  lr,  #0x40\n\t"
        "smulwb r0,  r0,  lr\n\t"
        "mov    r1,  #1\n\t"
        "lsl    r1,  r1,  r8\n\t"
        "sub    r1,  r1,  #1\n\t"
        "and    r0,  r0,  r1\n\t"
        "ldrsh  r1,  [r4, #10]\n\t"
        "ldrsh  r2,  [r5, #10]\n\t"
        "ldrsh  r11, [r6, #10]\n\t"
        "add    r1,  r1,  r2\n\t"
        "add    r1,  r1,  r11\n\t"
        "rsb    r2,  r9,  #12\n\t"
        "mov    r1,  r1,  asr r2\n\t"
        "smulwb r1,  r1,  lr\n\t"
        "mov    r2,  #1\n\t"
        "lsl    r2,  r2,  r9\n\t"
        "sub    r2,  r2,  #1\n\t"
        "and    r1,  r1,  r2\n\t"
        "cmp    r8,  #8\n\t"
        "cmpeq  r9,  #8\n\t"
        "bne    51f\n\t"
        "bic    r11, r1,  #3\n\t"
        "lsl    r11, r11, #8\n\t"
        "bic    r2,  r0,  #3\n\t"
        "orr    r11, r11, r2,  lsl #2\n\t"
        "and    r2,  r1,  #3\n\t"
        "orr    r11, r11, r2,  lsl #2\n\t"
        "and    r2,  r0,  #3\n\t"
        "orr    r11, r11, r2\n\t"
        "add    r11, r7,  r11, lsl #1\n\t"
        "ldrh   r2,  [r11]\n\t"
        "b      52f\n\t"
        "51:\n\t"
        "add    r11, r0,  r1,  lsl r8\n\t"
        "add    r11, r7,  r11, lsl #1\n\t"
        "ldrh   r2,  [r11]\n\t"
        "52:\n\t"
        "ldrsh  r0,  [r4, #12]\n\t"
        "ldrsh  r1,  [r5, #12]\n\t"
        "ldrsh  r4,  [r6, #12]\n\t"
        "add    r0,  r0,  r1\n\t"
        "add    r0,  r0,  r4\n\t"
        "asr    r0,  r0,  #1\n\t"
        "mov    r1,  #0x100\n\t"
        "orr    r1,  r1,  #0x55\n\t"
        "smulbb r0,  r0,  r1\n\t"
        "asr    r0,  r0,  #9\n\t"
        "lsl    r0,  r0,  #8\n\t"
        "add    r0,  r0,  #0x00400000\n\t"
        "asr    r0,  r0,  #7\n\t"
        "cmp    r0,  #0\n\t"
        "movlt  r0,  #0\n\t"
        "cmp    r0,  #65536\n\t"
        "movgt  r0,  #65536\n\t"
        "ldmia  r10, {r4, r5, r6, r7, r8, r9}\n\t"
        "smulwb r7,  r0,  r7\n\t"
        "add    r4,  r4,  r7\n\t"
        "add    r4,  r4,  r4,  asr #5\n\t"
        "smulwb r8,  r0,  r8\n\t"
        "add    r5,  r5,  r8\n\t"
        "add    r5,  r5,  r5,  asr #6\n\t"
        "smulwb r9,  r0,  r9\n\t"
        "add    r6,  r6,  r9\n\t"
        "add    r6,  r6,  r6,  asr #5\n\t"
        "lsr    r0,  r2,  #11\n\t"
        "smulbb r0,  r0,  r4\n\t"
        "usat   r0,  #5,  r0,  asr #12\n\t"
        "lsr    r1,  r2,  #5\n\t"
        "and    r1,  r1,  #63\n\t"
        "smulbb r1,  r1,  r5\n\t"
        "usat   r1,  #6,  r1,  asr #12\n\t"
        "and    r2,  r2,  #31\n\t"
        "smulbb r2,  r2,  r6\n\t"
        "usat   r2,  #5,  r2,  asr #12\n\t"
        "orr    r4,  r2,  r1,  lsl #5\n\t"
        "orr    r4,  r4,  r0,  lsl #11\n\t"
        /* Stamp hit pixels from r12 bitmask */
        "ldmia  sp,  {r0, r1, r2}\n\t"
        "ldr    r5,  [sp, #16]\n\t"
        "ldr    r6,  [sp, #20]\n\t"
        "add    r0,  r0,  r6,  lsl #1\n\t"
        "add    r1,  r1,  r6,  lsl #1\n\t"
        "cmp    r12, #1\n\t"
        "bne    60f\n\t"
        "strh   r4,  [r0]\n\t"
        "strh   r5,  [r1]\n\t"
        "mov    r0,  #1\n\t"
        "b      99f\n\t"
        "60:\n\t"
        "mov    r6,  #0\n\t"
        "61:\n\t"
        "tst    r12, #1\n\t"
        "strneh r4,  [r0]\n\t"
        "strneh r5,  [r1]\n\t"
        "addne  r6,  r6,  #1\n\t"
        "tst    r12, #2\n\t"
        "strneh r4,  [r0, #2]\n\t"
        "strneh r5,  [r1, #2]\n\t"
        "addne  r6,  r6,  #1\n\t"
        "tst    r12, #4\n\t"
        "strneh r4,  [r0, #4]\n\t"
        "strneh r5,  [r1, #4]\n\t"
        "addne  r6,  r6,  #1\n\t"
        "movs   r12, r12, lsr #4\n\t"
        "addne  r0,  r0,  r2,  lsl #1\n\t"
        "addne  r1,  r1,  r2,  lsl #1\n\t"
        "bne    61b\n\t"
        "mov    r0,  r6\n\t"
        "99:\n\t"
        "add    sp,  sp,  #48\n\t"
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v), "+r"(r3_v)
        :
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
    return (int)r0_v;
}
#endif

static BL4_FORCEINLINE void rasterTriFast16Micro(BL4Ctx* C, const FastTriCtx* ft) {
    C->st.trisDrawn++;
#if BL4_ARMV6
    C->st.pixels += rasterTriFast16Micro_ARM(C->fb16, C->zb, C->w, ft);
#else
    const FastVtx *A = ft->A, *B = ft->B, *D = ft->D;
    const int cw = C->w, X0 = ft->X0, Y0 = ft->Y0, X1 = ft->X1, Y1 = ft->Y1;
    const int zq = smulwb((A->iz >> 10) + (B->iz >> 10) + (D->iz >> 10), 341 << 6);
    const int rowStart = Y0 * cw + X0;
    if (X0 == X1 && Y0 == Y1 && zq <= C->zb[rowStart]) return;
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 X1q = (s16)xy1, Y1q = xy1 >> 16;
    const s32 X2q = (s16)xy2, Y2q = xy2 >> 16;
    const s32 dy0 = Y2q - Y1q, dx0 = X2q - X1q;
    const s32 dy1 = Y0q - Y2q, dx1 = X0q - X2q;
    const s32 dy2 = Y1q - Y0q, dx2 = X1q - X0q;
    const int tl0 = dy0 > 0 || (dy0 == 0 && dx0 < 0);
    const int tl1 = dy1 > 0 || (dy1 == 0 && dx1 < 0);
    const int tl2 = dy2 > 0 || (dy2 == 0 && dx2 < 0);
    const s32 pxy = (((Y0 << 4) + 8) << 16) | (((X0 << 4) + 8) & 0xFFFF);
    s32 e0r = smusdx(ssub16(xy1, pxy), ssub16(xy2, pxy)) - tl0;
    s32 e1r = smusdx(ssub16(xy2, pxy), ssub16(xy0, pxy)) - tl1;
    s32 e2r = ft->ar - (e0r + tl0) - (e1r + tl1) - tl2;
    if (X0 == X1 && Y0 == Y1) {
        if ((e0r & e1r & e2r) >= 0) return;
        C->fb16[rowStart] = shadeFast16MicroPx(ft);
        C->zb[rowStart] = (u16)zq;
        C->st.pixels++;
        return;
    }
    const s32 ex0 = (-dy0) << 4, ex1 = (-dy1) << 4, ex2 = -(ex0 + ex1);
    const s32 ey0 = dx0 << 4, ey1 = dx1 << 4, ey2 = -(ey0 + ey1);
    int hOff[9], nh = 0;
    const int w = X1 - X0 + 1;
    int rowOff = rowStart;
    const u16* const zb = C->zb;
    for (int Y = Y0; Y <= Y1; ++Y, e0r += ey0, e1r += ey1, e2r += ey2, rowOff += cw) {
        s32 e0 = e0r, e1 = e1r, e2 = e2r;
        const u16* zp = zb + rowOff;
        for (int x = 0; x < w; ++x, e0 += ex0, e1 += ex1, e2 += ex2) {
            if ((e0 & e1 & e2) < 0 && zq > zp[x]) hOff[nh++] = rowOff + x;
        }
    }
    if (!nh) return;
    const u16 col16 = shadeFast16MicroPx(ft);
    u16* const fb = C->fb16;
    u16* const zbw = C->zb;
    for (int i = 0; i < nh; ++i) {
        const int o = hOff[i];
        fb[o] = col16;
        zbw[o] = (u16)zq;
    }
    C->st.pixels += nh;
#endif
}

#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) int computeCharFastGrads64(const FastVtx* A, const FastVtx* B, const FastVtx* D, s32 out[6]) __asm__("bl4_char_grads64");
#endif
static BL4_NOIPA int computeCharFastGrads64(const FastVtx* A, const FastVtx* B, const FastVtx* D, s32 out[6]) {
    s64 x0 = (s64)A->sx4 << 12, y0 = (s64)A->sy4 << 12;
    s64 x1 = (s64)B->sx4 << 12, y1 = (s64)B->sy4 << 12;
    s64 x2 = (s64)D->sx4 << 12, y2 = (s64)D->sy4 << 12;
    s64 area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (area >= 0) return 0;
    u64 a = (u64)(-area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u << 29)) return 0;
    u32 recip = rcp61f((u32)(an << 2));
    s64 ay = y2 - y0, by = y1 - y0, ax = x1 - x0, bx = x2 - x0;
    s32 iz0 = A->iz << 4, Au = (s32)A->u12 << 4, Av = (s32)A->v12 << 4;
    s64 diz1 = (s64)(B->iz << 4) - iz0, diz2 = (s64)(D->iz << 4) - iz0;
    s64 du1 = (s64)((s32)B->u12 << 4) - Au, du2 = (s64)((s32)D->u12 << 4) - Au;
    s64 dv1 = (s64)((s32)B->v12 << 4) - Av, dv2 = (s64)((s32)D->v12 << 4) - Av;
    out[0] = gradq(diz1 * ay - diz2 * by, recip, k, 0, 1);
    out[1] = gradq(diz2 * ax - diz1 * bx, recip, k, 0, 1);
    out[2] = gradq(du1 * ay - du2 * by, recip, k, 4, 1);
    out[3] = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
    out[4] = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1);
    out[5] = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
    return 1;
}

/* Whole-triangle 0-spill ARMv6 ASM 128x128 RGB565 fighter rasterizer (v0.38.0):
 * Real E72 profiling showed average fighter scanline is only 1.87 px (76% <=2px, 0% >=9px) across 4,045 lines/frame!
 * Eliminates 4,045 per-scanline BL calls + push/pop/ldmia prologues + 193 spills in rasterTriFast16ScanT<0>! */
struct CharFastTriCtx {
    const u8* dp8;          /* +0  -> r3 persistent */
    s32 dizx;               /* +4  -> r4 persistent */
    u32 duu;                /* +8  -> r5 persistent */
    u32 dvv;                /* +12 -> r6 persistent */
    s32 litRB;              /* +16 -> r10 persistent */
    s32 litG6;              /* +20 -> r11 persistent */
    s32 ys, ye, ymid, cw;   /* +24, +28, +32, +36 */
    s32 xa, xb, xbBot;      /* +40, +44, +48 */
    s32 slAC, slB, slBC;    /* +52, +56, +60 */
    s32 dizy;               /* +64 */
    u32 duy32, dvy32;       /* +68, +72 */
    u32 izRow, uRow, vRow;  /* +76, +80, +84 */
};

#if BL4_ARMV6
#define BL4_CHAR_OFF128_ASM \
    "and    r12, r9, #0xFE000000\n\t" \
    "and    lr,  r8, #0xFE000000\n\t" \
    "orr    r12, r12, lr, lsr #7\n\t" \
    "lsr    r12, r12, #17\n\t"
#define BL4_CHAR_OFF256_ASM \
    "and    r12, r9, #0xFC000000\n\t" \
    "and    lr,  r8, #0xFC000000\n\t" \
    "orr    r12, r12, lr, lsr #6\n\t" \
    "and    lr,  r9, #0x03000000\n\t" \
    "orr    r12, r12, lr, lsr #6\n\t" \
    "and    lr,  r8, #0x03000000\n\t" \
    "orr    r12, r12, lr, lsr #8\n\t" \
    "lsr    r12, r12, #15\n\t"

/* Whole-triangle 0-spill, 0-load-use-stall, split top/bottom half ARMv6 ASM RGB565 fighter rasterizer (v0.47.0):
 * - Live-in {r0,r1,r7,r8} across 1: eliminates redundant stmia->ldmia reload on every scanline!
 * - Interleaved loads remove all per-scanline ARM1176 load-use stalls! */
#define BL4_DEF_TRI_CHAR_FAST_ARM(FN, ASM_SYM, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA __attribute__((used)) HOT_ATTR void FN(u16* fb16, u16* zb, CharFastTriCtx* s) __asm__(ASM_SYM); \
static BL4_NOIPA __attribute__((used)) HOT_ATTR void FN(u16* fb16, u16* zb, CharFastTriCtx* s) { \
    register u32 r0_v __asm__("r0") = (u32)fb16; \
    register u32 r1_v __asm__("r1") = (u32)zb; \
    register u32 r2_v __asm__("r2") = (u32)s; \
    __asm__ __volatile__( \
        "sub    sp, sp, #64\n\t" \
        "ldmia  r2!, {r3, r4, r5, r6}\n\t" \
        "ldmia  r2!, {r10, r11}\n\t" \
        "ldmia  r2, {r7, r8, r9, r12}\n\t" \
        "str    r2, [sp, #60]\n\t" \
        "cmp    r7, r8\n\t" \
        "bge    9f\n\t" \
        "mul    lr, r7, r12\n\t" \
        "str    r12, [sp, #44]\n\t" \
        "cmp    r7, r9\n\t" \
        "add    r0, r0, lr, lsl #1\n\t" \
        "add    r1, r1, lr, lsl #1\n\t" \
        "bge    01f\n\t" \
        "cmp    r9, r8\n\t" \
        "movgt  r9, r8\n\t" \
        "sub    r12, r9, r7\n\t" \
        "sub    lr,  r8, r9\n\t" \
        "b      02f\n\t" \
        "01:\n\t" \
        "sub    r12, r8, r7\n\t" \
        "mov    lr,  #0\n\t" \
        "02:\n\t" \
        "str    r12, [sp, #28]\n\t" \
        "str    lr,  [sp, #32]\n\t" \
        "add    lr, r2, #52\n\t" \
        "ldmia  lr, {r7, r8, r9}\n\t" \
        "add    r12, sp, #16\n\t" \
        "add    lr, r2, #28\n\t" \
        "stmia  r12, {r7, r8, r9}\n\t" \
        "ldmia  lr, {r7, r8}\n\t" \
        "add    r12, sp, #36\n\t" \
        "add    lr, r2, #40\n\t" \
        "stmia  r12, {r7, r8}\n\t" \
        "ldmia  lr, {r7, r8, r9}\n\t" \
        "add    r12, sp, #48\n\t" \
        "add    lr, r2, #16\n\t" \
        "stmia  r12, {r7, r8, r9}\n\t" \
        "ldmia  lr, {r7, r8}\n\t" \
        "ldr    r12, [sp, #44]\n\t" \
        "stmia  sp, {r0, r1, r7, r8}\n\t" \
        "1:\n\t" \
        "cmp    r7, r8\n\t" \
        "mov    r2, r7\n\t" \
        "mov    r9, r8\n\t" \
        "movgt  r2, r8\n\t" \
        "movgt  r9, r7\n\t" \
        "movs   r8, r2, asr #16\n\t" \
        "movlt  r8, #0\n\t" \
        "mov    r9, r9, asr #16\n\t" \
        "cmp    r9, r12\n\t" \
        "movgt  r9, r12\n\t" \
        "subs   r2, r9, r8\n\t" \
        "ble    7f\n\t" \
        "add    lr, sp, #16\n\t" \
        "ldmia  lr, {r7, r12, lr}\n\t" \
        "add    r0, r0, r8, lsl #1\n\t" \
        "add    r1, r1, r8, lsl #1\n\t" \
        "mla    r7, r4, r8, r7\n\t" \
        "mla    r12, r5, r8, r12\n\t" \
        "mla    r9, r6, r8, lr\n\t" \
        "mov    r8, r12\n\t" \
        "2:\n\t" \
        "ldrh   r12, [r1], #2\n\t" \
        "mov    lr,  r7, asr #14\n\t" \
        "add    r7,  r7, r4\n\t" \
        "cmp    r12, lr\n\t" \
        "bge    3f\n\t" \
        "strh   lr,  [r1, #-2]\n\t" \
        OFF_ASM \
        "ldrh   r12, [r3, r12]\n\t" \
        "add    r8,  r8, r5\n\t" \
        "add    r9,  r9, r6\n\t" \
        "mov    lr,  r12, lsr #11\n\t" \
        "smulbb lr,  lr,  r10\n\t" \
        "usat   lr,  #5,  lr, asr #12\n\t" \
        "orr    r12, r12, lr, lsl #27\n\t" \
        "and    lr,  r12, #31\n\t" \
        "smulbt lr,  lr,  r10\n\t" \
        "usat   lr,  #5,  lr, asr #12\n\t" \
        "orr    r12, r12, lr, lsl #16\n\t" \
        "mov    lr,  r12, lsr #5\n\t" \
        "and    lr,  lr,  #63\n\t" \
        "smulbb lr,  lr,  r11\n\t" \
        "usat   lr,  #6,  lr, asr #12\n\t" \
        "lsr    r12, r12, #16\n\t" \
        "orr    r12, r12, lr, lsl #5\n\t" \
        "strh   r12, [r0], #2\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    2b\n\t" \
        "b      7f\n\t" \
        "3:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    2b\n\t" \
        "7:\n\t" \
        "ldr    r12, [sp, #28]\n\t" \
        "add    lr, sp, #16\n\t" \
        "ldmia  lr, {r0, r1, r2}\n\t" \
        "subs   r12, r12, #1\n\t" \
        "ble    8f\n\t" \
        "str    r12, [sp, #28]\n\t" \
        "add    lr, sp, #48\n\t" \
        "ldmia  lr, {r7, r8, r9}\n\t" \
        "add    r12, sp, #16\n\t" \
        "add    r0, r0, r7\n\t" \
        "add    r1, r1, r8\n\t" \
        "add    r2, r2, r9\n\t" \
        "stmia  r12, {r0, r1, r2}\n\t" \
        "ldmia  sp, {r0, r1, r7, r8}\n\t" \
        "add    lr, sp, #36\n\t" \
        "ldmia  lr, {r2, r9, r12}\n\t" \
        "add    r7, r7, r2\n\t" \
        "add    r8, r8, r9\n\t" \
        "add    r0, r0, r12, lsl #1\n\t" \
        "add    r1, r1, r12, lsl #1\n\t" \
        "stmia  sp, {r0, r1, r7, r8}\n\t" \
        "b      1b\n\t" \
        "8:\n\t" \
        "ldr    r12, [sp, #32]\n\t" \
        "add    lr, sp, #48\n\t" \
        "ldmia  lr, {r7, r8, r9}\n\t" \
        "cmp    r12, #0\n\t" \
        "ble    9f\n\t" \
        "str    r12, [sp, #28]\n\t" \
        "mov    r12, #0\n\t" \
        "str    r12, [sp, #32]\n\t" \
        "add    r0,  r0, r7\n\t" \
        "add    r1,  r1, r8\n\t" \
        "add    r2,  r2, r9\n\t" \
        "add    lr,  sp, #16\n\t" \
        "stmia  lr,  {r0, r1, r2}\n\t" \
        "ldr    r2,  [sp, #60]\n\t" \
        "ldmia  sp,  {r0, r1, r7, r8}\n\t" \
        "ldr    r9,  [sp, #36]\n\t" \
        "ldr    r12, [sp, #44]\n\t" \
        "ldr    r8,  [r2, #24]\n\t" \
        "ldr    lr,  [r2, #36]\n\t" \
        "add    r0,  r0, r12, lsl #1\n\t" \
        "add    r1,  r1, r12, lsl #1\n\t" \
        "add    r7,  r7, r9\n\t" \
        "str    lr,  [sp, #40]\n\t" \
        "stmia  sp,  {r0, r1, r7, r8}\n\t" \
        "b      1b\n\t" \
        "9:\n\t" \
        "add    sp, sp, #64\n\t" \
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v) \
        : \
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}
#else
#define BL4_CHAR_OFF128_ASM ""
#define BL4_CHAR_OFF256_ASM ""
#define BL4_DEF_TRI_CHAR_FAST_ARM(FN, ASM_SYM, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA void FN(u16* fb16, u16* zb, CharFastTriCtx* s) { \
    const u8* const dp8 = s->dp8; \
    const s32 dizx = s->dizx, dizy = s->dizy, litRB = s->litRB, litG6 = s->litG6; \
    const u32 duu = s->duu, dvv = s->dvv, duy32 = s->duy32, dvy32 = s->dvy32; \
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid, cw = s->cw; \
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot; \
    s32 xa = s->xa, xb = s->xb, slB = s->slB; \
    u32 izRow = s->izRow, uRow = s->uRow, vRow = s->vRow; \
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) { \
        if (y == ymid) { xb = xbBot; slB = slBC; } \
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa; \
        xa += slAC; xb += slB; \
        int xi0 = xl >> 16, xi1 = xr >> 16; \
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw; \
        if (xi0 < xi1) { \
            const int rowOff = y * cw + xi0; \
            const int len = xi1 - xi0; \
            u16* fp = fb16 + rowOff; \
            u16* zp = zb + rowOff; \
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0); \
            u32 uu = uRow + duu * (u32)xi0; \
            u32 vv = vRow + dvv * (u32)xi0; \
            for (u16* fpEnd = fp + len; fp < fpEnd; ++fp, ++zp) { \
                int zq = iz4 >> 14; \
                if (zq > *zp) { \
                    u32 p = *(const u16*)(dp8 + OFF_FN(uu, vv)); \
                    int r5 = usat5_s12(smulbb((s32)(p >> 11), litRB)); \
                    int g6 = usat6_s12(smulbb((s32)((p >> 5) & 63u), litG6)); \
                    int b5 = usat5_s12(smulbt((s32)(p & 31u), litRB)); \
                    *fp = (u16)((r5 << 11) | (g6 << 5) | b5); \
                    *zp = (u16)zq; \
                } \
                iz4 += dizx; uu += duu; vv += dvv; \
            } \
        } \
    } \
}
#endif
BL4_DEF_TRI_CHAR_FAST_ARM(triCharFast128_ARM, "bl4_tri_char128_arm", lin128_off,     BL4_CHAR_OFF128_ASM, BL4_HOT)
BL4_DEF_TRI_CHAR_FAST_ARM(triCharFast256_ARM, "bl4_tri_char256_arm", tile4x4_off256, BL4_CHAR_OFF256_ASM, )

/* Cold non-128/non-256 character fallback split out of rasterTriFast16ScanT -> keeps hot L1I tiny! */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) void rasterTriFast16ScanGen(BL4Ctx* C, const CharFastTriCtx* tc, int lw, int lh) __asm__("bl4_char_scan_gen");
#endif
static BL4_NOIPA void rasterTriFast16ScanGen(BL4Ctx* C, const CharFastTriCtx* tc, int lw, int lh) {
    const int cw = tc->cw;
    const u16* const dp16 = (const u16*)tc->dp8;
    const s32 dizx = tc->dizx, dizy = tc->dizy, litRB = tc->litRB, litG6 = tc->litG6;
    const u32 duu = tc->duu, dvv = tc->dvv, duy32 = tc->duy32, dvy32 = tc->dvy32;
    const s32 ys = tc->ys, ye = tc->ye, ymid = tc->ymid;
    const s32 slAC = tc->slAC, slBC = tc->slBC, xbBot = tc->xbBot;
    s32 xa = tc->xa, xb = tc->xb, slB = tc->slB;
    u32 izRow = tc->izRow, uRow = tc->uRow, vRow = tc->vRow;
    const u32 maskY = (u32)((1 << lh) - 1) << lw;
    const int rshX = 32 - lw, rshY = 32 - lh - lw;
    int pix = 0;
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 < xi1) {
            const int rowOff = y * cw + xi0;
            const int len = xi1 - xi0;
            pix += len;
            u16* fp = C->fb16 + rowOff;
            u16* zp = C->zb + rowOff;
            u16* fpEnd = fp + len;
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u32 uu = uRow + duu * (u32)xi0;
            u32 vv = vRow + dvv * (u32)xi0;
            for (; fp < fpEnd; ++fp, ++zp) {
                int zq = iz4 >> 14;
                if (zq > *zp) {
                    u32 p = dp16[((vv >> rshY) & maskY) | (uu >> rshX)];
                    int r5 = usat5_s12(smulbb((s32)(p >> 11), litRB));
                    int g6 = usat6_s12(smulbb((s32)((p >> 5) & 63u), litG6));
                    int b5 = usat5_s12(smulbt((s32)(p & 31u), litRB));
                    *fp = (u16)((r5 << 11) | (g6 << 5) | b5);
                    *zp = (u16)zq;
                }
                iz4 += dizx; uu += duu; vv += dvv;
            }
        }
    }
    C->st.pixels += pix;
}

/* Straight-line 0-local-BL, 0-spill ARMv6ZK character scanline setup (v0.46.0: cuts 472->~245 ins, 134->0 spills, -900B .text.hot!) */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) BL4_HOT void rasterTriFast16ScanHot(BL4Ctx* C, const FastTriCtx* ft, int mode) __asm__("bl4_tri_scanhot16_arm");
static BL4_NOIPA __attribute__((used)) BL4_HOT void rasterTriFast16ScanHot(BL4Ctx* C, const FastTriCtx* ft, int mode) {
    register u32 r0_v __asm__("r0") = (u32)C;
    register u32 r1_v __asm__("r1") = (u32)ft;
    register u32 r2_v __asm__("r2") = (u32)mode;
    register u32 r3_v __asm__("r3") = (u32)&g_asmTabs;
    __asm__ __volatile__(
        "sub    sp,  sp,  #148\n\t"
        "add    lr,  sp,  #88\n\t"
        "stmia  lr,  {r0, r1, r2, r3}\n\t"
        "ldmia  r1,  {r4, r5, r6}\n\t"          /* r4=A, r5=B, r6=D */
        "ldrsh  r7,  [r4, #2]\n\t"
        "ldrsh  r8,  [r5, #2]\n\t"
        "ldrsh  r9,  [r6, #2]\n\t"
        "mov    r10, r4\n\t"
        "mov    r11, r5\n\t"
        "mov    r12, r6\n\t"
        "cmp    r8,  r7\n\t"
        "movlt  lr,  r10\n\t"
        "movlt  r10, r11\n\t"
        "movlt  r11, lr\n\t"
        "movlt  lr,  r7\n\t"
        "movlt  r7,  r8\n\t"
        "movlt  r8,  lr\n\t"
        "cmp    r9,  r8\n\t"
        "movlt  lr,  r11\n\t"
        "movlt  r11, r12\n\t"
        "movlt  r12, lr\n\t"
        "movlt  lr,  r8\n\t"
        "movlt  r8,  r9\n\t"
        "movlt  r9,  lr\n\t"
        "cmp    r8,  r7\n\t"
        "movlt  lr,  r10\n\t"
        "movlt  r10, r11\n\t"
        "movlt  r11, lr\n\t"
        "movlt  lr,  r7\n\t"
        "movlt  r7,  r8\n\t"
        "movlt  r8,  lr\n\t"
        "ldr    r2,  [r0, #8]\n\t"              /* cw (scheduled early -> 0 stall!) */
        "ldr    lr,  [r0, #12]\n\t"             /* ch */
        "ldr    r0,  [r1, #32]\n\t"             /* ft->dp16 */
        "add    r7,  r7,  #7\n\t"
        "add    r9,  r9,  #7\n\t"
        "add    r8,  r8,  #7\n\t"
        "asr    r7,  r7,  #4\n\t"
        "bic    r7,  r7,  r7,  asr #31\n\t"     /* ys = max(0, (a_->sy4+7)>>4) */
        "asr    r9,  r9,  #4\n\t"               /* ye */
        "asr    r8,  r8,  #4\n\t"               /* ymid */
        "cmp    r9,  lr\n\t"
        "movgt  r9,  lr\n\t"                    /* ye = min(ch, ye) */
        "cmp    r7,  r9\n\t"
        "bge    99f\n\t"
        "str    r0,  [sp, #0]\n\t"              /* tc.dp8 */
        "str    r7,  [sp, #24]\n\t"             /* tc.ys */
        "str    r9,  [sp, #28]\n\t"             /* tc.ye */
        "str    r8,  [sp, #32]\n\t"             /* tc.ymid */
        "str    r2,  [sp, #36]\n\t"             /* tc.cw */
        "add    lr,  sp,  #104\n\t"
        "stmia  lr,  {r10, r11, r12}\n\t"       /* [sp+104..112] = a_, b_, c_ */

        /* Phase 1: Gradients */
        "ldrsh  r0,  [r4, #0]\n\t"
        "ldrsh  r1,  [r4, #2]\n\t"
        "ldrsh  r8,  [r5, #0]\n\t"
        "ldrsh  r9,  [r6, #0]\n\t"
        "sub    r8,  r8,  r0\n\t"               /* dx1 */
        "sub    r9,  r9,  r0\n\t"               /* dx2 */
        "ldrsh  r10, [r5, #2]\n\t"
        "ldrsh  r11, [r6, #2]\n\t"
        "sub    r10, r10, r1\n\t"               /* dy1 */
        "sub    r11, r11, r1\n\t"               /* dy2 */
        "ldr    r2,  [r4, #4]\n\t"
        "ldr    r12, [r5, #4]\n\t"
        "ldr    lr,  [r6, #4]\n\t"
        "sub    r12, r12, r2\n\t"               /* diz1r */
        "sub    lr,  lr,  r2\n\t"               /* diz2r */
        "add    r0,  r8,  #2048\n\t"
        "add    r1,  r9,  #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "add    r1,  r10, #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "add    r1,  r11, #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #4096\n\t"
        "bhs    40f\n\t"
        "add    r0,  r12, #0x40000\n\t"
        "add    r1,  lr,  #0x40000\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #0x80000\n\t"
        "bhs    40f\n\t"

        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"               /* num_izx */
        "mul    r1,  r12, r9\n\t"
        "mul    r2,  lr,  r8\n\t"
        "sub    r1,  r1,  r2\n\t"               /* num_izy */
        "add    lr,  sp,  #120\n\t"
        "stmia  lr,  {r0, r1}\n\t"

        "ldr    r1,  [sp, #92]\n\t"
        "ldr    r2,  [sp, #100]\n\t"            /* tabs (interleaved!) */
        "ldr    r0,  [r1, #12]\n\t"             /* ft->ar */
        "ldr    r1,  [r2, #0]\n\t"              /* g_rcpTabF */
        "rsb    r0,  r0,  #0\n\t"               /* ua */
        "clz    r3,  r0\n\t"                    /* r3 = lz */
        "mov    r0,  r0,  lsl r3\n\t"           /* d = ua << lz */
        "mov    r2,  r0,  lsr #23\n\t"
        "sub    r2,  r2,  #256\n\t"
        "ldr    r7,  [r1, r2, lsl #2]\n\t"
        "add    r2,  sp,  #120\n\t"             /* fills ldr->umull slot! */
        "umull  r12, lr,  r0,  r7\n\t"
        "rsbs   r12, r12, #0\n\t"
        "rsc    lr,  lr,  #0x40000000\n\t"
        "mov    r0,  r12, lsr #31\n\t"
        "orr    r0,  r0,  lr,  lsl #1\n\t"
        "umull  r12, lr,  r7,  r0\n\t"
        "mov    r7,  r12, lsr #30\n\t"
        "orr    r7,  r7,  lr,  lsl #2\n\t"      /* r7 = rq */

        "ldmia  r2,  {r0, r1}\n\t"
        "rsb    r2,  r3,  #53\n\t"              /* sh0 = 53 - lz (fills ldmia slot!) */
        "subs   r2,  r2,  #32\n\t"
        "blt    10f\n\t"
        "smull  r12, lr,  r0,  r7\n\t"
        "asr    r0,  lr,  r2\n\t"
        "smull  r12, lr,  r1,  r7\n\t"
        "asr    r1,  lr,  r2\n\t"
        "str    r0,  [sp, #4]\n\t"              /* tc.dizx */
        "str    r1,  [sp, #64]\n\t"             /* tc.dizy */
        "b      12f\n\t"
        "10:\n\t"
        "add    r2,  r2,  #32\n\t"              /* sh0 */
        "sub    r1,  r3,  #21\n\t"              /* rsh = 32 - sh0 = lz - 21 */
        "smull  r12, lr,  r0,  r7\n\t"
        "lsr    r0,  r12, r2\n\t"
        "orr    r0,  r0,  lr,  lsl r1\n\t"
        "str    r0,  [sp, #4]\n\t"
        "ldr    r0,  [sp, #124]\n\t"
        "smull  r12, lr,  r0,  r7\n\t"
        "lsr    r0,  r12, r2\n\t"
        "orr    r0,  r0,  lr,  lsl r1\n\t"
        "str    r0,  [sp, #64]\n\t"

        "12:\n\t"
        "ldrsh  r2,  [r4, #8]\n\t"
        "ldrsh  r12, [r5, #8]\n\t"
        "ldrsh  lr,  [r6, #8]\n\t"
        "sub    r12, r12, r2\n\t"               /* du1r */
        "sub    lr,  lr,  r2\n\t"               /* du2r */
        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"               /* num_ux */
        "mul    r1,  r12, r9\n\t"
        "mul    r2,  lr,  r8\n\t"
        "sub    r1,  r1,  r2\n\t"               /* num_uy */
        "rsb    r2,  r3,  #49\n\t"              /* shU = 49 - lz */
        "subs   r2,  r2,  #32\n\t"
        "blt    14f\n\t"
        "smull  r12, lr,  r0,  r7\n\t"
        "asr    r0,  lr,  r2\n\t"               /* dux */
        "smull  r12, lr,  r1,  r7\n\t"
        "asr    r1,  lr,  r2\n\t"               /* duy */
        "str    r0,  [sp, #120]\n\t"
        "str    r1,  [sp, #124]\n\t"
        "ldrsh  r0,  [r4, #10]\n\t"
        "ldrsh  r12, [r5, #10]\n\t"
        "ldrsh  lr,  [r6, #10]\n\t"
        "sub    r12, r12, r0\n\t"               /* dv1r */
        "sub    lr,  lr,  r0\n\t"               /* dv2r */
        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"               /* num_vx */
        "mul    r1,  r12, r9\n\t"
        "mul    r3,  lr,  r8\n\t"
        "sub    r1,  r1,  r3\n\t"               /* num_vy */
        "smull  r12, lr,  r0,  r7\n\t"
        "asr    r11, lr,  r2\n\t"               /* r11 = dvx */
        "smull  r12, lr,  r1,  r7\n\t"
        "asr    r12, lr,  r2\n\t"               /* r12 = dvy */
        "b      16f\n\t"

        "14:\n\t"
        "str    r1,  [sp, #124]\n\t"            /* num_uy */
        "add    r2,  r2,  #32\n\t"              /* shU */
        "sub    r1,  r3,  #17\n\t"              /* rsh = 32 - shU = lz - 17 */
        "smull  r12, lr,  r0,  r7\n\t"
        "lsr    r0,  r12, r2\n\t"
        "orr    r0,  r0,  lr,  lsl r1\n\t"
        "str    r0,  [sp, #120]\n\t"            /* dux */
        "ldr    r0,  [sp, #124]\n\t"
        "smull  r12, lr,  r0,  r7\n\t"
        "lsr    r0,  r12, r2\n\t"
        "orr    r0,  r0,  lr,  lsl r1\n\t"
        "str    r0,  [sp, #124]\n\t"            /* duy */
        "ldrsh  r0,  [r4, #10]\n\t"
        "ldrsh  r12, [r5, #10]\n\t"
        "ldrsh  lr,  [r6, #10]\n\t"
        "sub    r12, r12, r0\n\t"               /* dv1r */
        "sub    lr,  lr,  r0\n\t"               /* dv2r */
        "mul    r0,  lr,  r10\n\t"
        "mul    r3,  r12, r11\n\t"
        "sub    r0,  r0,  r3\n\t"               /* num_vx */
        "mul    r3,  r12, r9\n\t"
        "mul    r8,  lr,  r8\n\t"
        "sub    r3,  r3,  r8\n\t"               /* num_vy */
        "smull  r12, lr,  r0,  r7\n\t"
        "lsr    r11, r12, r2\n\t"
        "orr    r11, r11, lr,  lsl r1\n\t"      /* r11 = dvx */
        "smull  r12, lr,  r3,  r7\n\t"
        "lsr    r12, r12, r2\n\t"
        "orr    r12, r12, lr,  lsl r1\n\t"      /* r12 = dvy */

        "16:\n\t"
        "ldr    r7,  [sp, #4]\n\t"              /* dizx */
        "ldr    r8,  [sp, #64]\n\t"             /* dizy */
        "ldr    r9,  [sp, #120]\n\t"            /* dux */
        "ldr    r10, [sp, #124]\n\t"            /* duy */
        "b      41f\n\t"

        "40:\n\t"
        "mov    r0,  r4\n\t"
        "mov    r1,  r5\n\t"
        "mov    r2,  r6\n\t"
        "add    r3,  sp,  #120\n\t"
        "bl     bl4_char_grads64\n\t"
        "cmp    r0,  #0\n\t"
        "beq    99f\n\t"
        "add    lr,  sp,  #120\n\t"
        "ldmia  lr,  {r7, r8, r9, r10, r11, r12}\n\t"

        /* Shared Phase 1 tail: store grads, compute izRow/uRow/vRow & lighting */
        "41:\n\t"
        "str    r7,  [sp, #4]\n\t"              /* tc.dizx */
        "lsl    r0,  r9,  #12\n\t"
        "lsl    r1,  r11, #12\n\t"
        "str    r0,  [sp, #8]\n\t"              /* tc.duu */
        "str    r1,  [sp, #12]\n\t"             /* tc.dvv */
        "str    r8,  [sp, #64]\n\t"             /* tc.dizy */
        "lsl    r0,  r10, #12\n\t"
        "lsl    r1,  r12, #12\n\t"
        "str    r0,  [sp, #68]\n\t"             /* tc.duy32 */
        "str    r1,  [sp, #72]\n\t"             /* tc.dvy32 */
        "ldrsh  r0,  [r4, #0]\n\t"
        "ldrsh  r1,  [r4, #2]\n\t"
        "ldr    r2,  [sp, #24]\n\t"             /* ys (scheduled early!) */
        "rsb    r0,  r0,  #8\n\t"               /* dx4 = 8 - A->sx4 */
        "lsl    r2,  r2,  #4\n\t"
        "add    r2,  r2,  #8\n\t"
        "sub    r1,  r2,  r1\n\t"               /* dy4 = (ys<<4) + 8 - A->sy4 */
        "smull  r2,  r3,  r0,  r7\n\t"
        "ldr    r7,  [r4, #4]\n\t"              /* A->iz (scheduled early!) */
        "mov    r2,  r2,  lsr #4\n\t"
        "orr    r2,  r2,  r3,  lsl #28\n\t"
        "smull  r3,  lr,  r1,  r8\n\t"
        "ldrsh  r8,  [r4, #8]\n\t"              /* A->u12 */
        "mov    r3,  r3,  lsr #4\n\t"
        "orr    r3,  r3,  lr,  lsl #28\n\t"
        "add    r2,  r2,  r3\n\t"
        "add    r2,  r2,  r7,  lsl #4\n\t"      /* tc.izRow */
        "mul    r3,  r0,  r9\n\t"
        "mla    r3,  r1,  r10, r3\n\t"
        "ldrsh  r7,  [r4, #10]\n\t"             /* A->v12 */
        "lsl    r8,  r8,  #20\n\t"
        "add    r3,  r8,  r3,  lsl #8\n\t"      /* tc.uRow */
        "mul    r0,  r0,  r11\n\t"
        "mla    r0,  r1,  r12, r0\n\t"
        "lsl    r7,  r7,  #20\n\t"
        "add    r12, r7,  r0,  lsl #8\n\t"      /* tc.vRow */
        "add    lr,  sp,  #76\n\t"
        "stmia  lr,  {r2, r3, r12}\n\t"

        /* triLitFromLzFast + litRB / litG6 (interleaved loads!) */
        "ldrsh  r0,  [r4, #12]\n\t"
        "ldrsh  r1,  [r5, #12]\n\t"
        "ldrsh  r2,  [r6, #12]\n\t"
        "ldr    lr,  [sp, #92]\n\t"             /* ft (scheduled early!) */
        "add    r0,  r0,  r1\n\t"
        "mov    r1,  #0x150\n\t"
        "ldr    lr,  [lr, #44]\n\t"             /* ft->S */
        "add    r0,  r0,  r2\n\t"
        "orr    r1,  r1,  #5\n\t"               /* 341 */
        "asr    r0,  r0,  #1\n\t"               /* lzHalf */
        "smulbb r0,  r0,  r1\n\t"               /* lzAvg */
        "ldmia  lr,  {r1, r2, r3, r4, r5, r6}\n\t"
        "asr    r0,  r0,  #9\n\t"               /* hides ldmia latency! */
        "lsl    r0,  r0,  #8\n\t"
        "add    r0,  r0,  #0x400000\n\t"
        "asr    r0,  r0,  #7\n\t"               /* t16 */
        "bic    r0,  r0,  r0,  asr #31\n\t"
        "cmp    r0,  #0x10000\n\t"
        "movgt  r0,  #0x10000\n\t"
        "smulwb r4,  r0,  r4\n\t"
        "add    r1,  r1,  r4\n\t"               /* lR */
        "smulwb r5,  r0,  r5\n\t"
        "add    r2,  r2,  r5\n\t"               /* lG */
        "smulwb r6,  r0,  r6\n\t"
        "add    r3,  r3,  r6\n\t"               /* lB */
        "add    r1,  r1,  r1,  asr #5\n\t"      /* litR5 */
        "add    r2,  r2,  r2,  asr #6\n\t"      /* litG6 */
        "add    r3,  r3,  r3,  asr #5\n\t"      /* litB5 */
        "pkhbt  r1,  r1,  r3,  lsl #16\n\t"     /* litRB */
        "str    r1,  [sp, #16]\n\t"
        "str    r2,  [sp, #20]\n\t"

        /* Phase 2: Edge slopes (straight-line, 0 local BL, zero-stall!) */
        "add    lr,  sp,  #104\n\t"
        "ldmia  lr,  {r4, r5, r6}\n\t"          /* a_, b_, c_ */
        "add    lr,  sp,  #24\n\t"
        "ldmia  lr,  {r7, r8, r9}\n\t"          /* ys, ye, ymid */
        "ldr    lr,  [sp, #100]\n\t"
        "lsl    r11, r7,  #4\n\t"               /* fills ldr lr slot! */
        "ldr    r10, [lr, #4]\n\t"              /* g_rcp4 */
        "ldrsh  r1,  [r4, #2]\n\t"              /* a_->sy4 */
        "ldrsh  r0,  [r6, #0]\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"
        "ldrsh  r3,  [r6, #2]\n\t"
        "add    r11, r11, #8\n\t"
        "sub    r11, r11, r1\n\t"               /* r11 = dyTopA4 */
        /* slAC */
        "sub    r0,  r0,  r2\n\t"
        "sub    r1,  r3,  r1\n\t"               /* dy4 = c_->sy4 - a_->sy4 */
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrlesh r2, [r4, #0]\n\t"
        "ble    51f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    50f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"
        "b      51f\n\t"
        "50:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "51:\n\t"
        "str    r0,  [sp, #52]\n\t"             /* tc.slAC */
        "lsl    r2,  r2,  #12\n\t"
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* asx */
        "smull  r12, lr,  r11, r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "str    r2,  [sp, #40]\n\t"             /* tc.xa */

        "cmp    r7,  r9\n\t"
        "bge    54f\n\t"
        /* ys < ymid: slAB -> tc.slB, tc.xb */
        "ldrsh  r0,  [r5, #0]\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"
        "ldrsh  r1,  [r5, #2]\n\t"
        "ldrsh  r3,  [r4, #2]\n\t"
        "sub    r0,  r0,  r2\n\t"
        "sub    r1,  r1,  r3\n\t"
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrlesh r2, [r4, #0]\n\t"
        "ble    53f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    52f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"
        "b      53f\n\t"
        "52:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldrsh  r2,  [r4, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "53:\n\t"
        "str    r0,  [sp, #56]\n\t"             /* tc.slB = slAB */
        "lsl    r2,  r2,  #12\n\t"
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* asx */
        "smull  r12, lr,  r11, r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "str    r2,  [sp, #44]\n\t"             /* tc.xb */
        "cmp    r8,  r9\n\t"
        "ble    58f\n\t"
        /* Shared slBC (runs whenever ye > ymid, incl. ys >= ymid!) */
        "54:\n\t"
        "ldrsh  r0,  [r6, #0]\n\t"
        "ldrsh  r2,  [r5, #0]\n\t"
        "ldrsh  r1,  [r6, #2]\n\t"
        "ldrsh  r3,  [r5, #2]\n\t"
        "sub    r0,  r0,  r2\n\t"
        "sub    r1,  r1,  r3\n\t"
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrlesh r2, [r5, #0]\n\t"
        "ble    56f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    55f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldrsh  r2,  [r5, #0]\n\t"
        "b      56f\n\t"
        "55:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldrsh  r2,  [r5, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "56:\n\t"
        "str    r0,  [sp, #60]\n\t"             /* tc.slBC */
        "ldrsh  r1,  [r5, #2]\n\t"
        "lsl    r2,  r2,  #12\n\t"
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* bsx */
        "cmp    r7,  r9\n\t"
        "movlt  r3,  r9\n\t"
        "movge  r3,  r7\n\t"
        "lsl    r3,  r3,  #4\n\t"
        "add    r3,  r3,  #8\n\t"
        "sub    r3,  r3,  r1\n\t"
        "smull  r12, lr,  r3,  r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "cmp    r7,  r9\n\t"
        "strlt  r2,  [sp, #48]\n\t"             /* ys < ymid -> tc.xbBot */
        "blt    65f\n\t"
        "str    r0,  [sp, #56]\n\t"             /* ys >= ymid -> tc.slB = slBC */
        "str    r2,  [sp, #44]\n\t"             /* tc.xb */
        "movne  r2,  #0\n\t"
        "str    r2,  [sp, #48]\n\t"             /* tc.xbBot = (ys == ymid) ? xb : 0 */
        "b      65f\n\t"
        "58:\n\t"
        "mov    r0,  #0\n\t"
        "str    r0,  [sp, #48]\n\t"
        "str    r0,  [sp, #60]\n\t"

        /* Dispatch */
        "65:\n\t"
        "ldr    r4,  [sp, #88]\n\t"             /* C */
        "ldr    r5,  [sp, #92]\n\t"             /* ft */
        "ldr    r6,  [sp, #96]\n\t"             /* mode */
        "ldr    r0,  [r4, #124]\n\t"            /* C->st.trisDrawn */
        "add    r0,  r0,  #1\n\t"
        "str    r0,  [r4, #124]\n\t"
        "cmp    r6,  #0\n\t"
        "bne    66f\n\t"
        "ldr    r0,  [r4, #160]\n\t"            /* C->fb16 */
        "ldr    r1,  [r4, #4]\n\t"              /* C->zb */
        "mov    r2,  sp\n\t"
        "bl     bl4_tri_char128_arm\n\t"
        "ldr    r1,  [r5, #12]\n\t"             /* ft->ar */
        "rsb    r1,  r1,  #0\n\t"
        "ldr    r2,  [r4, #128]\n\t"            /* C->st.pixels */
        "add    r2,  r2,  r1,  asr #9\n\t"
        "str    r2,  [r4, #128]\n\t"
        "b      99f\n\t"
        "66:\n\t"
        "cmp    r6,  #2\n\t"
        "bne    67f\n\t"
        "ldr    r0,  [r4, #160]\n\t"
        "ldr    r1,  [r4, #4]\n\t"
        "mov    r2,  sp\n\t"
        "bl     bl4_tri_char256_arm\n\t"
        "ldr    r1,  [r5, #12]\n\t"
        "rsb    r1,  r1,  #0\n\t"
        "ldr    r2,  [r4, #128]\n\t"
        "add    r2,  r2,  r1,  asr #9\n\t"
        "str    r2,  [r4, #128]\n\t"
        "b      99f\n\t"
        "67:\n\t"
        "mov    r0,  r4\n\t"
        "mov    r1,  sp\n\t"
        "ldr    r2,  [r5, #36]\n\t"             /* ft->lw */
        "ldr    r3,  [r5, #40]\n\t"             /* ft->lh */
        "bl     bl4_char_scan_gen\n\t"
        "99:\n\t"
        "add    sp,  sp,  #148\n\t"
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v), "+r"(r3_v)
        :
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#else
static BL4_NOIPA BL4_HOT void rasterTriFast16ScanHot(BL4Ctx* C, const FastTriCtx* ft, int mode) {
    const FastVtx *A = ft->A, *B = ft->B, *D = ft->D;
    const int cw = C->w, ch = C->h;
    const FastVtx *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    if (c_->sy4 < b_->sy4) { tmp = b_; b_ = c_; c_ = tmp; }
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    s32 ys = ((s32)a_->sy4 + 7) >> 4, ye = ((s32)c_->sy4 + 7) >> 4;
    if (ys < 0) ys = 0; if (ye > ch) ye = ch;
    if (ys >= ye) return;

    CharFastTriCtx tc;
    tc.dp8 = (const u8*)ft->dp16;
    tc.ys = ys; tc.ye = ye; tc.cw = cw;
    {
        /* Phase 1: Gradients, lighting & row-start values -> directly into tc (0 grad regs live in Phase 2!) */
        s32 dizx, dizy, dux, duy, dvx, dvy;
        const s32 dx1 = (s32)B->sx4 - (s32)A->sx4, dx2 = (s32)D->sx4 - (s32)A->sx4;
        const s32 dy1 = (s32)B->sy4 - (s32)A->sy4, dy2 = (s32)D->sy4 - (s32)A->sy4;
        const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
        if (__builtin_expect((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
            (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
            (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u, 1)) {
            const u32 ua = (u32)(-ft->ar);
            const int lz = clz32(ua);
            const u32 rq = rcp61f(ua << lz);
            const int sh0 = 53 - lz, shU = 49 - lz;
            dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
            dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
            const s32 du1r = (s32)B->u12 - (s32)A->u12, du2r = (s32)D->u12 - (s32)A->u12;
            const s32 dv1r = (s32)B->v12 - (s32)A->v12, dv2r = (s32)D->v12 - (s32)A->v12;
            dux = grad32_pos(du2r * dy1 - du1r * dy2, rq, shU);
            duy = grad32_pos(du1r * dx2 - du2r * dx1, rq, shU);
            dvx = grad32_pos(dv2r * dy1 - dv1r * dy2, rq, shU);
            dvy = grad32_pos(dv1r * dx2 - dv2r * dx1, rq, shU);
        } else {
            s32 g6[6];
            if (!computeCharFastGrads64(A, B, D, g6)) return;
            dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
        }
        const s32 dx4 = 8 - (s32)A->sx4, dy4 = (ys << 4) + 8 - (s32)A->sy4;
        tc.dizx = dizx; tc.dizy = dizy;
        tc.duu = (u32)dux << 12; tc.dvv = (u32)dvx << 12;
        tc.duy32 = (u32)duy << 12; tc.dvy32 = (u32)dvy << 12;
        tc.izRow = (u32)(A->iz << 4) + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
        tc.uRow  = ((u32)((s32)A->u12 << 4) << 16) + ((((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8);
        tc.vRow  = ((u32)((s32)A->v12 << 4) << 16) + ((((u32)dx4 * (u32)dvx) + ((u32)dy4 * (u32)dvy)) << 8);
        int lR, lG, lB; triLitFromLzFast(ft->S, A, B, D, &lR, &lG, &lB);
        const s32 litR5 = lR + (lR >> 5), litG6 = lG + (lG >> 6), litB5 = lB + (lB >> 5);
        tc.litRB = ((litB5 & 0xFFFF) << 16) | (litR5 & 0xFFFF);
        tc.litG6 = litG6;
    }
    /* Phase 2: Edge slopes with ALL gradient/lighting registers freed! (v0.44.0: pre-biased +0x7FFF kills 4 insns/scanline!) */
    const s32 asx = ((s32)a_->sx4 << 12) + 0x7FFF, bsx = ((s32)b_->sx4 << 12) + 0x7FFF;
    const s32 ymid = ((s32)b_->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c_->sx4 - (s32)a_->sx4, (s32)c_->sy4 - (s32)a_->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b_->sx4 - (s32)a_->sx4, (s32)b_->sy4 - (s32)a_->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c_->sx4 - (s32)b_->sx4, (s32)c_->sy4 - (s32)b_->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a_->sy4;
    tc.ymid = ymid;
    tc.xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    tc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (s32)b_->sy4) * slBC) >> 4)) : 0;
    tc.xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                        : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b_->sy4) * slBC) >> 4));
    tc.slAC = slAC; tc.slB = (ys < ymid) ? slAB : slBC; tc.slBC = slBC;

    C->st.trisDrawn++;
    if (__builtin_expect(mode == 0, 1)) {
        triCharFast128_ARM(C->fb16, C->zb, &tc);
        C->st.pixels += (int)((-ft->ar) >> 9);
    } else if (mode == 2) {
        triCharFast256_ARM(C->fb16, C->zb, &tc);
        C->st.pixels += (int)((-ft->ar) >> 9);
    } else {
        rasterTriFast16ScanGen(C, &tc, ft->lw, ft->lh);
    }
}
#endif

/* BL4_FORCEINLINE fixes GCC 15 out-of-line outlining (~7,400 dead BL calls/frame eliminated on L1!) */
static BL4_FORCEINLINE void rasterTriFast16(BL4Ctx* C, const FastVtx* A, const FastVtx* B, const FastVtx* D,
                                            const u16* dp16, int lw, int lh, const Shade* S) {
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 ar = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
    if (ar >= 0) return;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 X1q = (s16)xy1, Y1q = xy1 >> 16;
    const s32 X2q = (s16)xy2, Y2q = xy2 >> 16;
    s32 minx = X0q, maxx = X0q, miny = Y0q, maxy = Y0q;
    if (X1q < minx) minx = X1q; else if (X1q > maxx) maxx = X1q;
    if (X2q < minx) minx = X2q; else if (X2q > maxx) maxx = X2q;
    if (Y1q < miny) miny = Y1q; else if (Y1q > maxy) maxy = Y1q;
    if (Y2q < miny) miny = Y2q; else if (Y2q > maxy) maxy = Y2q;
    const int cw = C->w, ch = C->h;
    if (maxx < 0 || minx > (cw << 4) || maxy < 0 || miny > (ch << 4)) return;
    int X0 = (minx + 7) >> 4, X1 = (maxx - 8) >> 4;
    int Y0 = (miny + 7) >> 4, Y1 = (maxy - 8) >> 4;
    if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0;
    if (X1 >= cw) X1 = cw - 1; if (Y1 >= ch) Y1 = ch - 1;
    if (X1 < X0 || Y1 < Y0) return;
    /* Inline 1x1 Z-reject avoids stack struct + BL call on occluded micro-tris */
    if (X0 == X1 && Y0 == Y1 && smulwb((A->iz >> 10) + (B->iz >> 10) + (D->iz >> 10), 341 << 6) <= C->zb[Y0 * cw + X0]) return;
    FastTriCtx ft = { A, B, D, ar, X0, Y0, X1, Y1, dp16, lw, lh, S };
    if (X1 - X0 <= 2 && Y1 - Y0 <= 2) {
        rasterTriFast16Micro(C, &ft);
        return;
    }
    const int mode = (lw == 7 && lh == 7) ? 0 : ((lw == 8 && lh == 8) ? 2 : 1);
    rasterTriFast16ScanHot(C, &ft, mode);
}

static void skinFastCamPos(const BL4Part* part, int vi, int isRigid, const M34Q15* rigQ, const M34Q15* CBMQ,
                           int fclamp, s32 fz, const s32 camZcol[3], const s32 rigWZ[4], const s32 (*WZ)[4], s32 tc[3]) {
    const u8* vp = part->vtx + vi * 20;
    s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
    if (isRigid) {
        xformChar32(rigQ, px, py, pz, tc);
        if (fclamp) {
            s32 wz = (smlawb(smlawb(smulwb(px, rigWZ[0]), py, rigWZ[1]), pz, rigWZ[2]) << 1) + rigWZ[3];
            applyFloorClampCam(camZcol, fz, wz, tc);
        }
        return;
    }
    int b0 = vp[10];
    if (vp[14] < 128) {
        int bw = vp[14];
        if (vp[15] > bw) { bw = vp[15]; b0 = vp[11]; }
        if (vp[16] > bw) { bw = vp[16]; b0 = vp[12]; }
        if (vp[17] > bw) { b0 = vp[13]; }
    }
    xformChar32(&CBMQ[b0], px, py, pz, tc);
    if (fclamp) {
        const s32* wzr = WZ[b0];
        s32 wz = (smlawb(smlawb(smulwb(px, wzr[0]), py, wzr[1]), pz, wzr[2]) << 1) + wzr[3];
        applyFloorClampCam(camZcol, fz, wz, tc);
    }
}

static BL4_NOINLINE void skinFastVtxClamp(const BL4Ctx* C, const BL4Cam* cam, const BL4Part* part, int nv,
                                          const u8* domB, const M34Q15* CBMQ, const s32 (*WZ)[4], const s16 (*LB)[3],
                                          s32 fz, const s32 camZcol[3], FastVtx* fvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        FastVtx* fv = &fvBuf[vi]; s32 tc[3];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        fv->u12 = *(const s16*)(vp + 6); fv->v12 = *(const s16*)(vp + 8);
        int b0;
        if (domB) { b0 = domB[vi]; }
        else {
            b0 = vp[10];
            if (vp[14] < 128) {
                int bw = vp[14];
                if (vp[15] > bw) { bw = vp[15]; b0 = vp[11]; }
                if (vp[16] > bw) { bw = vp[16]; b0 = vp[12]; }
                if (vp[17] > bw) { b0 = vp[13]; }
            }
        }
        const M34Q15* q = &CBMQ[b0];
        const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
        tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
        tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
        tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        const s32* wzr = WZ[b0];
        s32 wz = (smlabb(smlabb(smulbb((s16)pxpy, wzr[0]), (s16)(pxpy >> 16), wzr[1]), pz16, wzr[2]) >> 5) + wzr[3];
        applyFloorClampCam(camZcol, fz, wz, tc);
        fv->Lz = LB[b0][2];
        s16 oc = outcodeCam(C, tc);
        fv->oc = oc;
        if (!(oc & 31)) finishFastVtx(cam, tc, fv); else fv->iz = 0;
    }
}

/* Split NOINLINE triangle submission loop (v0.45.0: 0-spill ARMv6ZK backface/bbox/1x1-Z-reject + direct BL!) */
static BL4_NOINLINE BL4_HOT void drawFastTrisAllIn(BL4Ctx* C, const FastVtx* fvBuf, const u16* idx, int nt,
                                           const u16* dp16, int lw, int lh, const Shade* S) {
    C->st.tris += nt;
    if (nt <= 0) return;
    const int cw = C->w, ch = C->h;
    const int mode = (lw == 7 && lh == 7) ? 0 : ((lw == 8 && lh == 8) ? 2 : 1);
    FastTriCtx ft;
    ft.dp16 = dp16; ft.lw = lw; ft.lh = lh; ft.S = S;
#if BL4_ARMV6
    struct {
        BL4Ctx* C;
        u16* fb16;
        u16* zb;
        int cw, ch, mode;
        const u16* ip;
        const u16* ipEnd;
        const FastVtx* fvBuf;
        FastTriCtx* ft;
        int microDrawn, microPix;
    } dfa = { C, C->fb16, C->zb, cw, ch, mode, idx, idx + nt * 3, fvBuf, &ft, 0, 0 };
    register u32 r0_v __asm__("r0") = (u32)&dfa;
    __asm__ __volatile__(
        "sub    sp,  sp,  #48\n\t"
        "str    r0,  [sp, #44]\n\t"
        "ldmia  r0,  {r1, r2, r3, r7, r8, r12}\n\t"
        "stmia  sp,  {r1, r2, r3, r7, r8, r12}\n\t"
        "mov    r9,  r3\n\t"
        "add    lr,  r0,  #24\n\t"
        "ldmia  lr,  {r4, r5, r6, r10}\n\t"
        "mov    r11, #0x5500\n\t"
        "orr    r11, r11, #0x40\n\t"
        "mov    r0,  #0\n\t"
        "str    r0,  [sp, #36]\n\t"
        "str    r0,  [sp, #40]\n\t"
        "1:\n\t"
        "cmp    r4,  r5\n\t"
        "bhs    9f\n\t"
        "ldrh   r0,  [r4], #2\n\t"
        "ldrh   r1,  [r4], #2\n\t"
        "ldrh   r2,  [r4], #2\n\t"
        "add    r0,  r6,  r0,  lsl #4\n\t"
        "add    r1,  r6,  r1,  lsl #4\n\t"
        "add    r2,  r6,  r2,  lsl #4\n\t"
        "ldr    r3,  [r0]\n\t"
        "ldr    r12, [r1]\n\t"
        "ldr    lr,  [r2]\n\t"
        "ssub16 r12, r12, r3\n\t"
        "ssub16 lr,  lr,  r3\n\t"
        "smusdx r3,  r12, lr\n\t"
        "cmp    r3,  #0\n\t"
        "bge    1b\n\t"
        "stmia  r10, {r0, r1, r2, r3}\n\t"
        "ldrsh  r3,  [r0, #0]\n\t"
        "mov    r12, r3\n\t"
        "ldrsh  lr,  [r1, #0]\n\t"
        "cmp    lr,  r3\n\t"
        "movlt  r3,  lr\n\t"
        "cmp    lr,  r12\n\t"
        "movgt  r12, lr\n\t"
        "ldrsh  lr,  [r2, #0]\n\t"
        "cmp    lr,  r3\n\t"
        "movlt  r3,  lr\n\t"
        "cmp    lr,  r12\n\t"
        "movgt  r12, lr\n\t"
        "cmp    r12, #0\n\t"
        "blt    1b\n\t"
        "cmp    r3,  r7,  lsl #4\n\t"
        "bgt    1b\n\t"
        "add    r3,  r3,  #7\n\t"
        "asr    r3,  r3,  #4\n\t"
        "bic    r3,  r3,  r3,  asr #31\n\t"
        "sub    r12, r12, #8\n\t"
        "asr    r12, r12, #4\n\t"
        "sub    lr,  r7,  #1\n\t"
        "cmp    r12, lr\n\t"
        "movgt  r12, lr\n\t"
        "cmp    r12, r3\n\t"
        "blt    1b\n\t"
        "str    r3,  [r10, #16]\n\t"
        "str    r12, [r10, #24]\n\t"
        "ldrsh  r3,  [r0, #2]\n\t"
        "mov    r12, r3\n\t"
        "ldrsh  lr,  [r1, #2]\n\t"
        "cmp    lr,  r3\n\t"
        "movlt  r3,  lr\n\t"
        "cmp    lr,  r12\n\t"
        "movgt  r12, lr\n\t"
        "ldrsh  lr,  [r2, #2]\n\t"
        "cmp    lr,  r3\n\t"
        "movlt  r3,  lr\n\t"
        "cmp    lr,  r12\n\t"
        "movgt  r12, lr\n\t"
        "cmp    r12, #0\n\t"
        "blt    1b\n\t"
        "cmp    r3,  r8,  lsl #4\n\t"
        "bgt    1b\n\t"
        "add    r3,  r3,  #7\n\t"
        "asr    r3,  r3,  #4\n\t"
        "bic    r3,  r3,  r3,  asr #31\n\t"
        "sub    r12, r12, #8\n\t"
        "asr    r12, r12, #4\n\t"
        "sub    lr,  r8,  #1\n\t"
        "cmp    r12, lr\n\t"
        "movgt  r12, lr\n\t"
        "cmp    r12, r3\n\t"
        "blt    1b\n\t"
        "str    r3,  [r10, #20]\n\t"
        "str    r12, [r10, #28]\n\t"
        "sub    lr,  r12, r3\n\t"
        "ldr    r12, [r10, #16]\n\t"
        "cmp    lr,  #0\n\t"
        "bne    2f\n\t"
        "ldr    lr,  [r10, #24]\n\t"
        "cmp    r12, lr\n\t"
        "bne    21f\n\t"
        "ldr    r0,  [r0, #4]\n\t"
        "ldr    r1,  [r1, #4]\n\t"
        "ldr    r2,  [r2, #4]\n\t"
        "asr    r0,  r0,  #10\n\t"
        "add    r0,  r0,  r1,  asr #10\n\t"
        "add    r0,  r0,  r2,  asr #10\n\t"
        "smulwb r0,  r0,  r11\n\t"
        "mla    r1,  r3,  r7,  r12\n\t"
        "lsl    r1,  r1,  #1\n\t"
        "ldrh   r2,  [r9,  r1]\n\t"
        "cmp    r0,  r2\n\t"
        "ble    1b\n\t"
        "b      3f\n\t"
        "2:\n\t"
        "cmp    lr,  #2\n\t"
        "bgt    4f\n\t"
        "ldr    lr,  [r10, #24]\n\t"
        "21:\n\t"
        "sub    lr,  lr,  r12\n\t"
        "cmp    lr,  #2\n\t"
        "bgt    4f\n\t"
        "3:\n\t"
        "ldr    r0,  [sp, #4]\n\t"
        "mov    r1,  r9\n\t"
        "mov    r2,  r7\n\t"
        "mov    r3,  r10\n\t"
        "bl     bl4_tri_micro16_arm\n\t"
        "ldr    r1,  [sp, #36]\n\t"
        "ldr    r2,  [sp, #40]\n\t"
        "add    r1,  r1,  #1\n\t"
        "add    r2,  r2,  r0\n\t"
        "str    r1,  [sp, #36]\n\t"
        "str    r2,  [sp, #40]\n\t"
        "b      1b\n\t"
        "4:\n\t"
        "ldr    r0,  [sp, #0]\n\t"
        "mov    r1,  r10\n\t"
        "ldr    r2,  [sp, #20]\n\t"
        "bl     bl4_tri_scanhot16_arm\n\t"
        "b      1b\n\t"
        "9:\n\t"
        "ldr    r0,  [sp, #44]\n\t"
        "ldr    r1,  [sp, #36]\n\t"
        "ldr    r2,  [sp, #40]\n\t"
        "str    r1,  [r0, #40]\n\t"
        "str    r2,  [r0, #44]\n\t"
        "add    sp,  sp,  #48\n\t"
        : "+r"(r0_v)
        :
        : "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
    C->st.trisDrawn += dfa.microDrawn;
    C->st.pixels += dfa.microPix;
#else
    const int cw4 = cw << 4, ch4 = ch << 4;
    const u16* const zb = C->zb;
    const u16* ip = idx;
    const u16* const ipEnd = idx + nt * 3;
    for (; ip < ipEnd; ip += 3) {
        const FastVtx* A = &fvBuf[ip[0]];
        const FastVtx* B = &fvBuf[ip[1]];
        const FastVtx* D = &fvBuf[ip[2]];
        const s32 xy0 = *(const s32*)&A->sx4;
        const s32 xy1 = *(const s32*)&B->sx4;
        const s32 xy2 = *(const s32*)&D->sx4;
        const s32 ar = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
        if (ar >= 0) continue;
        const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
        const s32 X1q = (s16)xy1, Y1q = xy1 >> 16;
        const s32 X2q = (s16)xy2, Y2q = xy2 >> 16;
        s32 minx = X0q, maxx = X0q, miny = Y0q, maxy = Y0q;
        if (X1q < minx) minx = X1q; else if (X1q > maxx) maxx = X1q;
        if (X2q < minx) minx = X2q; else if (X2q > maxx) maxx = X2q;
        if (Y1q < miny) miny = Y1q; else if (Y1q > maxy) maxy = Y1q;
        if (Y2q < miny) miny = Y2q; else if (Y2q > maxy) maxy = Y2q;
        if (maxx < 0 || minx > cw4 || maxy < 0 || miny > ch4) continue;
        int X0 = (minx + 7) >> 4, X1 = (maxx - 8) >> 4;
        int Y0 = (miny + 7) >> 4, Y1 = (maxy - 8) >> 4;
        if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0;
        if (X1 >= cw) X1 = cw - 1; if (Y1 >= ch) Y1 = ch - 1;
        if (X1 < X0 || Y1 < Y0) continue;
        if (X0 == X1 && Y0 == Y1 && smulwb((A->iz >> 10) + (B->iz >> 10) + (D->iz >> 10), 341 << 6) <= zb[Y0 * cw + X0]) continue;
        ft.A = A; ft.B = B; ft.D = D; ft.ar = ar;
        ft.X0 = X0; ft.Y0 = Y0; ft.X1 = X1; ft.Y1 = Y1;
        if (X1 - X0 <= 2 && Y1 - Y0 <= 2) {
            rasterTriFast16Micro(C, &ft);
            continue;
        }
        rasterTriFast16ScanHot(C, &ft, mode);
    }
#endif
}
static BL4_NOINLINE void drawFastTrisClip(BL4Ctx* C, const BL4Part* part, const FastVtx* fvBuf,
                                          int isRigid, const M34Q15* rwCamQ, const M34Q15* CBMQ,
                                          int fclamp, s32 fz, const s32 camZcol[3], const s32 rigWZ[4], const s32 (*WZ)[4],
                                          const u16* dp16, int lw, int lh, const Shade* S) {
    const int nt = part->nt;
    const u16* idx = part->idx;
    C->st.tris += nt;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = idx[ti * 3], i1 = idx[ti * 3 + 1], i2 = idx[ti * 3 + 2];
        const FastVtx *a = &fvBuf[i0], *b = &fvBuf[i1], *c = &fvBuf[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            rasterTriFast16(C, a, b, c, dp16, lw, lh, S);
            continue;
        }
        s32 cam3[3][3];
        skinFastCamPos(part, i0, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[0]);
        skinFastCamPos(part, i1, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[1]);
        skinFastCamPos(part, i2, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[2]);
        FastVtx poly[10];
        int n = clipFastTri(C, fvBuf, i0, i1, i2, cam3, poly);
        for (int i = 1; i + 1 < n; ++i) rasterTriFast16(C, &poly[0], &poly[i], &poly[i + 1], dp16, lw, lh, S);
    }
}

static BL4_OPT_COLD void skinFastVtxAllInFallback(const BL4Cam* cam, const BL4Part* part, int nv,
                                                  const M34Q15* CBMQ, const s16 (*LB)[3], FastVtx* fvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        FastVtx* fv = &fvBuf[vi]; s32 tc[3];
        s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
        fv->u12 = *(const s16*)(vp+6); fv->v12 = *(const s16*)(vp+8);
        int b0 = vp[10];
        if (vp[14] < 128) {
            int bw = vp[14];
            if (vp[15] > bw) { bw = vp[15]; b0 = vp[11]; }
            if (vp[16] > bw) { bw = vp[16]; b0 = vp[12]; }
            if (vp[17] > bw) { b0 = vp[13]; }
        }
        xformChar32(&CBMQ[b0], px, py, pz, tc);
        fv->Lz = LB[b0][2];
        finishFastVtx(cam, tc, fv);
    }
}

#if BL4_ARMV6
struct SkinFastCtx {
    const u8* vp;           /* +0  -> r0 */
    const u8* domB;         /* +4  -> r1 */
    FastVtx*  fv;           /* +8  -> r2 */
    const M34Q15* CBMQ;     /* +12 -> r3 */
    const u32* rcpTabF;     /* +16 -> r5 */
    s32 foc4;               /* +20 -> r7 */
    const u8* LB4;          /* +24 -> [sp, #0] */
    FastVtx*  fvEnd;        /* +28 -> [sp, #4] */
    s32 cxy4;               /* +32 -> [sp, #8] */
};
/* 0-spill ARMv6ZK fast character skinning + projection loop (v0.44.0: 292B, 3 stack reads/vtx vs 16 spills/vtx across 5,439 vtx/fr!) */
static BL4_NOIPA BL4_HOT void skinFastVtxAllIn_ARM(const SkinFastCtx* ctx) {
    register u32 r0_v __asm__("r0") = (u32)ctx;
    __asm__ __volatile__(
        "sub    sp,  sp,  #12\n\t"
        "add    r12, r0,  #24\n\t"
        "ldmia  r12, {r4, r6, r8}\n\t"
        "stmia  sp,  {r4, r6, r8}\n\t"
        "mov    r12, r0\n\t"
        "ldmia  r12, {r0, r1, r2, r3, r5, r7}\n\t"
        "1:\n\t"
        "ldrb   r8,  [r1], #1\n\t"
        "ldr    lr,  [sp, #0]\n\t"
        "add    r4,  r8,  r8,  lsl #1\n\t"
        "add    lr,  lr,  r4,  lsl #1\n\t"
        "ldrh   r4,  [lr]\n\t"
        "add    r8,  r3,  r8,  lsl #5\n\t"
        "ldrh   r9,  [r0, #6]\n\t"
        "ldrh   r12, [r0, #8]\n\t"
        "strh   r4,  [r2, #12]\n\t"
        "pkhbt  r9,  r9,  r12, lsl #16\n\t"
        "str    r9,  [r2, #8]\n\t"
        "ldr    r10, [r0, #0]\n\t"
        "ldrsh  r11, [r0, #4]\n\t"
        "add    r0,  r0,  #20\n\t"

        "ldr    r4,  [r8, #12]\n\t"
        "ldr    r9,  [r8, #16]\n\t"
        "ldr    r12, [r8, #28]\n\t"
        "smulbb lr,  r10, r4\n\t"
        "smlatt lr,  r10, r4,  lr\n\t"
        "smlabb lr,  r11, r9,  lr\n\t"
        "add    r4,  r12, lr,  asr #5\n\t"

        "clz    r6,  r4\n\t"
        "mov    r4,  r4,  lsl r6\n\t"
        "mov    r9,  r4,  lsr #23\n\t"
        "sub    r9,  r9,  #256\n\t"
        "ldr    r9,  [r5, r9, lsl #2]\n\t"
        "umull  r12, lr,  r4,  r9\n\t"
        "rsbs   r12, r12, #0\n\t"
        "rsc    lr,  lr,  #0x40000000\n\t"
        "mov    r4,  r12, lsr #31\n\t"
        "orr    r4,  r4,  lr,  lsl #1\n\t"
        "umull  r12, lr,  r9,  r4\n\t"
        "mov    r9,  r12, lsr #30\n\t"
        "orr    r9,  r9,  lr,  lsl #2\n\t"
        "rsb    r6,  r6,  #15\n\t"
        "mov    r9,  r9,  lsr r6\n\t"
        "str    r9,  [r2, #4]\n\t"

        "ldmia  r8,  {r4, r6, r12}\n\t"
        "smulbb lr,  r10, r4\n\t"
        "smlatt lr,  r10, r4,  lr\n\t"
        "smlabb lr,  r11, r6,  lr\n\t"
        "ldr    r4,  [r8, #20]\n\t"
        "add    lr,  r4,  lr,  asr #5\n\t"
        "mov    lr,  lr,  lsl #2\n\t"
        "smmul  r4,  lr,  r9\n\t"
        "smulwb r4,  r4,  r7\n\t"

        "smulbt lr,  r10, r6\n\t"
        "smlatb lr,  r10, r12, lr\n\t"
        "smlabt lr,  r11, r12, lr\n\t"
        "ldr    r6,  [r8, #24]\n\t"
        "add    lr,  r6,  lr,  asr #5\n\t"
        "mov    lr,  lr,  lsl #2\n\t"
        "smmul  r6,  lr,  r9\n\t"
        "smulwb r6,  r6,  r7\n\t"

        "ldr    r12, [sp, #8]\n\t"
        "sxth   lr,  r12\n\t"
        "add    r4,  lr,  r4\n\t"
        "mov    lr,  r12, asr #16\n\t"
        "sub    r6,  lr,  r6\n\t"
        "pkhbt  r4,  r4,  r6,  lsl #16\n\t"
        "str    r4,  [r2], #16\n\t"

        "ldr    lr,  [sp, #4]\n\t"
        "cmp    r2,  lr\n\t"
        "blo    1b\n\t"
        "add    sp,  sp,  #12\n\t"
        : "+r"(r0_v)
        :
        : "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#endif

/* Split ultra-lean s16 SMULBB/SMLABB + SMULWB-foc skinning wrapper (called ~16x/fr; hot loop skinFastVtxAllIn_ARM is BL4_HOT!) */
static BL4_NOINLINE void skinFastVtxAllIn(const BL4Cam* cam, const BL4Part* part, int nv,
                                          const u8* domB, const M34Q15* CBMQ, const s16 (*LB)[3], FastVtx* fvBuf) {
    if (nv <= 0) return;
    const s32 cx4 = (cam->cx + 0x800) >> 12;
    const s32 cy4 = (cam->cy + 0x800) >> 12;
    if (!domB || cam->foc > 1024 || (u32)(cx4 + 32768) >= 65536u || (u32)(cy4 + 32768) >= 65536u) {
        skinFastVtxAllInFallback(cam, part, nv, CBMQ, LB, fvBuf);
        return;
    }
#if BL4_ARMV6
    SkinFastCtx sc = {
        part->vtx, domB, fvBuf, CBMQ, g_rcpTabF, cam->foc << 4,
        (const u8*)LB + 4, fvBuf + nv, (cy4 << 16) | (cx4 & 0xFFFF)
    };
    skinFastVtxAllIn_ARM(&sc);
#else
    const u8* vp = part->vtx;
    const s32 foc4 = cam->foc << 4;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        FastVtx* fv = &fvBuf[vi];
        const s32 pxpy = *(const s32*)(vp); /* 1 LDR loads both s16 px (lo) and s16 py (hi)! */
        const s32 pz16 = *(const s16*)(vp + 4);
        fv->u12 = *(const s16*)(vp + 6);
        fv->v12 = *(const s16*)(vp + 8);
        const int b0 = domB[vi];
        const M34Q15* q = &CBMQ[b0]; /* exact 32-byte 1-L1D-cache-line matrix: 5 loads vs 9! */
        const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
        const s32 tx = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
        const s32 ty = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
        const s32 tz = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        fv->Lz = LB[b0][2];
        const int lz = clz32((u32)tz);
        const s32 iz = (s32)(rcp61f((u32)tz << lz) >> (15 - lz));
        fv->iz = iz;
        fv->sx4 = (s16)(cx4 + smulwb(smmul(tx << 2, iz), foc4));
        fv->sy4 = (s16)(cy4 - smulwb(smmul(ty << 2, iz), foc4));
    }
#endif
}
static BL4_NOINLINE void skinFastVtxClip(const BL4Ctx* C, const BL4Cam* cam, const BL4Part* part, int nv,
                                         const u8* domB, const M34Q15* CBMQ, const s16 (*LB)[3], FastVtx* fvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        FastVtx* fv = &fvBuf[vi]; s32 tc[3];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        fv->u12 = *(const s16*)(vp + 6); fv->v12 = *(const s16*)(vp + 8);
        int b0;
        if (domB) { b0 = domB[vi]; }
        else {
            b0 = vp[10];
            if (vp[14] < 128) {
                int bw = vp[14];
                if (vp[15] > bw) { bw = vp[15]; b0 = vp[11]; }
                if (vp[16] > bw) { bw = vp[16]; b0 = vp[12]; }
                if (vp[17] > bw) { b0 = vp[13]; }
            }
        }
        const M34Q15* q = &CBMQ[b0];
        const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
        tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
        tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
        tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        fv->Lz = LB[b0][2];
        s16 oc = outcodeCam(C, tc);
        fv->oc = oc;
        if (!(oc & 31)) finishFastVtx(cam, tc, fv); else fv->iz = 0;
    }
}

static BL4_NOINLINE void drawPartFast16(BL4Ctx* C, const BL4Model* m, const BL4Part* part, const BL4Tex* T,
                                        const BL4Pose* P, const s32* place, const M34 camM, const s32 WL[3],
                                        const Shade* S, BL4SkinSlot** pSkSlot) {
    const BL4Cam* cam = &C->cam;
    s32 rootCamZ = (s32)(((s64)camM[8] * place[3] + (s64)camM[9] * place[7] + (s64)camM[10] * place[11]) >> 16) + camM[11];
    const int maxDim = (rootCamZ >= (185 << 16)) ? 128 : 256;
    int lev = T->dif565Shift;
    while (lev + 1 < T->nlev && T->dif565[lev + 1] && ((T->w >> lev) > maxDim || (T->h >> lev) > maxDim)) ++lev;
    const u16* dp16 = T->dif565[lev];
    if (!dp16) { lev = T->dif565Shift; dp16 = T->dif565[lev]; if (!dp16) return; }
    int lw = T->lw - lev; if (lw < 0) lw = 0;
    int lh = T->lh - lev; if (lh < 0) lh = 0;
    int nv = part->nv; if (nv > 3000) nv = 3000;
    FastVtx* fvBuf = (FastVtx*)g_tv;
    const int isRigid = (part->flags & 2) ? 1 : 0;
    const int fclamp = C->floorClampOn;
    const s32 fz = C->floorClampZ;
    const s32 camZcol[3] = { clamp15(camM[2]), clamp15(camM[6]), clamp15(camM[10]) };
    M34Q15 rwCamQ;
    s32 rigWZ[4] = {0,0,0,0};
    const M34Q15* CBMQ = 0;
    const s32 (*WZ)[4] = 0;
    int allIn = 0;

    if (isRigid) {
        M34 t, rw, rwCam;
        BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw);
        BL4_MatMul(camM, rw, rwCam); packM34Q15(rwCam, &rwCamQ);
        rigWZ[0] = clamp15(rw[8]); rigWZ[1] = clamp15(rw[9]); rigWZ[2] = clamp15(rw[10]); rigWZ[3] = rw[11];
        s16 rLz = (s16)(((s64)rw[0*4+2] * WL[0] + (s64)rw[1*4+2] * WL[1] + (s64)rw[2*4+2] * WL[2]) >> 18);
        for (int vi = 0; vi < nv; ++vi) {
            const u8* vp = part->vtx + vi * 20; FastVtx* fv = &fvBuf[vi]; s32 tc[3];
            s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
            fv->u12 = *(const s16*)(vp+6); fv->v12 = *(const s16*)(vp+8);
            xformChar32(&rwCamQ, px, py, pz, tc);
            if (fclamp) {
                s32 wz = (smlawb(smlawb(smulwb(px, rigWZ[0]), py, rigWZ[1]), pz, rigWZ[2]) << 1) + rigWZ[3];
                applyFloorClampCam(camZcol, fz, wz, tc);
            }
            fv->Lz = rLz;
            s16 oc = outcodeCam(C, tc);
            fv->oc = oc;
            if (!(oc & 31)) finishFastVtx(cam, tc, fv); else fv->iz = 0;
        }
    } else {
        BL4SkinSlot* skSlot = *pSkSlot;
        if (!skSlot) { skSlot = getSkinSlot(m, P, place); *pSkSlot = skSlot; }
        int preOk = skSlot->preValid && (skSlot->preMode <= 2);
        if (preOk) {
            for (int k = 0; k < 12; ++k) if (skSlot->preCam[k] != camM[k]) { preOk = 0; break; }
            if (preOk && (skSlot->preWL[0] != WL[0] || skSlot->preWL[1] != WL[1] || skSlot->preWL[2] != WL[2])) preOk = 0;
        }
        if (!preOk) {
            int nb = m->nBones;
            M34Q15 camMQ; packM34Q15(camM, &camMQ);
            for (int i = 0; i < nb; ++i) {
                if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue;
                const s32* sm = skSlot->SW[i];
                matMulCamBoneQ15(&camMQ, camM, sm, &skSlot->CBMQ[i]);
                skSlot->LB[i][2] = (s16)(((s64)sm[0*4+2] * WL[0] + (s64)sm[1*4+2] * WL[1] + (s64)sm[2*4+2] * WL[2]) >> 18);
            }
            for (int k = 0; k < 12; ++k) skSlot->preCam[k] = camM[k];
            skSlot->preWL[0] = WL[0]; skSlot->preWL[1] = WL[1]; skSlot->preWL[2] = WL[2];
            skSlot->preMode = 2; skSlot->preNeedSpec = 0; skSlot->preHasHB = 0;
            skSlot->preAllIn = computeSkinAllInGuard(C, m, P, place, camM);
            skSlot->preValid = 1;
        }
        CBMQ = skSlot->CBMQ;
        WZ = skSlot->WZ;
        const s16 (*LB)[3] = skSlot->LB;
        const int pi = (int)(part - m->part);
        const u8* domB = (pi >= 0 && pi < BL4_MAXPARTS && m->domBoneOff[pi] != 0xFFFFu) ? (m->domBone + m->domBoneOff[pi]) : 0;
        allIn = (!fclamp && skSlot->preAllIn);
        if (allIn)       skinFastVtxAllIn(cam, part, nv, domB, CBMQ, LB, fvBuf);
        else if (!fclamp) skinFastVtxClip(C, cam, part, nv, domB, CBMQ, LB, fvBuf);
        else             skinFastVtxClamp(C, cam, part, nv, domB, CBMQ, WZ, LB, fz, camZcol, fvBuf);
    }

    if (allIn) {
        drawFastTrisAllIn(C, fvBuf, part->idx, part->nt, dp16, lw, lh, S);
    } else {
        drawFastTrisClip(C, part, fvBuf, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, dp16, lw, lh, S);
    }
}

/* ============================================================ L2..L4 Turbo Normal-Mapped (+Spec) 16-bit character kernels */
/* Forced inline normal-mapped (+spec) RGB565 pixel shader using 1-cycle ARMv6 DSP SMLABB/SMLABT/SMULWB/SMULBB!
 * Packs (lx2, ly2) into lxy and (hx2, hy2) into hxy -> saves 2 live regs AND replaces 3-cycle MUL/MLA with 1-cycle DSP! */
template<int SPEC>
static BL4_FORCEINLINE u16 shadeLit16PxT(const Shade* S, const u8* lp, u32 byteOff,
                                         s32 lxy, s32 lz2, s32 lBias,
                                         s32 hxy, s32 hz2, s32 hBias) {
    const u32* tp = (const u32*)(lp + byteOff);
    const u32 lo = tp[0], hi = tp[1];
    const s32 bx = (s32)(hi & 255u), by = (s32)((hi >> 8) & 255u), bz = (s32)((hi >> 16) & 255u);
    const s32 t16 = smlabb(smlabt(smlabb(lBias, bx, lxy), by, lxy), bz, lz2) >> 7;
    const s32 Dr = (s32)(lo & 255u), Dg = (s32)((lo >> 8) & 255u), Db = (s32)((lo >> 16) & 255u);
    int r = smulbb(S->ambR + smulwb(t16, S->dltR), Dr) >> 12;
    int g = smulbb(S->ambG + smulwb(t16, S->dltG), Dg) >> 12;
    int b = smulbb(S->ambB + smulwb(t16, S->dltB), Db) >> 12;
    if (SPEC) {
        const int Sp = (int)(lo >> 24);
        if (Sp) {
            int nh = smlabb(smlabt(smlabb(hBias, bx, hxy), by, hxy), bz, hz2) >> 14;
            if (nh > 0) {
                if (nh > 255) nh = 255;
                int gl = (int)(hi >> 24);
                int sv = (gl < 96) ? (int)g_specSmall[((gl >> 3) << 6) | (nh >> 2)] : (int)BL4_SPEC[95 * 256 + nh];
                int sp = (smulbb(sv, Sp) * 257) >> 16;
                r += smulwb(S->lcR, sp);
                g += smulwb(S->lcG, sp);
                b += smulwb(S->lcB, sp);
            }
        }
    }
    return (u16)(((u32)usat5_s3(r) << 11) | ((u32)usat6_s2(g) << 5) | (u32)usat5_s3(b));
}

static inline void finishLitVtx(const BL4Cam* cam, const s32 c[3], LitVtx* t) {
    int lz = clz32((u32)c[2]); s32 iz = (s32)(rcp61f((u32)c[2] << lz) >> (15 - lz));
    t->iz = iz;
    s32 sx, sy;
    if ((u32)(c[0] + (1 << 28)) < (1u << 29) && (u32)(c[1] + (1 << 28)) < (1u << 29)) {
        sx = cam->cx + smmul(c[0] << 2, iz) * cam->foc;
        sy = cam->cy - smmul(c[1] << 2, iz) * cam->foc;
    } else {
        sx = cam->cx + (s32)((((s64)c[0]*iz) >> 30) * cam->foc);
        sy = cam->cy - (s32)((((s64)c[1]*iz) >> 30) * cam->foc);
    }
    t->sx4 = (s16)((sx + 0x800) >> 12);
    t->sy4 = (s16)((sy + 0x800) >> 12);
}
struct LitTriCtx {
    const LitVtx *A, *B, *D;
    s32 ar;
    int X0, Y0, X1, Y1;
    const u8* lp;
    int lw, lh, isTiled;
    const Shade* S;
    const s16 (*LB)[3];
    const s16 (*HB)[3];
};

struct LitTriLH {
    s32 lxy, lz2, lBias;
    s32 hxy, hz2, hBias;
};

static inline s32 clamp14_s15(int v) {
    return (v > 16383) ? 16383 : ((v < -16383) ? -16383 : v);
}

template<int SPEC>
static BL4_FORCEINLINE void computeLitTriLH(const LitTriCtx* lt, LitTriLH* lh) {
    const s16* la = lt->LB[lt->A->b0];
    const s16* lb = lt->LB[lt->B->b0];
    const s16* ld = lt->LB[lt->D->b0];
    const int lx14 = clamp14_s15(smulwb((s32)la[0] + (s32)lb[0] + (s32)ld[0], 341 << 6));
    const int ly14 = clamp14_s15(smulwb((s32)la[1] + (s32)lb[1] + (s32)ld[1], 341 << 6));
    const int lz14 = clamp14_s15(smulwb((s32)la[2] + (s32)lb[2] + (s32)ld[2], 341 << 6));
    lh->lxy = ((ly14 << 1) << 16) | ((lx14 << 1) & 0xFFFF);
    lh->lz2 = lz14 << 1;
    lh->lBias = (1 << 22) - 255 * (lx14 + ly14 + lz14);
    if (SPEC) {
        const s16* ha = lt->HB[lt->A->b0];
        const s16* hb = lt->HB[lt->B->b0];
        const s16* hd = lt->HB[lt->D->b0];
        const int hx14 = clamp14_s15(smulwb((s32)ha[0] + (s32)hb[0] + (s32)hd[0], 341 << 6));
        const int hy14 = clamp14_s15(smulwb((s32)ha[1] + (s32)hb[1] + (s32)hd[1], 341 << 6));
        const int hz14 = clamp14_s15(smulwb((s32)ha[2] + (s32)hb[2] + (s32)hd[2], 341 << 6));
        lh->hxy = ((hy14 << 1) << 16) | ((hx14 << 1) & 0xFFFF);
        lh->hz2 = hz14 << 1;
        lh->hBias = -255 * (hx14 + hy14 + hz14);
    } else {
        lh->hxy = lh->hz2 = lh->hBias = 0;
    }
}

template<int SPEC>
static BL4_FORCEINLINE u16 shadeLit16PxCtxT(const Shade* S, const u8* lp, u32 byteOff, const LitTriLH* lh) {
    return shadeLit16PxT<SPEC>(S, lp, byteOff, lh->lxy, lh->lz2, lh->lBias, lh->hxy, lh->hz2, lh->hBias);
}

/* Shared micro-tri centroid shading helper -> de-duplicates 400 ins in rasterTriLit16MicroT for E72 32KB L1I! */
template<int SPEC>
static BL4_NOINLINE u16 shadeLit16MicroPxT(const LitTriCtx* lt) {
    const LitVtx *A = lt->A, *B = lt->B, *D = lt->D;
    LitTriLH triLH; computeLitTriLH<SPEC>(lt, &triLH);
    const int lw = lt->lw, lh = lt->lh;
    const int shU = 12 - lw, shV = 12 - lh, wm = (1 << lw) - 1, hm = (1 << lh) - 1;
    int tx = smulwb(((s32)A->u12 + (s32)B->u12 + (s32)D->u12) >> shU, 341 << 6) & wm;
    int ty = smulwb(((s32)A->v12 + (s32)B->v12 + (s32)D->v12) >> shV, 341 << 6) & hm;
    int ti = lt->isTiled ? tile4x4_idx(tx, ty, lw) : ((ty << lw) + tx);
    return shadeLit16PxCtxT<SPEC>(lt->S, lt->lp, (u32)ti << 3, &triLH);
}

/* Split Lane 1 (<=3x3 micro-tris, ~53% of fighter tris): ultra-lean 0-spill SSUB16+SMUSDX edge loop, 1 shade per surviving micro-tri! */
template<int SPEC>
static BL4_NOINLINE void rasterTriLit16MicroT(BL4Ctx* C, const LitTriCtx* lt) {
    const LitVtx *A = lt->A, *B = lt->B, *D = lt->D;
    const int cw = C->w;
    const int X0 = lt->X0, Y0 = lt->Y0, X1 = lt->X1, Y1 = lt->Y1;
    C->st.trisDrawn++;
    const int zq = smulwb((A->iz >> 10) + (B->iz >> 10) + (D->iz >> 10), 341 << 6);
    const int rowStart = Y0 * cw + X0;
    if (X0 == X1 && Y0 == Y1 && zq <= C->zb[rowStart]) return;
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 X1q = (s16)xy1, Y1q = xy1 >> 16;
    const s32 X2q = (s16)xy2, Y2q = xy2 >> 16;
    const s32 dy0 = Y2q - Y1q, dx0 = X2q - X1q;
    const s32 dy1 = Y0q - Y2q, dx1 = X0q - X2q;
    const s32 dy2 = Y1q - Y0q, dx2 = X1q - X0q;
    const int tl0 = dy0 > 0 || (dy0 == 0 && dx0 < 0);
    const int tl1 = dy1 > 0 || (dy1 == 0 && dx1 < 0);
    const int tl2 = dy2 > 0 || (dy2 == 0 && dx2 < 0);
    const s32 pxy = (((Y0 << 4) + 8) << 16) | (((X0 << 4) + 8) & 0xFFFF);
    s32 e0r = smusdx(ssub16(xy1, pxy), ssub16(xy2, pxy)) - tl0;
    s32 e1r = smusdx(ssub16(xy2, pxy), ssub16(xy0, pxy)) - tl1;
    s32 e2r = lt->ar - (e0r + tl0) - (e1r + tl1) - tl2;
    if (X0 == X1 && Y0 == Y1) {
        if ((e0r & e1r & e2r) >= 0) return;
        C->fb16[rowStart] = shadeLit16MicroPxT<SPEC>(lt);
        C->zb[rowStart] = (u16)zq;
        C->st.pixels++;
        return;
    }
    const s32 ex0 = (-dy0) << 4, ex1 = (-dy1) << 4, ex2 = -(ex0 + ex1);
    const s32 ey0 = dx0 << 4, ey1 = dx1 << 4, ey2 = -(ey0 + ey1);
    /* Compact hit-offset list (v0.42.0): ZERO BL in edge loop + 0 Y*cw per row + only stamps 1-2 surviving pixels! */
    int hOff[9], nh = 0;
    const int w = X1 - X0 + 1;
    int rowOff = rowStart;
    const u16* const zb = C->zb;
    for (int Y = Y0; Y <= Y1; ++Y, e0r += ey0, e1r += ey1, e2r += ey2, rowOff += cw) {
        s32 e0 = e0r, e1 = e1r, e2 = e2r;
        const u16* zp = zb + rowOff;
        for (int x = 0; x < w; ++x, e0 += ex0, e1 += ex1, e2 += ex2) {
            if ((e0 & e1 & e2) < 0 && zq > zp[x]) hOff[nh++] = rowOff + x;
        }
    }
    if (!nh) return;
    const u16 col16 = shadeLit16MicroPxT<SPEC>(lt);
    u16* const fb = C->fb16;
    u16* const zbw = C->zb;
    for (int i = 0; i < nh; ++i) {
        const int o = hOff[i];
        fb[o] = col16;
        zbw[o] = (u16)zq;
    }
    C->st.pixels += nh;
}

static BL4_NOINLINE int computeCharLitGrads64(const LitVtx* A, const LitVtx* B, const LitVtx* D, s32 out[6]) {
    s64 x0 = (s64)A->sx4 << 12, y0 = (s64)A->sy4 << 12;
    s64 x1 = (s64)B->sx4 << 12, y1 = (s64)B->sy4 << 12;
    s64 x2 = (s64)D->sx4 << 12, y2 = (s64)D->sy4 << 12;
    s64 area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0);
    if (area >= 0) return 0;
    u64 a = (u64)(-area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u << 29)) return 0;
    u32 recip = rcp61f((u32)(an << 2));
    s64 ay = y2 - y0, by = y1 - y0, ax = x1 - x0, bx = x2 - x0;
    s32 iz0 = A->iz << 4, Au = (s32)A->u12 << 4, Av = (s32)A->v12 << 4;
    s64 diz1 = (s64)(B->iz << 4) - iz0, diz2 = (s64)(D->iz << 4) - iz0;
    s64 du1 = (s64)((s32)B->u12 << 4) - Au, du2 = (s64)((s32)D->u12 << 4) - Au;
    s64 dv1 = (s64)((s32)B->v12 << 4) - Av, dv2 = (s64)((s32)D->v12 << 4) - Av;
    out[0] = gradq(diz1 * ay - diz2 * by, recip, k, 0, 1);
    out[1] = gradq(diz2 * ax - diz1 * bx, recip, k, 0, 1);
    out[2] = gradq(du1 * ay - du2 * by, recip, k, 4, 1);
    out[3] = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
    out[4] = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1);
    out[5] = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
    return 1;
}

/* 0-spill ARMv6 ASM whole-triangle 128x128 4x4-tiled normal-mapped (+spec) fighter kernels (v0.40.0):
 * Eliminates 74 stack spills/tri in C triLit16LoopT<0/1, 0> using 1-burst 8B texel LDMIA + 1-cycle DSP SMLABB/SMLABT/SMULWB/SMLAWB/USAT! */
struct CharLitTriAsmCtx {
    s32 lxy;                /* +0  */
    s32 lBias;              /* +4  */
    s32 lz2_dltG;           /* +8  (lo16 = lz2, hi16 = dltG) */
    s32 ambR, ambG, ambB;   /* +12, +16, +20 */
    s32 dltRB;              /* +24 (lo16 = dltR, hi16 = dltB) */
    s32 hxy, hBias, hz2;    /* +28, +32, +36 */
    s32 lcR, lcG, lcB;      /* +40, +44, +48 */
    const u8* specSmall;    /* +52 */
    const u8* spec95;       /* +56 */
    const u8* lp;           /* +60 -> r3 persistent */
    s32 dizx;               /* +64 -> r4 persistent */
    u32 duu;                /* +68 -> r5 persistent */
    u32 dvv;                /* +72 -> r6 persistent */
    s32 ys, ye, ymid, cw;   /* +76, +80, +84, +88 */
    s32 xa, xb, xbBot;      /* +92, +96, +100 */
    s32 slAC, slB, slBC;    /* +104, +108, +112 */
    s32 dizy;               /* +116 */
    u32 duy32, dvy32;       /* +120, +124 */
    u32 izRow, uRow, vRow;  /* +128, +132, +136 */
};

#if BL4_ARMV6
#define BL4_LIT_OFF128_8B_ASM \
    "and    r11, r9,  #0xF8000000\n\t" \
    "and    r12, r8,  #0xF8000000\n\t" \
    "orr    r11, r11, r12, lsr #5\n\t" \
    "and    r12, r9,  #0x06000000\n\t" \
    "orr    r11, r11, r12, lsr #5\n\t" \
    "and    r12, r8,  #0x06000000\n\t" \
    "orr    r11, r11, r12, lsr #7\n\t" \
    "add    r11, r3,  r11, lsr #15\n\t"
#define BL4_LIT_OFF256_8B_ASM \
    "and    r11, r9,  #0xFC000000\n\t" \
    "and    r12, r8,  #0xFC000000\n\t" \
    "orr    r11, r11, r12, lsr #6\n\t" \
    "and    r12, r9,  #0x03000000\n\t" \
    "orr    r11, r11, r12, lsr #6\n\t" \
    "and    r12, r8,  #0x03000000\n\t" \
    "orr    r11, r11, r12, lsr #8\n\t" \
    "add    r11, r3,  r11, lsr #13\n\t"

/* 0-spill, 0-Z-stall ARMv6 ASM whole-triangle normal-mapped fighter kernels (v0.41.0: BOTH 128x128 AND closeup 256x256!) */
#define BL4_DEF_TRI_LIT16_NOSPEC_ARM(FN, OFF8B_ASM, HOT_ATTR) \
static BL4_NOIPA HOT_ATTR void FN(u16* fb16, u16* zb, CharLitTriAsmCtx* s) { \
    register u32 r0_v __asm__("r0") = (u32)fb16; \
    register u32 r1_v __asm__("r1") = (u32)zb; \
    register u32 r2_v __asm__("r2") = (u32)s; \
    __asm__ __volatile__( \
        "sub    sp,  sp,  #24\n\t" \
        "mov    r10, r2\n\t" \
        "add    r2,  r10, #60\n\t" \
        "ldmia  r2!, {r3, r4, r5, r6}\n\t" \
        "ldmia  r2,  {r7, r8, r9, r12}\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    9f\n\t" \
        "mul    lr,  r7,  r12\n\t" \
        "add    r0,  r0,  lr, lsl #1\n\t" \
        "add    r1,  r1,  lr, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "1:\n\t" \
        "add    lr,  r10, #92\n\t" \
        "ldmia  lr,  {r0, r1}\n\t" \
        "ldr    r8,  [r10, #108]\n\t" \
        "cmp    r7,  r9\n\t" \
        "ldreq  r1,  [r10, #100]\n\t" \
        "ldreq  r8,  [r10, #112]\n\t" \
        "streq  r8,  [r10, #108]\n\t" \
        "ldr    r7,  [r10, #104]\n\t" \
        "cmp    r0,  r1\n\t" \
        "movle  r9,  r0\n\t" \
        "movle  lr,  r1\n\t" \
        "movgt  r9,  r1\n\t" \
        "movgt  lr,  r0\n\t" \
        "add    r0,  r0,  r7\n\t" \
        "add    r1,  r1,  r8\n\t" \
        "add    r7,  r10, #92\n\t" \
        "stmia  r7,  {r0, r1}\n\t" \
        "movs   r9,  r9,  asr #16\n\t" \
        "movlt  r9,  #0\n\t" \
        "mov    lr,  lr,  asr #16\n\t" \
        "cmp    lr,  r12\n\t" \
        "movgt  lr,  r12\n\t" \
        "subs   r2,  lr,  r9\n\t" \
        "ble    7f\n\t" \
        "add    lr,  r10, #128\n\t" \
        "ldmia  lr,  {r7, r8, r11}\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r9, lsl #1\n\t" \
        "add    r1,  r1,  r9, lsl #1\n\t" \
        "mla    r7,  r9,  r4,  r7\n\t" \
        "mla    r12, r9,  r5,  r8\n\t" \
        "mla    r9,  r9,  r6,  r11\n\t" \
        "mov    r8,  r12\n\t" \
        "2:\n\t" \
        "ldrh   r12, [r1], #2\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r12, lr\n\t" \
        "bge    6f\n\t" \
        "strh   lr,  [r1, #-2]\n\t" \
        OFF8B_ASM \
        "add    lr,  sp,  #8\n\t" \
        "stmia  lr,  {r4, r5, r6}\n\t" \
        "ldmia  r11, {r4, r5}\n\t" \
        "ldmia  r10, {r11, r12, lr}\n\t" \
        "uxtb   r6,  r5\n\t" \
        "smlabb r12, r6,  r11, r12\n\t" \
        "uxtb   r6,  r5,  ror #8\n\t" \
        "smlabt r12, r6,  r11, r12\n\t" \
        "uxtb   r6,  r5,  ror #16\n\t" \
        "smlabb r12, r6,  lr,  r12\n\t" \
        "asr    r12, r12, #7\n\t" \
        "smulwt r5,  r12, lr\n\t" \
        "ldr    lr,  [r10, #16]\n\t" \
        "uxtb   r6,  r4,  ror #8\n\t" \
        "ldr    r11, [r10, #24]\n\t" \
        "add    r5,  r5,  lr\n\t" \
        "smulbb r5,  r5,  r6\n\t" \
        "ldr    lr,  [r10, #12]\n\t" \
        "usat   r5,  #6,  r5,  asr #14\n\t" \
        "smulwb r6,  r12, r11\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "ldr    lr,  [r10, #20]\n\t" \
        "usat   r6,  #5,  r6,  asr #15\n\t" \
        "orr    r5,  r5,  r6,  lsl #6\n\t" \
        "smulwt r6,  r12, r11\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4,  ror #16\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "add    r11, sp,  #8\n\t" \
        "usat   r6,  #5,  r6,  asr #15\n\t" \
        "orr    r5,  r6,  r5,  lsl #5\n\t" \
        "strh   r5,  [r0]\n\t" \
        "ldmia  r11, {r4, r5, r6}\n\t" \
        "6:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    2b\n\t" \
        "7:\n\t" \
        "add    lr,  r10, #76\n\t" \
        "ldmia  lr,  {r7, r8, r9, r12}\n\t" \
        "add    r7,  r7,  #1\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    9f\n\t" \
        "str    r7,  [r10, #76]\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r12, lsl #1\n\t" \
        "add    r1,  r1,  r12, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "add    lr,  r10, #116\n\t" \
        "ldmia  lr,  {r0, r1, r8}\n\t" \
        "add    lr,  r10, #128\n\t" \
        "ldmia  lr,  {r2, r11}\n\t" \
        "add    r0,  r0,  r2\n\t" \
        "ldr    r2,  [r10, #136]\n\t" \
        "add    r1,  r1,  r11\n\t" \
        "add    r8,  r8,  r2\n\t" \
        "stmia  lr,  {r0, r1, r8}\n\t" \
        "b      1b\n\t" \
        "9:\n\t" \
        "add    sp,  sp,  #24\n\t" \
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v) \
        : \
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}

#define BL4_DEF_TRI_LIT16_SPEC_ARM(FN, OFF8B_ASM, HOT_ATTR) \
static BL4_NOIPA HOT_ATTR void FN(u16* fb16, u16* zb, CharLitTriAsmCtx* s) { \
    register u32 r0_v __asm__("r0") = (u32)fb16; \
    register u32 r1_v __asm__("r1") = (u32)zb; \
    register u32 r2_v __asm__("r2") = (u32)s; \
    __asm__ __volatile__( \
        "sub    sp,  sp,  #24\n\t" \
        "mov    r10, r2\n\t" \
        "add    r2,  r10, #60\n\t" \
        "ldmia  r2!, {r3, r4, r5, r6}\n\t" \
        "ldmia  r2,  {r7, r8, r9, r12}\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    9f\n\t" \
        "mul    lr,  r7,  r12\n\t" \
        "add    r0,  r0,  lr, lsl #1\n\t" \
        "add    r1,  r1,  lr, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "1:\n\t" \
        "add    lr,  r10, #92\n\t" \
        "ldmia  lr,  {r0, r1}\n\t" \
        "ldr    r8,  [r10, #108]\n\t" \
        "cmp    r7,  r9\n\t" \
        "ldreq  r1,  [r10, #100]\n\t" \
        "ldreq  r8,  [r10, #112]\n\t" \
        "streq  r8,  [r10, #108]\n\t" \
        "ldr    r7,  [r10, #104]\n\t" \
        "cmp    r0,  r1\n\t" \
        "movle  r9,  r0\n\t" \
        "movle  lr,  r1\n\t" \
        "movgt  r9,  r1\n\t" \
        "movgt  lr,  r0\n\t" \
        "add    r0,  r0,  r7\n\t" \
        "add    r1,  r1,  r8\n\t" \
        "add    r7,  r10, #92\n\t" \
        "stmia  r7,  {r0, r1}\n\t" \
        "movs   r9,  r9,  asr #16\n\t" \
        "movlt  r9,  #0\n\t" \
        "mov    lr,  lr,  asr #16\n\t" \
        "cmp    lr,  r12\n\t" \
        "movgt  lr,  r12\n\t" \
        "subs   r2,  lr,  r9\n\t" \
        "ble    7f\n\t" \
        "add    lr,  r10, #128\n\t" \
        "ldmia  lr,  {r7, r8, r11}\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r9, lsl #1\n\t" \
        "add    r1,  r1,  r9, lsl #1\n\t" \
        "mla    r7,  r9,  r4,  r7\n\t" \
        "mla    r12, r9,  r5,  r8\n\t" \
        "mla    r9,  r9,  r6,  r11\n\t" \
        "mov    r8,  r12\n\t" \
        "2:\n\t" \
        "ldrh   r12, [r1], #2\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r12, lr\n\t" \
        "bge    6f\n\t" \
        "strh   lr,  [r1, #-2]\n\t" \
        OFF8B_ASM \
        "add    lr,  sp,  #8\n\t" \
        "stmia  lr,  {r4, r5, r6}\n\t" \
        "ldmia  r11, {r4, r5}\n\t" \
        "ldmia  r10, {r11, r12, lr}\n\t" \
        "uxtb   r6,  r5\n\t" \
        "smlabb r12, r6,  r11, r12\n\t" \
        "uxtb   r6,  r5,  ror #8\n\t" \
        "smlabt r12, r6,  r11, r12\n\t" \
        "uxtb   r6,  r5,  ror #16\n\t" \
        "smlabb r12, r6,  lr,  r12\n\t" \
        "asr    r12, r12, #7\n\t" \
        "tst    r4,  #0xFF000000\n\t" \
        "bne    4f\n\t" \
        "3:\n\t" \
        "smulwt r5,  r12, lr\n\t" \
        "ldr    lr,  [r10, #16]\n\t" \
        "uxtb   r6,  r4,  ror #8\n\t" \
        "ldr    r11, [r10, #24]\n\t" \
        "add    r5,  r5,  lr\n\t" \
        "smulbb r5,  r5,  r6\n\t" \
        "ldr    lr,  [r10, #12]\n\t" \
        "usat   r5,  #6,  r5,  asr #14\n\t" \
        "smulwb r6,  r12, r11\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "ldr    lr,  [r10, #20]\n\t" \
        "usat   r6,  #5,  r6,  asr #15\n\t" \
        "orr    r5,  r5,  r6,  lsl #6\n\t" \
        "smulwt r6,  r12, r11\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4,  ror #16\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "add    r11, sp,  #8\n\t" \
        "usat   r6,  #5,  r6,  asr #15\n\t" \
        "orr    r5,  r6,  r5,  lsl #5\n\t" \
        "strh   r5,  [r0]\n\t" \
        "ldmia  r11, {r4, r5, r6}\n\t" \
        "6:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    2b\n\t" \
        "7:\n\t" \
        "add    lr,  r10, #76\n\t" \
        "ldmia  lr,  {r7, r8, r9, r12}\n\t" \
        "add    r7,  r7,  #1\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    9f\n\t" \
        "str    r7,  [r10, #76]\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r12, lsl #1\n\t" \
        "add    r1,  r1,  r12, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "add    lr,  r10, #116\n\t" \
        "ldmia  lr,  {r0, r1, r8}\n\t" \
        "add    lr,  r10, #128\n\t" \
        "ldmia  lr,  {r2, r11}\n\t" \
        "add    r0,  r0,  r2\n\t" \
        "ldr    r2,  [r10, #136]\n\t" \
        "add    r1,  r1,  r11\n\t" \
        "add    r8,  r8,  r2\n\t" \
        "stmia  lr,  {r0, r1, r8}\n\t" \
        "b      1b\n\t" \
        "9:\n\t" \
        "add    sp,  sp,  #24\n\t" \
        "b      99f\n\t" \
        "4:\n\t" \
        "str    lr,  [sp, #20]\n\t" \
        "ldr    r11, [r10, #32]\n\t" \
        "ldr    lr,  [r10, #28]\n\t" \
        "uxtb   r6,  r5\n\t" \
        "smlabb r11, r6,  lr,  r11\n\t" \
        "uxtb   r6,  r5,  ror #8\n\t" \
        "smlabt r11, r6,  lr,  r11\n\t" \
        "ldr    lr,  [r10, #36]\n\t" \
        "uxtb   r6,  r5,  ror #16\n\t" \
        "smlabb r11, r6,  lr,  r11\n\t" \
        "movs   r11, r11, asr #14\n\t" \
        "ldrle  lr,  [sp, #20]\n\t" \
        "ble    3b\n\t" \
        "cmp    r11, #255\n\t" \
        "movgt  r11, #255\n\t" \
        "lsr    r6,  r5,  #24\n\t" \
        "cmp    r6,  #96\n\t" \
        "bge    5f\n\t" \
        "bic    r6,  r6,  #7\n\t" \
        "lsl    r6,  r6,  #3\n\t" \
        "orr    r6,  r6,  r11, lsr #2\n\t" \
        "ldr    lr,  [r10, #52]\n\t" \
        "ldrb   r11, [lr,  r6]\n\t" \
        "b      51f\n\t" \
        "5:\n\t" \
        "ldr    lr,  [r10, #56]\n\t" \
        "ldrb   r11, [lr,  r11]\n\t" \
        "51:\n\t" \
        "lsr    r6,  r4,  #24\n\t" \
        "smulbb r11, r11, r6\n\t" \
        "add    r11, r11, r11, lsl #8\n\t" \
        "lsr    r11, r11, #16\n\t" \
        "ldr    lr,  [sp, #20]\n\t" \
        "smulwt r5,  r12, lr\n\t" \
        "ldr    lr,  [r10, #16]\n\t" \
        "uxtb   r6,  r4,  ror #8\n\t" \
        "add    r5,  r5,  lr\n\t" \
        "smulbb r5,  r5,  r6\n\t" \
        "ldr    lr,  [r10, #44]\n\t" \
        "asr    r5,  r5,  #12\n\t" \
        "smlawb r5,  lr,  r11, r5\n\t" \
        "usat   r5,  #6,  r5,  asr #2\n\t" \
        "ldr    lr,  [r10, #24]\n\t" \
        "smulwb r6,  r12, lr\n\t" \
        "ldr    lr,  [r10, #12]\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "ldr    lr,  [r10, #40]\n\t" \
        "asr    r6,  r6,  #12\n\t" \
        "smlawb r6,  lr,  r11, r6\n\t" \
        "usat   r6,  #5,  r6,  asr #3\n\t" \
        "orr    r5,  r5,  r6,  lsl #6\n\t" \
        "ldr    lr,  [r10, #24]\n\t" \
        "smulwt r6,  r12, lr\n\t" \
        "ldr    lr,  [r10, #20]\n\t" \
        "add    r6,  r6,  lr\n\t" \
        "uxtb   lr,  r4,  ror #16\n\t" \
        "smulbb r6,  r6,  lr\n\t" \
        "ldr    lr,  [r10, #48]\n\t" \
        "asr    r6,  r6,  #12\n\t" \
        "smlawb r6,  lr,  r11, r6\n\t" \
        "add    r11, sp,  #8\n\t" \
        "usat   r6,  #5,  r6,  asr #3\n\t" \
        "orr    r5,  r6,  r5,  lsl #5\n\t" \
        "strh   r5,  [r0]\n\t" \
        "ldmia  r11, {r4, r5, r6}\n\t" \
        "b      6b\n\t" \
        "99:\n\t" \
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v) \
        : \
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}

BL4_DEF_TRI_LIT16_NOSPEC_ARM(triLit16NoSpec128_ARM, BL4_LIT_OFF128_8B_ASM, )
BL4_DEF_TRI_LIT16_NOSPEC_ARM(triLit16NoSpec256_ARM, BL4_LIT_OFF256_8B_ASM, )
BL4_DEF_TRI_LIT16_SPEC_ARM(triLit16Spec128_ARM,     BL4_LIT_OFF128_8B_ASM, )
BL4_DEF_TRI_LIT16_SPEC_ARM(triLit16Spec256_ARM,     BL4_LIT_OFF256_8B_ASM, )
#endif

/* Whole-triangle split loop for L2-L4 normal-mapped (+spec) characters (non-128 fallback / non-ARMv6):
 * decouples setup from scanline+pixel loop -> kills 4,019 per-scanline BL spanCharLit16T calls/frame (avg 1.92 px/call)! */
struct CharLitLoopCtx {
    s32 ys, ye, ymid, cw;
    s32 xa, xb, xbBot, slAC, slB, slBC;
    s32 dizx, dizy;
    u32 duu, dvv, duy32, dvy32;
    u32 izRow, uRow, vRow;
    const Shade* S;
    const u8* lp;
    LitTriLH lh;
    int lw, shX, shY, isTiled;
};

template<int SPEC, int MODE>
static BL4_NOINLINE void triLit16LoopT(BL4Ctx* C, const CharLitLoopCtx* lc) {
    const s32 ys = lc->ys, ye = lc->ye, ymid = lc->ymid, cw = lc->cw;
    const s32 slAC = lc->slAC, slBC = lc->slBC, xbBot = lc->xbBot;
    const s32 dizx = lc->dizx, dizy = lc->dizy;
    const u32 duu = lc->duu, dvv = lc->dvv, duy32 = lc->duy32, dvy32 = lc->dvy32;
    const Shade* const S = lc->S;
    const u8* const lp = lc->lp;
    const LitTriLH* const triLH = &lc->lh;
    const int lw = (MODE != 0) ? lc->lw : 0;
    const int shX = (MODE != 0) ? lc->shX : 0;
    const int shY = (MODE != 0) ? lc->shY : 0;
    const int isTiled = (MODE != 0) ? lc->isTiled : 1;
    s32 xa = lc->xa, xb = lc->xb, slB = lc->slB;
    u32 izRow = lc->izRow, uRow = lc->uRow, vRow = lc->vRow;
    int pix = 0;
    C->st.trisDrawn++;
    for (int y = ys; y < ye; ++y) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 < xi1) {
            const int rowOff = y * cw + xi0;
            const int len = xi1 - xi0;
            pix += len;
            u16* fp = C->fb16 + rowOff;
            u16* zp = C->zb + rowOff;
            u16* fpEnd = fp + len;
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u32 uu = uRow + duu * (u32)xi0;
            u32 vv = vRow + dvv * (u32)xi0;
            for (; fp < fpEnd; ++fp, ++zp) {
                int zq = iz4 >> 14;
                if (zq > *zp) {
                    u32 off = (MODE == 0) ? tile4x4_off128_8b(uu, vv)
                                          : (isTiled ? ((u32)tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw) << 3)
                                                     : ((u32)(((int)(vv >> shY) << lw) + (int)(uu >> shX)) << 3));
                    *fp = shadeLit16PxCtxT<SPEC>(S, lp, off, triLH);
                    *zp = (u16)zq;
                }
                iz4 += dizx; uu += duu; vv += dvv;
            }
        }
        izRow += (u32)dizy; uRow += duy32; vRow += dvy32;
    }
    C->st.pixels += pix;
}

/* Split Lane 2 (>=4x4 tris) (v0.43.0): Phase 1/Phase 2 live-range split cuts ~268 spills in half on L2-L4! */
static BL4_NOINLINE void rasterTriLit16Scan(BL4Ctx* C, const LitTriCtx* lt, int spec, int mode) {
    const LitVtx *A = lt->A, *B = lt->B, *D = lt->D;
    const int cw = C->w, ch = C->h;
    const LitVtx *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    if (c_->sy4 < b_->sy4) { tmp = b_; b_ = c_; c_ = tmp; }
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    s32 ys = ((s32)a_->sy4 + 7) >> 4, ye = ((s32)c_->sy4 + 7) >> 4;
    if (ys < 0) ys = 0; if (ye > ch) ye = ch;
    if (ys >= ye) return;

    s32 dizx, dizy; u32 duu, dvv, duy32, dvy32, izRow0, uRow0, vRow0;
    {
        /* Phase 1: Gradients & row-starts -> frees dx1/dx2/dy1/dy2/rq BEFORE Phase 2 edge slopes & LH! */
        s32 dux, duy, dvx, dvy;
        const s32 X0q = A->sx4, Y0q = A->sy4;
        const s32 dx1 = (s32)B->sx4 - X0q, dx2 = (s32)D->sx4 - X0q;
        const s32 dy1 = (s32)B->sy4 - Y0q, dy2 = (s32)D->sy4 - Y0q;
        const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
        if (__builtin_expect((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
            (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
            (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u, 1)) {
            const u32 ua = (u32)(-lt->ar);
            const int lz = clz32(ua);
            const u32 rq = rcp61f(ua << lz);
            const int sh0 = 53 - lz, shU = 49 - lz;
            dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
            dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
            const s32 du1r = (s32)B->u12 - (s32)A->u12, du2r = (s32)D->u12 - (s32)A->u12;
            const s32 dv1r = (s32)B->v12 - (s32)A->v12, dv2r = (s32)D->v12 - (s32)A->v12;
            dux = grad32_pos(du2r * dy1 - du1r * dy2, rq, shU);
            duy = grad32_pos(du1r * dx2 - du2r * dx1, rq, shU);
            dvx = grad32_pos(dv2r * dy1 - dv1r * dy2, rq, shU);
            dvy = grad32_pos(dv1r * dx2 - dv2r * dx1, rq, shU);
        } else {
            s32 g6[6];
            if (!computeCharLitGrads64(A, B, D, g6)) return;
            dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
        }
        const s32 dx4 = 8 - X0q, dy4 = (ys << 4) + 8 - Y0q;
        duu = (u32)dux << 12; dvv = (u32)dvx << 12;
        duy32 = (u32)duy << 12; dvy32 = (u32)dvy << 12;
        izRow0 = (u32)(A->iz << 4) + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
        uRow0  = ((u32)((s32)A->u12 << 4) << 16) + ((((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8);
        vRow0  = ((u32)((s32)A->v12 << 4) << 16) + ((((u32)dx4 * (u32)dvx) + ((u32)dy4 * (u32)dvy)) << 8);
    }
    const s32 asx = ((s32)a_->sx4 << 12) + 0x7FFF, bsx = ((s32)b_->sx4 << 12) + 0x7FFF;
    const s32 ymid = ((s32)b_->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c_->sx4 - (s32)a_->sx4, (s32)c_->sy4 - (s32)a_->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b_->sx4 - (s32)a_->sx4, (s32)b_->sy4 - (s32)a_->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c_->sx4 - (s32)b_->sx4, (s32)c_->sy4 - (s32)b_->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a_->sy4;
    const s32 xa0 = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    const s32 xbBot0 = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (s32)b_->sy4) * slBC) >> 4)) : 0;
    const s32 xb0 = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                                : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b_->sy4) * slBC) >> 4));
    const s32 slB0 = (ys < ymid) ? slAB : slBC;
    LitTriLH triLH;
    if (spec) computeLitTriLH<1>(lt, &triLH);
    else      computeLitTriLH<0>(lt, &triLH);
#if BL4_ARMV6
    if (mode == 0 || mode == 2) {
        const Shade* S = lt->S;
        CharLitTriAsmCtx ac;
        ac.lxy = triLH.lxy; ac.lBias = triLH.lBias;
        ac.lz2_dltG = ((S->dltG & 0xFFFF) << 16) | (triLH.lz2 & 0xFFFF);
        ac.ambR = S->ambR; ac.ambG = S->ambG; ac.ambB = S->ambB;
        ac.dltRB = ((S->dltB & 0xFFFF) << 16) | (S->dltR & 0xFFFF);
        ac.lp = lt->lp; ac.dizx = dizx;
        ac.duu = duu; ac.dvv = dvv;
        ac.ys = ys; ac.ye = ye; ac.ymid = ymid; ac.cw = cw;
        ac.xa = xa0; ac.xb = xb0; ac.xbBot = xbBot0;
        ac.slAC = slAC; ac.slB = slB0; ac.slBC = slBC;
        ac.dizy = dizy; ac.duy32 = duy32; ac.dvy32 = dvy32;
        ac.izRow = izRow0; ac.uRow = uRow0; ac.vRow = vRow0;
        C->st.trisDrawn++;
        C->st.pixels += (int)((-lt->ar) >> 9);
        if (!spec) {
            if (mode == 0) triLit16NoSpec128_ARM(C->fb16, C->zb, &ac);
            else           triLit16NoSpec256_ARM(C->fb16, C->zb, &ac);
        } else {
            ac.hxy = triLH.hxy; ac.hBias = triLH.hBias; ac.hz2 = triLH.hz2;
            ac.lcR = S->lcR; ac.lcG = S->lcG; ac.lcB = S->lcB;
            ac.specSmall = g_specSmall; ac.spec95 = &BL4_SPEC[95 * 256];
            if (mode == 0) triLit16Spec128_ARM(C->fb16, C->zb, &ac);
            else           triLit16Spec256_ARM(C->fb16, C->zb, &ac);
        }
        return;
    }
#endif
    CharLitLoopCtx lc;
    lc.ys = ys; lc.ye = ye; lc.ymid = ymid; lc.cw = cw;
    lc.xa = xa0; lc.xbBot = xbBot0; lc.xb = xb0;
    lc.slAC = slAC; lc.slB = slB0; lc.slBC = slBC;
    lc.dizx = dizx; lc.dizy = dizy;
    lc.duu = duu; lc.dvv = dvv;
    lc.duy32 = duy32; lc.dvy32 = dvy32;
    lc.izRow = izRow0; lc.uRow = uRow0; lc.vRow = vRow0;
    lc.S = lt->S; lc.lp = lt->lp; lc.lh = triLH;
    lc.lw = lt->lw; lc.shX = 32 - lt->lw; lc.shY = 32 - lt->lh; lc.isTiled = lt->isTiled;
    if (spec) {
        if (mode == 0) triLit16LoopT<1, 0>(C, &lc);
        else           triLit16LoopT<1, 1>(C, &lc);
    } else {
        if (mode == 0) triLit16LoopT<0, 0>(C, &lc);
        else           triLit16LoopT<0, 1>(C, &lc);
    }
}

/* Forced-inline backface + screen-bbox reject + direct split dispatch to Micro vs Scan (kills ~58% dead calls!) */
template<int SPEC>
static BL4_FORCEINLINE void rasterTriLit16Inline(BL4Ctx* C, const LitVtx* A, const LitVtx* B, const LitVtx* D,
                                                 const u8* lp, int lw, int lh, int isTiled, const Shade* S,
                                                 const s16 (*LB)[3], const s16 (*HB)[3]) {
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 ar = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
    if (ar >= 0) return;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 X1q = (s16)xy1, Y1q = xy1 >> 16;
    const s32 X2q = (s16)xy2, Y2q = xy2 >> 16;
    s32 minx = X0q, maxx = X0q, miny = Y0q, maxy = Y0q;
    if (X1q < minx) minx = X1q; else if (X1q > maxx) maxx = X1q;
    if (X2q < minx) minx = X2q; else if (X2q > maxx) maxx = X2q;
    if (Y1q < miny) miny = Y1q; else if (Y1q > maxy) maxy = Y1q;
    if (Y2q < miny) miny = Y2q; else if (Y2q > maxy) maxy = Y2q;
    const int cw = C->w, ch = C->h;
    if (maxx < 0 || minx > (cw << 4) || maxy < 0 || miny > (ch << 4)) return;
    int X0 = (minx + 7) >> 4, X1 = (maxx - 8) >> 4;
    int Y0 = (miny + 7) >> 4, Y1 = (maxy - 8) >> 4;
    if (X0 < 0) X0 = 0; if (Y0 < 0) Y0 = 0;
    if (X1 >= cw) X1 = cw - 1; if (Y1 >= ch) Y1 = ch - 1;
    if (X1 < X0 || Y1 < Y0) return;
    /* Inline 1x1 Z-reject avoids stack struct + BL call on occluded micro-tris */
    if (X0 == X1 && Y0 == Y1 && smulwb((A->iz >> 10) + (B->iz >> 10) + (D->iz >> 10), 341 << 6) <= C->zb[Y0 * cw + X0]) return;
    LitTriCtx lt = { A, B, D, ar, X0, Y0, X1, Y1, lp, lw, lh, isTiled, S, LB, HB };
    if (X1 - X0 <= 2 && Y1 - Y0 <= 2) {
        rasterTriLit16MicroT<SPEC>(C, &lt);
    } else {
        int m = (isTiled && lw == 7 && lh == 7) ? 0 : ((isTiled && lw == 8 && lh == 8) ? 2 : 1);
        rasterTriLit16Scan(C, &lt, SPEC, m);
    }
}

static void skinLitCamPos(const BL4Part* part, int vi, int isRigid, const M34Q15* rigQ, const M34Q15* CBMQ,
                          int fclamp, s32 fz, const s32 camZcol[3], const s32 rigWZ[4], const s32 (*WZ)[4], s32 tc[3]) {
    const u8* vp = part->vtx + vi * 20;
    s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
    if (isRigid) {
        xformChar32(rigQ, px, py, pz, tc);
        if (fclamp) {
            s32 wz = (smlawb(smlawb(smulwb(px, rigWZ[0]), py, rigWZ[1]), pz, rigWZ[2]) << 1) + rigWZ[3];
            applyFloorClampCam(camZcol, fz, wz, tc);
        }
        return;
    }
    if (vp[14] == 255) {
        int b0 = vp[10];
        xformChar32(&CBMQ[b0], px, py, pz, tc);
        if (fclamp) {
            const s32* wzr = WZ[b0];
            s32 wz = (smlawb(smlawb(smulwb(px, wzr[0]), py, wzr[1]), pz, wzr[2]) << 1) + wzr[3];
            applyFloorClampCam(camZcol, fz, wz, tc);
        }
    } else if (vp[16] == 0 && vp[17] == 0) {
        int b0 = vp[10], b1 = vp[11], w0 = vp[14], w1 = vp[15];
        s32 p0[3], p1[3];
        xformChar32(&CBMQ[b0], px, py, pz, p0);
        xformChar32(&CBMQ[b1], px, py, pz, p1);
        for (int r = 0; r < 3; ++r) {
            s32 acc = (p0[r] >> 4) * w0 + (p1[r] >> 4) * w1;
            tc[r] = ((acc + (acc >> 8)) >> 4);
        }
        if (fclamp) {
            const s32* r0 = WZ[b0]; const s32* r1 = WZ[b1];
            s32 z0 = (smlawb(smlawb(smulwb(px, r0[0]), py, r0[1]), pz, r0[2]) << 1) + r0[3];
            s32 z1 = (smlawb(smlawb(smulwb(px, r1[0]), py, r1[1]), pz, r1[2]) << 1) + r1[3];
            s32 za = (z0 >> 4) * w0 + (z1 >> 4) * w1;
            applyFloorClampCam(camZcol, fz, (za + (za >> 8)) >> 4, tc);
        }
    } else {
        s32 cAcc[3] = {0,0,0}, zAcc = 0;
        for (int j = 0; j < 4; ++j) {
            int w = vp[14+j]; if (!w) continue;
            int b = vp[10+j];
            s32 pj[3]; xformChar32(&CBMQ[b], px, py, pz, pj);
            cAcc[0] += (pj[0] >> 4) * w; cAcc[1] += (pj[1] >> 4) * w; cAcc[2] += (pj[2] >> 4) * w;
            if (fclamp) {
                const s32* rj = WZ[b];
                s32 zj = (smlawb(smlawb(smulwb(px, rj[0]), py, rj[1]), pz, rj[2]) << 1) + rj[3];
                zAcc += (zj >> 4) * w;
            }
        }
        for (int r = 0; r < 3; ++r) tc[r] = (cAcc[r] + (cAcc[r] >> 8)) >> 4;
        if (fclamp) applyFloorClampCam(camZcol, fz, (zAcc + (zAcc >> 8)) >> 4, tc);
    }
}

static BL4_NOINLINE void skinLitVtxClamp(const BL4Ctx* C, const BL4Cam* cam, const BL4Part* part, int nv,
                                         const M34Q15* CBMQ, const s32 (*WZ)[4],
                                         s32 fz, const s32 camZcol[3], LitVtx* lvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        LitVtx* lv = &lvBuf[vi]; s32 tc[3];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        const s32 px16 = (s16)pxpy, py16 = (s16)(pxpy >> 16);
        lv->u12 = *(const s16*)(vp + 6); lv->v12 = *(const s16*)(vp + 8);
        if (vp[14] == 255) {
            const int b0 = vp[10];
            lv->b0 = (u8)b0;
            const M34Q15* q = &CBMQ[b0];
            const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
            tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
            tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
            tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
            const s32* wzr = WZ[b0];
            s32 wz = (smlabb(smlabb(smulbb(px16, wzr[0]), py16, wzr[1]), pz16, wzr[2]) >> 5) + wzr[3];
            applyFloorClampCam(camZcol, fz, wz, tc);
        } else if (vp[16] == 0 && vp[17] == 0) {
            const int b0 = vp[10], b1 = vp[11], w0 = vp[14], w1 = vp[15];
            lv->b0 = (u8)(w0 >= w1 ? b0 : b1);
            const M34Q15* q0 = &CBMQ[b0];
            const s32 a0 = q0->rp[0], a1 = q0->rp[1], a2 = q0->rp[2], a3 = q0->rp[3], a4 = q0->rp[4];
            const s32 x0 = (smlabb(smlatt(smulbb(pxpy, a0), pxpy, a0), pz16, a1) >> 5) + q0->t[0];
            const s32 y0 = (smlabt(smlatb(smulbt(pxpy, a1), pxpy, a2), pz16, a2) >> 5) + q0->t[1];
            const s32 z0 = (smlabb(smlatt(smulbb(pxpy, a3), pxpy, a3), pz16, a4) >> 5) + q0->t[2];
            const M34Q15* q1 = &CBMQ[b1];
            const s32 c0 = q1->rp[0], c1 = q1->rp[1], c2 = q1->rp[2], c3 = q1->rp[3], c4 = q1->rp[4];
            const s32 x1 = (smlabb(smlatt(smulbb(pxpy, c0), pxpy, c0), pz16, c1) >> 5) + q1->t[0];
            const s32 y1 = (smlabt(smlatb(smulbt(pxpy, c1), pxpy, c2), pz16, c2) >> 5) + q1->t[1];
            const s32 z1 = (smlabb(smlatt(smulbb(pxpy, c3), pxpy, c3), pz16, c4) >> 5) + q1->t[2];
            const s32 f0 = (w0 << 6) + ((w0 + 2) >> 2), f1 = 16384 - f0;
            tc[0] = smlawb(smulwb(x0, f0), x1, f1) << 2;
            tc[1] = smlawb(smulwb(y0, f0), y1, f1) << 2;
            tc[2] = smlawb(smulwb(z0, f0), z1, f1) << 2;
            const s32* r0 = WZ[b0]; const s32* r1 = WZ[b1];
            const s32 wz0 = (smlabb(smlabb(smulbb(px16, r0[0]), py16, r0[1]), pz16, r0[2]) >> 5) + r0[3];
            const s32 wz1 = (smlabb(smlabb(smulbb(px16, r1[0]), py16, r1[1]), pz16, r1[2]) >> 5) + r1[3];
            applyFloorClampCam(camZcol, fz, smlawb(smulwb(wz0, f0), wz1, f1) << 2, tc);
        } else {
            s32 cAcc[3] = {0,0,0}, zAcc = 0;
            int bdom = vp[10], wmax = vp[14];
            for (int j = 0; j < 4; ++j) {
                int w = vp[14+j]; if (!w) continue;
                int b = vp[10+j];
                if (w > wmax) { wmax = w; bdom = b; }
                const M34Q15* q = &CBMQ[b];
                const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
                const s32 pj0 = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
                const s32 pj1 = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
                const s32 pj2 = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
                cAcc[0] += (pj0 >> 4) * w; cAcc[1] += (pj1 >> 4) * w; cAcc[2] += (pj2 >> 4) * w;
                const s32* rj = WZ[b];
                const s32 zj = (smlabb(smlabb(smulbb(px16, rj[0]), py16, rj[1]), pz16, rj[2]) >> 5) + rj[3];
                zAcc += (zj >> 4) * w;
            }
            lv->b0 = (u8)bdom;
            for (int r = 0; r < 3; ++r) tc[r] = (cAcc[r] + (cAcc[r] >> 8)) >> 4;
            applyFloorClampCam(camZcol, fz, (zAcc + (zAcc >> 8)) >> 4, tc);
        }
        s16 oc = outcodeCam(C, tc);
        lv->oc = oc;
        if (!(oc & 31)) finishLitVtx(cam, tc, lv); else lv->iz = 0;
    }
}

/* Split NOINLINE lit triangle submission loops -> eliminates 365-403 stack spills inside drawPartLit16T! */
template<int SPEC>
static BL4_NOINLINE void drawLitTrisAllInT(BL4Ctx* C, const LitVtx* lvBuf, const u16* idx, int nt,
                                           const u8* lp, int lw, int lh, int isTiled, const Shade* S,
                                           const s16 (*LB)[3], const s16 (*HB)[3]) {
    C->st.tris += nt;
    for (int ti = 0; ti < nt; ++ti) {
        rasterTriLit16Inline<SPEC>(C, &lvBuf[idx[ti * 3]], &lvBuf[idx[ti * 3 + 1]], &lvBuf[idx[ti * 3 + 2]], lp, lw, lh, isTiled, S, LB, HB);
    }
}
template<int SPEC>
static BL4_NOINLINE void drawLitTrisClipT(BL4Ctx* C, const BL4Part* part, const LitVtx* lvBuf,
                                          int isRigid, const M34Q15* rwCamQ, const M34Q15* CBMQ,
                                          int fclamp, s32 fz, const s32 camZcol[3], const s32 rigWZ[4], const s32 (*WZ)[4],
                                          const u8* lp, int lw, int lh, int isTiled, const Shade* S,
                                          const s16 (*LB)[3], const s16 (*HB)[3]) {
    const int nt = part->nt;
    const u16* idx = part->idx;
    C->st.tris += nt;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = idx[ti * 3], i1 = idx[ti * 3 + 1], i2 = idx[ti * 3 + 2];
        const LitVtx *a = &lvBuf[i0], *b = &lvBuf[i1], *c = &lvBuf[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            rasterTriLit16Inline<SPEC>(C, a, b, c, lp, lw, lh, isTiled, S, LB, HB);
            continue;
        }
        s32 cam3[3][3];
        skinLitCamPos(part, i0, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[0]);
        skinLitCamPos(part, i1, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[1]);
        skinLitCamPos(part, i2, isRigid, rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[2]);
        LitVtx poly[10];
        int n = clipLitTri(C, lvBuf, i0, i1, i2, cam3, poly);
        for (int i = 1; i + 1 < n; ++i)
            rasterTriLit16Inline<SPEC>(C, &poly[0], &poly[i], &poly[i + 1], lp, lw, lh, isTiled, S, LB, HB);
    }
}

/* Cold 3..4-bone skinning tail split out of skinLitVtxAllIn (only ~12% of fighter verts -> slashes hot loop spills!) */
static BL4_NOINLINE void skinLitVtx4Bone(const u8* vp, s32 pxpy, s32 pz16, const M34Q15* CBMQ, LitVtx* lv, s32 tc[3]) {
    s32 cAcc[3] = {0,0,0};
    int bdom = vp[10], wmax = vp[14];
    for (int j = 0; j < 4; ++j) {
        int w = vp[14+j]; if (!w) continue;
        int b = vp[10+j];
        if (w > wmax) { wmax = w; bdom = b; }
        const M34Q15* q = &CBMQ[b];
        const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
        const s32 pj0 = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
        const s32 pj1 = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
        const s32 pj2 = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        cAcc[0] += (pj0 >> 4) * w; cAcc[1] += (pj1 >> 4) * w; cAcc[2] += (pj2 >> 4) * w;
    }
    lv->b0 = (u8)bdom;
    tc[0] = (cAcc[0] + (cAcc[0] >> 8)) >> 4;
    tc[1] = (cAcc[1] + (cAcc[1] >> 8)) >> 4;
    tc[2] = (cAcc[2] + (cAcc[2] >> 8)) >> 4;
}

/* Split ultra-lean 1-LDR s16 SMULBB/SMLABB lit skinning helper (v0.44.0: 4-bone split out -> ~1/3 spills on L2-L4!) */
static BL4_NOINLINE void skinLitVtxAllIn(const BL4Cam* cam, const BL4Part* part, int nv,
                                         const M34Q15* CBMQ, LitVtx* lvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        LitVtx* lv = &lvBuf[vi]; s32 tc[3];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        lv->u12 = *(const s16*)(vp + 6); lv->v12 = *(const s16*)(vp + 8);
        if (vp[14] == 255) {
            const int b0 = vp[10];
            lv->b0 = (u8)b0;
            const M34Q15* q = &CBMQ[b0];
            const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
            tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
            tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
            tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        } else if (vp[16] == 0 && vp[17] == 0) {
            const int b0 = vp[10], b1 = vp[11], w0 = vp[14], w1 = vp[15];
            lv->b0 = (u8)(w0 >= w1 ? b0 : b1);
            const M34Q15* q0 = &CBMQ[b0];
            const s32 a0 = q0->rp[0], a1 = q0->rp[1], a2 = q0->rp[2], a3 = q0->rp[3], a4 = q0->rp[4];
            const s32 x0 = (smlabb(smlatt(smulbb(pxpy, a0), pxpy, a0), pz16, a1) >> 5) + q0->t[0];
            const s32 y0 = (smlabt(smlatb(smulbt(pxpy, a1), pxpy, a2), pz16, a2) >> 5) + q0->t[1];
            const s32 z0 = (smlabb(smlatt(smulbb(pxpy, a3), pxpy, a3), pz16, a4) >> 5) + q0->t[2];
            const M34Q15* q1 = &CBMQ[b1];
            const s32 c0 = q1->rp[0], c1 = q1->rp[1], c2 = q1->rp[2], c3 = q1->rp[3], c4 = q1->rp[4];
            const s32 x1 = (smlabb(smlatt(smulbb(pxpy, c0), pxpy, c0), pz16, c1) >> 5) + q1->t[0];
            const s32 y1 = (smlabt(smlatb(smulbt(pxpy, c1), pxpy, c2), pz16, c2) >> 5) + q1->t[1];
            const s32 z1 = (smlabb(smlatt(smulbb(pxpy, c3), pxpy, c3), pz16, c4) >> 5) + q1->t[2];
            const s32 f0 = (w0 << 6) + ((w0 + 2) >> 2), f1 = 16384 - f0;
            tc[0] = smlawb(smulwb(x0, f0), x1, f1) << 2;
            tc[1] = smlawb(smulwb(y0, f0), y1, f1) << 2;
            tc[2] = smlawb(smulwb(z0, f0), z1, f1) << 2;
        } else {
            skinLitVtx4Bone(vp, pxpy, pz16, CBMQ, lv, tc);
        }
        finishLitVtx(cam, tc, lv);
    }
}
static BL4_NOINLINE void skinLitVtxClip(const BL4Ctx* C, const BL4Cam* cam, const BL4Part* part, int nv,
                                        const M34Q15* CBMQ, LitVtx* lvBuf) {
    const u8* vp = part->vtx;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        LitVtx* lv = &lvBuf[vi]; s32 tc[3];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        lv->u12 = *(const s16*)(vp + 6); lv->v12 = *(const s16*)(vp + 8);
        if (vp[14] == 255) {
            const int b0 = vp[10];
            lv->b0 = (u8)b0;
            const M34Q15* q = &CBMQ[b0];
            const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
            tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
            tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
            tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
        } else if (vp[16] == 0 && vp[17] == 0) {
            const int b0 = vp[10], b1 = vp[11], w0 = vp[14], w1 = vp[15];
            lv->b0 = (u8)(w0 >= w1 ? b0 : b1);
            const M34Q15* q0 = &CBMQ[b0];
            const s32 a0 = q0->rp[0], a1 = q0->rp[1], a2 = q0->rp[2], a3 = q0->rp[3], a4 = q0->rp[4];
            const s32 x0 = (smlabb(smlatt(smulbb(pxpy, a0), pxpy, a0), pz16, a1) >> 5) + q0->t[0];
            const s32 y0 = (smlabt(smlatb(smulbt(pxpy, a1), pxpy, a2), pz16, a2) >> 5) + q0->t[1];
            const s32 z0 = (smlabb(smlatt(smulbb(pxpy, a3), pxpy, a3), pz16, a4) >> 5) + q0->t[2];
            const M34Q15* q1 = &CBMQ[b1];
            const s32 c0 = q1->rp[0], c1 = q1->rp[1], c2 = q1->rp[2], c3 = q1->rp[3], c4 = q1->rp[4];
            const s32 x1 = (smlabb(smlatt(smulbb(pxpy, c0), pxpy, c0), pz16, c1) >> 5) + q1->t[0];
            const s32 y1 = (smlabt(smlatb(smulbt(pxpy, c1), pxpy, c2), pz16, c2) >> 5) + q1->t[1];
            const s32 z1 = (smlabb(smlatt(smulbb(pxpy, c3), pxpy, c3), pz16, c4) >> 5) + q1->t[2];
            const s32 f0 = (w0 << 6) + ((w0 + 2) >> 2), f1 = 16384 - f0;
            tc[0] = smlawb(smulwb(x0, f0), x1, f1) << 2;
            tc[1] = smlawb(smulwb(y0, f0), y1, f1) << 2;
            tc[2] = smlawb(smulwb(z0, f0), z1, f1) << 2;
        } else {
            s32 cAcc[3] = {0,0,0};
            int bdom = vp[10], wmax = vp[14];
            for (int j = 0; j < 4; ++j) {
                int w = vp[14+j]; if (!w) continue;
                int b = vp[10+j];
                if (w > wmax) { wmax = w; bdom = b; }
                const M34Q15* q = &CBMQ[b];
                const s32 p0 = q->rp[0], p1 = q->rp[1], p2 = q->rp[2], p3 = q->rp[3], p4 = q->rp[4];
                const s32 pj0 = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + q->t[0];
                const s32 pj1 = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + q->t[1];
                const s32 pj2 = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + q->t[2];
                cAcc[0] += (pj0 >> 4) * w; cAcc[1] += (pj1 >> 4) * w; cAcc[2] += (pj2 >> 4) * w;
            }
            lv->b0 = (u8)bdom;
            for (int r = 0; r < 3; ++r) tc[r] = (cAcc[r] + (cAcc[r] >> 8)) >> 4;
        }
        s16 oc = outcodeCam(C, tc);
        lv->oc = oc;
        if (!(oc & 31)) finishLitVtx(cam, tc, lv); else lv->iz = 0;
    }
}

template<int SPEC>
static BL4_NOINLINE void drawPartLit16T(BL4Ctx* C, const BL4Model* m, const BL4Part* part, const BL4Tex* T,
                                        const BL4Pose* P, const s32* place, const M34 camM, const s32 WL[3],
                                        const Shade* S, int fastMode, BL4SkinSlot** pSkSlot) {
    const BL4Cam* cam = &C->cam;
    s32 rootCamZ = (s32)(((s64)camM[8] * place[3] + (s64)camM[9] * place[7] + (s64)camM[10] * place[11]) >> 16) + camM[11];
    const int maxDim = (fastMode == 1) ? ((rootCamZ >= (185 << 16)) ? 128 : 256)
                                       : ((rootCamZ >= (210 << 16)) ? 128 : ((rootCamZ >= (125 << 16)) ? 256 : 512));
    int lev = 0;
    while (lev + 1 < T->nlev && T->lev[lev + 1] && ((T->w >> lev) > maxDim || (T->h >> lev) > maxDim)) ++lev;
    const u8* lp = T->lev[lev];
    if (!lp) return;
    int lw = T->lw - lev; if (lw < 0) lw = 0;
    int lh = T->lh - lev; if (lh < 0) lh = 0;
    const int isTiled = (T->tiled != 0 && lw >= 2 && lh >= 2) ? 1 : 0;
    int nv = part->nv; if (nv > 3000) nv = 3000;
    LitVtx* lvBuf = (LitVtx*)g_tv;
    const int isRigid = (part->flags & 2) ? 1 : 0;
    const int fclamp = C->floorClampOn;
    const s32 fz = C->floorClampZ;
    const s32 camZcol[3] = { clamp15(camM[2]), clamp15(camM[6]), clamp15(camM[10]) };
    M34Q15 rwCamQ;
    s32 rigWZ[4] = {0,0,0,0};
    s16 rigLB[1][3] = {{0,0,0}}, rigHB[1][3] = {{0,0,0}};
    const M34Q15* CBMQ = 0;
    const s32 (*WZ)[4] = 0;
    const s16 (*LB)[3] = rigLB;
    const s16 (*HB)[3] = rigHB;
    int allIn = 0;

    if (isRigid) {
        M34 t, rw, rwCam;
        BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw);
        BL4_MatMul(camM, rw, rwCam); packM34Q15(rwCam, &rwCamQ);
        rigWZ[0] = clamp15(rw[8]); rigWZ[1] = clamp15(rw[9]); rigWZ[2] = clamp15(rw[10]); rigWZ[3] = rw[11];
        {
            s32 vW[3] = { cam->eye[0] - rw[3], cam->eye[1] - rw[7], cam->eye[2] - rw[11] };
            s32 hW[3] = {0,0,0};
            if (SPEC) {
                normalize16(vW);
                hW[0] = vW[0] + WL[0]; hW[1] = vW[1] + WL[1]; hW[2] = vW[2] + WL[2];
                normalize16(hW);
            }
            for (int j = 0; j < 3; ++j) {
                rigLB[0][j] = (s16)(((s64)rw[0*4+j]*WL[0] + (s64)rw[1*4+j]*WL[1] + (s64)rw[2*4+j]*WL[2]) >> 18);
                if (SPEC) rigHB[0][j] = (s16)(((s64)rw[0*4+j]*hW[0] + (s64)rw[1*4+j]*hW[1] + (s64)rw[2*4+j]*hW[2]) >> 18);
            }
        }
        for (int vi = 0; vi < nv; ++vi) {
            const u8* vp = part->vtx + vi * 20; LitVtx* lv = &lvBuf[vi]; s32 tc[3];
            s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
            lv->u12 = *(const s16*)(vp+6); lv->v12 = *(const s16*)(vp+8);
            lv->b0 = 0; lv->pad = 0;
            xformChar32(&rwCamQ, px, py, pz, tc);
            if (fclamp) {
                s32 wz = (smlawb(smlawb(smulwb(px, rigWZ[0]), py, rigWZ[1]), pz, rigWZ[2]) << 1) + rigWZ[3];
                applyFloorClampCam(camZcol, fz, wz, tc);
            }
            s16 oc = outcodeCam(C, tc);
            lv->oc = oc;
            if (!(oc & 31)) finishLitVtx(cam, tc, lv); else lv->iz = 0;
        }
    } else {
        BL4SkinSlot* skSlot = *pSkSlot;
        if (!skSlot) { skSlot = getSkinSlot(m, P, place); *pSkSlot = skSlot; }
        int preOk = skSlot->preValid && (skSlot->preMode <= fastMode) && (!SPEC || skSlot->preHasHB);
        if (preOk) {
            for (int k = 0; k < 12; ++k) if (skSlot->preCam[k] != camM[k]) { preOk = 0; break; }
            if (preOk && (skSlot->preWL[0] != WL[0] || skSlot->preWL[1] != WL[1] || skSlot->preWL[2] != WL[2])) preOk = 0;
        }
        if (!preOk) {
            int nb = m->nBones;
            M34Q15 camMQ; packM34Q15(camM, &camMQ);
            for (int i = 0; i < nb; ++i) {
                if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue; /* skip unused facial/helper bones! */
                const s32* sm = skSlot->SW[i];
                matMulCamBoneQ15(&camMQ, camM, sm, &skSlot->CBMQ[i]);
                s32 hW[3] = {0,0,0};
                if (SPEC) {
                    s32 vW[3] = { cam->eye[0] - sm[3], cam->eye[1] - sm[7], cam->eye[2] - sm[11] };
                    normalize16(vW);
                    hW[0] = vW[0] + WL[0]; hW[1] = vW[1] + WL[1]; hW[2] = vW[2] + WL[2];
                    normalize16(hW);
                }
                for (int j = 0; j < 3; ++j) {
                    skSlot->LB[i][j] = (s16)((((s64)sm[0*4+j]*WL[0] + (s64)sm[1*4+j]*WL[1] + (s64)sm[2*4+j]*WL[2]) >> 18));
                    if (SPEC) skSlot->HB[i][j] = (s16)((((s64)sm[0*4+j]*hW[0] + (s64)sm[1*4+j]*hW[1] + (s64)sm[2*4+j]*hW[2]) >> 18));
                }
            }
            for (int k = 0; k < 12; ++k) skSlot->preCam[k] = camM[k];
            skSlot->preWL[0] = WL[0]; skSlot->preWL[1] = WL[1]; skSlot->preWL[2] = WL[2];
            skSlot->preMode = fastMode; skSlot->preNeedSpec = 0; skSlot->preHasHB = SPEC;
            skSlot->preAllIn = computeSkinAllInGuard(C, m, P, place, camM);
            skSlot->preValid = 1;
        }
        CBMQ = skSlot->CBMQ;
        WZ = skSlot->WZ;
        LB = skSlot->LB;
        HB = skSlot->HB;
        allIn = (!fclamp && skSlot->preAllIn);
        if (allIn)        skinLitVtxAllIn(cam, part, nv, CBMQ, lvBuf);
        else if (!fclamp) skinLitVtxClip(C, cam, part, nv, CBMQ, lvBuf);
        else              skinLitVtxClamp(C, cam, part, nv, CBMQ, WZ, fz, camZcol, lvBuf);
    }

    if (allIn) {
        drawLitTrisAllInT<SPEC>(C, lvBuf, part->idx, part->nt, lp, lw, lh, isTiled, S, LB, HB);
    } else {
        drawLitTrisClipT<SPEC>(C, part, lvBuf, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, lp, lw, lh, isTiled, S, LB, HB);
    }
}

static inline void drawPartLit16(BL4Ctx* C, const BL4Model* m, const BL4Part* part, const BL4Tex* T,
                                 const BL4Pose* P, const s32* place, const M34 camM, const s32 WL[3],
                                 const Shade* S, int fastMode, int needSpec, BL4SkinSlot** pSkSlot) {
    if (needSpec) drawPartLit16T<1>(C, m, part, T, P, place, camM, WL, S, fastMode, pSkSlot);
    else          drawPartLit16T<0>(C, m, part, T, P, place, camM, WL, S, fastMode, pSkSlot);
}

/* ============================================================ Fast 16-bit Character Alpha (v0.41.0)
 * Replaces -Os 32-bit rasterTri() fallback for pass==1 hair/beard/eyelashes on L1-L4 (ALL 10 alpha fighters!):
 * - Reuses warm skSlot & 16B FastVtx/LitVtx + 1-LDR SMULBB rigid/skinned transforms
 * - Early-outs on a5==0 (~70% transparent hair texels!) BEFORE diffuse fetch, normal-map lighting, or FB read!
 * - Zero C->st.spans fallback, zero extra RAM, crisp full-res 128x128/256x128 hair/fringes! */
static BL4_NOINLINE void rasterTriAlphaFast16(BL4Ctx* C, const FastVtx* A, const FastVtx* B, const FastVtx* D,
                                              const BL4Tex* T, const Shade* S) {
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 ar = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
    if (ar >= 0) return;
    const int cw = C->w, ch = C->h;
    const FastVtx *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    if (c_->sy4 < b_->sy4) { tmp = b_; b_ = c_; c_ = tmp; }
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    s32 ys = ((s32)a_->sy4 + 7) >> 4, ye = ((s32)c_->sy4 + 7) >> 4;
    if (ys < 0) ys = 0; if (ye > ch) ye = ch;
    if (ys >= ye) return;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 dx1 = (s16)xy1 - X0q, dx2 = (s16)xy2 - X0q;
    const s32 dy1 = (xy1 >> 16) - Y0q, dy2 = (xy2 >> 16) - Y0q;
    const s32 iz0 = A->iz << 4;
    const s32 Au = (s32)A->u12 << 4, Av = (s32)A->v12 << 4;
    s32 dizx, dizy, dux, duy, dvx, dvy;
    const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
    if ((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
        (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
        (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u) {
        const u32 ua = (u32)(-ar);
        const int lz = clz32(ua);
        const u32 rq = rcp61f(ua << lz);
        const int sh0 = 53 - lz, shU = 49 - lz;
        dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
        dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
        const s32 du1r = (s32)B->u12 - (s32)A->u12, du2r = (s32)D->u12 - (s32)A->u12;
        const s32 dv1r = (s32)B->v12 - (s32)A->v12, dv2r = (s32)D->v12 - (s32)A->v12;
        dux = grad32_pos(du2r * dy1 - du1r * dy2, rq, shU);
        duy = grad32_pos(du1r * dx2 - du2r * dx1, rq, shU);
        dvx = grad32_pos(dv2r * dy1 - dv1r * dy2, rq, shU);
        dvy = grad32_pos(dv1r * dx2 - dv2r * dx1, rq, shU);
    } else {
        s32 g6[6];
        if (!computeCharFastGrads64(A, B, D, g6)) return;
        dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
    }
    int lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
    if (lev < T->dif565Shift) lev = T->dif565Shift;
    while (lev > T->dif565Shift && (T->lw - lev < 1 || T->lh - lev < 1 || !T->alpha[lev] || !T->dif565[lev])) --lev;
    const u16* dp16 = T->dif565[lev];
    const u8* ap = T->alpha[lev];
    if (!dp16 || !ap) return;
    const int lw = T->lw - lev, lh = T->lh - lev;
    if (lw < 1 || lh < 1) return;
    const int apTiled = (T->tiled != 0 && lw >= 2 && lh >= 2) ? 1 : 0;
    const int dpTiled = (lw == 8 && lh == 8) ? 1 : 0;
    int lR, lG, lB; triLitFromLzFast(S, A, B, D, &lR, &lG, &lB);
    const s32 litR5 = lR + (lR >> 5), litG6 = lG + (lG >> 6), litB5 = lB + (lB >> 5);
    const s32 litRB = ((litB5 & 0xFFFF) << 16) | (litR5 & 0xFFFF);
    const s32 asx = (s32)a_->sx4 << 12, bsx = (s32)b_->sx4 << 12;
    const s32 ymid = ((s32)b_->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c_->sx4 - (s32)a_->sx4, (s32)c_->sy4 - (s32)a_->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b_->sx4 - (s32)a_->sx4, (s32)b_->sy4 - (s32)a_->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c_->sx4 - (s32)b_->sx4, (s32)c_->sy4 - (s32)b_->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a_->sy4;
    const s32 dy4 = (ys << 4) + 8 - Y0q, dx4 = 8 - X0q;
    s32 xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    const s32 xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (s32)b_->sy4) * slBC) >> 4)) : 0;
    s32 xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                         : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b_->sy4) * slBC) >> 4));
    s32 slB = (ys < ymid) ? slAB : slBC;
    const u32 duu = (u32)dux << 12, dvv = (u32)dvx << 12;
    const u32 duy32 = (u32)duy << 12, dvy32 = (u32)dvy << 12;
    u32 izRow = (u32)iz0 + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
    u32 uRow  = ((u32)Au << 16) + (((u32)dx4 * (u32)dux) << 8) + (((u32)dy4 * (u32)duy) << 8);
    u32 vRow  = ((u32)Av << 16) + (((u32)dx4 * (u32)dvx) << 8) + (((u32)dy4 * (u32)dvy) << 8);
    const int shX = 32 - lw, shY = 32 - lh, rshY = 32 - lh - lw;
    const u32 maskY = (u32)((1 << lh) - 1) << lw;
    C->st.trisDrawn++;
    int pix = 0;
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 < xi1) {
            const int rowOff = y * cw + xi0;
            u16* fp = C->fb16 + rowOff;
            const u16* zp = C->zb + rowOff;
            u16* fpEnd = fp + (xi1 - xi0);
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u32 uu = uRow + duu * (u32)xi0, vv = vRow + dvv * (u32)xi0;
            for (; fp < fpEnd; ++fp, ++zp, iz4 += dizx, uu += duu, vv += dvv) {
                if ((iz4 >> 14) <= *zp) continue;
                u32 ti = apTiled ? (u32)tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)
                                 : (((vv >> rshY) & maskY) | (uu >> shX));
                u32 a5 = ((u32)ap[ti] + 4u) >> 3;
                if (!a5) continue;
                u32 p = (dpTiled == apTiled) ? dp16[ti]
                        : (dpTiled ? dp16[tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)]
                                   : dp16[((vv >> rshY) & maskY) | (uu >> shX)]);
                int r5 = usat5_s12(smulbb((s32)(p >> 11), litRB));
                int g6 = usat6_s12(smulbb((s32)((p >> 5) & 63u), litG6));
                int b5 = usat5_s12(smulbt((s32)(p & 31u), litRB));
                u32 s565 = ((u32)r5 << 11) | ((u32)g6 << 5) | (u32)b5;
                if (a5 >= 31u) { *fp = (u16)s565; }
                else {
                    u32 d565 = *fp;
                    u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                    *fp = (u16)(m | (m >> 16));
                }
                ++pix;
            }
        }
    }
    C->st.pixels += pix;
}

template<int SPEC>
static BL4_NOINLINE void rasterTriAlphaLit16T(BL4Ctx* C, const LitVtx* A, const LitVtx* B, const LitVtx* D,
                                              const BL4Tex* T, const Shade* S, const s16 (*LB)[3], const s16 (*HB)[3]) {
    const s32 xy0 = *(const s32*)&A->sx4;
    const s32 xy1 = *(const s32*)&B->sx4;
    const s32 xy2 = *(const s32*)&D->sx4;
    const s32 ar = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
    if (ar >= 0) return;
    const int cw = C->w, ch = C->h;
    const LitVtx *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    if (c_->sy4 < b_->sy4) { tmp = b_; b_ = c_; c_ = tmp; }
    if (b_->sy4 < a_->sy4) { tmp = a_; a_ = b_; b_ = tmp; }
    s32 ys = ((s32)a_->sy4 + 7) >> 4, ye = ((s32)c_->sy4 + 7) >> 4;
    if (ys < 0) ys = 0; if (ye > ch) ye = ch;
    if (ys >= ye) return;
    const s32 X0q = (s16)xy0, Y0q = xy0 >> 16;
    const s32 dx1 = (s16)xy1 - X0q, dx2 = (s16)xy2 - X0q;
    const s32 dy1 = (xy1 >> 16) - Y0q, dy2 = (xy2 >> 16) - Y0q;
    const s32 iz0 = A->iz << 4;
    const s32 Au = (s32)A->u12 << 4, Av = (s32)A->v12 << 4;
    s32 dizx, dizy, dux, duy, dvx, dvy;
    const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
    if ((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
        (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
        (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u) {
        const u32 ua = (u32)(-ar);
        const int lz = clz32(ua);
        const u32 rq = rcp61f(ua << lz);
        const int sh0 = 53 - lz, shU = 49 - lz;
        dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
        dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
        const s32 du1r = (s32)B->u12 - (s32)A->u12, du2r = (s32)D->u12 - (s32)A->u12;
        const s32 dv1r = (s32)B->v12 - (s32)A->v12, dv2r = (s32)D->v12 - (s32)A->v12;
        dux = grad32_pos(du2r * dy1 - du1r * dy2, rq, shU);
        duy = grad32_pos(du1r * dx2 - du2r * dx1, rq, shU);
        dvx = grad32_pos(dv2r * dy1 - dv1r * dy2, rq, shU);
        dvy = grad32_pos(dv1r * dx2 - dv2r * dx1, rq, shU);
    } else {
        s32 g6[6];
        if (!computeCharLitGrads64(A, B, D, g6)) return;
        dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
    }
    int lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
    while (lev > 0 && (T->lw - lev < 1 || T->lh - lev < 1 || !T->alpha[lev] || !T->lev[lev])) --lev;
    const u8* lp = T->lev[lev];
    const u8* ap = T->alpha[lev];
    if (!lp || !ap) return;
    const int lw = T->lw - lev, lh = T->lh - lev;
    if (lw < 1 || lh < 1) return;
    const int isTiled = (T->tiled != 0 && lw >= 2 && lh >= 2) ? 1 : 0;
    LitTriCtx lt = { A, B, D, ar, 0, 0, 0, 0, lp, lw, lh, isTiled, S, LB, HB };
    LitTriLH triLH; computeLitTriLH<SPEC>(&lt, &triLH);
    const s32 asx = (s32)a_->sx4 << 12, bsx = (s32)b_->sx4 << 12;
    const s32 ymid = ((s32)b_->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c_->sx4 - (s32)a_->sx4, (s32)c_->sy4 - (s32)a_->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b_->sx4 - (s32)a_->sx4, (s32)b_->sy4 - (s32)a_->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c_->sx4 - (s32)b_->sx4, (s32)c_->sy4 - (s32)b_->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a_->sy4;
    const s32 dy4 = (ys << 4) + 8 - Y0q, dx4 = 8 - X0q;
    s32 xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    const s32 xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (s32)b_->sy4) * slBC) >> 4)) : 0;
    s32 xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                         : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b_->sy4) * slBC) >> 4));
    s32 slB = (ys < ymid) ? slAB : slBC;
    const u32 duu = (u32)dux << 12, dvv = (u32)dvx << 12;
    const u32 duy32 = (u32)duy << 12, dvy32 = (u32)dvy << 12;
    u32 izRow = (u32)iz0 + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
    u32 uRow  = ((u32)Au << 16) + (((u32)dx4 * (u32)dux) << 8) + (((u32)dy4 * (u32)duy) << 8);
    u32 vRow  = ((u32)Av << 16) + (((u32)dx4 * (u32)dvx) << 8) + (((u32)dy4 * (u32)dvy) << 8);
    const int shX = 32 - lw, shY = 32 - lh, rshY = 32 - lh - lw;
    const u32 maskY = (u32)((1 << lh) - 1) << lw;
    C->st.trisDrawn++;
    int pix = 0;
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 < xi1) {
            const int rowOff = y * cw + xi0;
            u16* fp = C->fb16 + rowOff;
            const u16* zp = C->zb + rowOff;
            u16* fpEnd = fp + (xi1 - xi0);
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u32 uu = uRow + duu * (u32)xi0, vv = vRow + dvv * (u32)xi0;
            for (; fp < fpEnd; ++fp, ++zp, iz4 += dizx, uu += duu, vv += dvv) {
                if ((iz4 >> 14) <= *zp) continue;
                u32 ti = isTiled ? (u32)tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)
                                 : (((vv >> rshY) & maskY) | (uu >> shX));
                u32 a5 = ((u32)ap[ti] + 4u) >> 3;
                if (!a5) continue;
                u32 s565 = shadeLit16PxCtxT<SPEC>(S, lp, ti << 3, &triLH);
                if (a5 >= 31u) { *fp = (u16)s565; }
                else {
                    u32 d565 = *fp;
                    u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                    *fp = (u16)(m | (m >> 16));
                }
                ++pix;
            }
        }
    }
    C->st.pixels += pix;
}

static BL4_NOINLINE int drawPartAlpha16(BL4Ctx* C, const BL4Model* m, const BL4Part* part, const BL4Tex* T,
                                        const BL4Pose* P, const s32* place, const M34 camM, const s32 WL[3],
                                        const Shade* S, int fastMode, int needSpec, BL4SkinSlot** pSkSlot) {
    const BL4Cam* cam = &C->cam;
    const int useFast = (fastMode == 2 && T->dif565[T->dif565Shift] != 0);
    if (useFast) {
        if (!T->alpha[T->dif565Shift] || !T->dif565[T->dif565Shift]) return 0;
    } else {
        if (!T->alpha[0] || !T->lev[0]) return 0;
    }
    int nv = part->nv; if (nv > 3000) nv = 3000;
    const int isRigid = (part->flags & 2) ? 1 : 0;
    const int fclamp = C->floorClampOn;
    const s32 fz = C->floorClampZ;
    const s32 camZcol[3] = { clamp15(camM[2]), clamp15(camM[6]), clamp15(camM[10]) };
    const int nt = part->nt;
    const u16* idx = part->idx;

    if (useFast) {
        FastVtx* fvBuf = (FastVtx*)g_tv;
        M34Q15 rwCamQ; s32 rigWZ[4] = {0,0,0,0};
        const M34Q15* CBMQ = 0; const s32 (*WZ)[4] = 0;
        int allIn = 0;
        if (isRigid) {
            M34 t, rw, rwCam;
            BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw);
            BL4_MatMul(camM, rw, rwCam); packM34Q15(rwCam, &rwCamQ);
            rigWZ[0] = clamp15(rw[8]); rigWZ[1] = clamp15(rw[9]); rigWZ[2] = clamp15(rw[10]); rigWZ[3] = rw[11];
            const s16 rLz = (s16)(((s64)rw[0*4+2] * WL[0] + (s64)rw[1*4+2] * WL[1] + (s64)rw[2*4+2] * WL[2]) >> 18);
            const s32 p0 = rwCamQ.rp[0], p1 = rwCamQ.rp[1], p2 = rwCamQ.rp[2], p3 = rwCamQ.rp[3], p4 = rwCamQ.rp[4];
            const s32 t0 = rwCamQ.t[0], t1 = rwCamQ.t[1], t2 = rwCamQ.t[2];
            int ocOr = 0;
            const u8* vp = part->vtx;
            for (int vi = 0; vi < nv; ++vi, vp += 20) {
                FastVtx* fv = &fvBuf[vi]; s32 tc[3];
                const s32 pxpy = *(const s32*)(vp), pz16 = *(const s16*)(vp + 4);
                fv->u12 = *(const s16*)(vp + 6); fv->v12 = *(const s16*)(vp + 8);
                tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + t0;
                tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + t1;
                tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + t2;
                if (fclamp) {
                    s32 wz = (smlabb(smlabb(smulbb((s16)pxpy, rigWZ[0]), (s16)(pxpy >> 16), rigWZ[1]), pz16, rigWZ[2]) >> 5) + rigWZ[3];
                    applyFloorClampCam(camZcol, fz, wz, tc);
                }
                fv->Lz = rLz;
                s16 oc = outcodeCam(C, tc);
                fv->oc = oc; ocOr |= oc;
                if (!(oc & 31)) finishFastVtx(cam, tc, fv); else fv->iz = 0;
            }
            allIn = ((ocOr & 31) == 0);
        } else {
            BL4SkinSlot* skSlot = *pSkSlot;
            if (!skSlot) { skSlot = getSkinSlot(m, P, place); *pSkSlot = skSlot; }
            int preOk = skSlot->preValid && (skSlot->preMode <= 2);
            if (preOk) {
                for (int k = 0; k < 12; ++k) if (skSlot->preCam[k] != camM[k]) { preOk = 0; break; }
                if (preOk && (skSlot->preWL[0] != WL[0] || skSlot->preWL[1] != WL[1] || skSlot->preWL[2] != WL[2])) preOk = 0;
            }
            if (!preOk) {
                int nb = m->nBones;
                M34Q15 camMQ; packM34Q15(camM, &camMQ);
                for (int i = 0; i < nb; ++i) {
                    if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue;
                    const s32* sm = skSlot->SW[i];
                    matMulCamBoneQ15(&camMQ, camM, sm, &skSlot->CBMQ[i]);
                    skSlot->LB[i][2] = (s16)(((s64)sm[0*4+2] * WL[0] + (s64)sm[1*4+2] * WL[1] + (s64)sm[2*4+2] * WL[2]) >> 18);
                }
                for (int k = 0; k < 12; ++k) skSlot->preCam[k] = camM[k];
                skSlot->preWL[0] = WL[0]; skSlot->preWL[1] = WL[1]; skSlot->preWL[2] = WL[2];
                skSlot->preMode = 2; skSlot->preNeedSpec = 0; skSlot->preHasHB = 0;
                skSlot->preAllIn = computeSkinAllInGuard(C, m, P, place, camM);
                skSlot->preValid = 1;
            }
            CBMQ = skSlot->CBMQ; WZ = skSlot->WZ;
            const int pi = (int)(part - m->part);
            const u8* domB = (pi >= 0 && pi < BL4_MAXPARTS && m->domBoneOff[pi] != 0xFFFFu) ? (m->domBone + m->domBoneOff[pi]) : 0;
            allIn = (!fclamp && skSlot->preAllIn);
            if (allIn)        skinFastVtxAllIn(cam, part, nv, domB, CBMQ, skSlot->LB, fvBuf);
            else if (!fclamp) skinFastVtxClip(C, cam, part, nv, domB, CBMQ, skSlot->LB, fvBuf);
            else              skinFastVtxClamp(C, cam, part, nv, domB, CBMQ, WZ, skSlot->LB, fz, camZcol, fvBuf);
        }
        C->st.tris += nt;
        if (allIn) {
            for (int ti = 0; ti < nt; ++ti)
                rasterTriAlphaFast16(C, &fvBuf[idx[ti*3]], &fvBuf[idx[ti*3+1]], &fvBuf[idx[ti*3+2]], T, S);
        } else {
            for (int ti = 0; ti < nt; ++ti) {
                int i0 = idx[ti*3], i1 = idx[ti*3+1], i2 = idx[ti*3+2];
                const FastVtx *a = &fvBuf[i0], *b = &fvBuf[i1], *c = &fvBuf[i2];
                if (a->oc & b->oc & c->oc) continue;
                if (!((a->oc | b->oc | c->oc) & 31)) {
                    rasterTriAlphaFast16(C, a, b, c, T, S);
                    continue;
                }
                s32 cam3[3][3];
                skinFastCamPos(part, i0, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[0]);
                skinFastCamPos(part, i1, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[1]);
                skinFastCamPos(part, i2, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[2]);
                FastVtx poly[10];
                int n = clipFastTri(C, fvBuf, i0, i1, i2, cam3, poly);
                for (int i = 1; i + 1 < n; ++i)
                    rasterTriAlphaFast16(C, &poly[0], &poly[i], &poly[i+1], T, S);
            }
        }
        return 1;
    }

    /* L2-L4 normal-mapped (+spec) 16-bit character alpha (per-tri fastMipClz exact mip parity!) */
    LitVtx* lvBuf = (LitVtx*)g_tv;
    M34Q15 rwCamQ; s32 rigWZ[4] = {0,0,0,0};
    s16 rigLB[1][3] = {{0,0,0}}, rigHB[1][3] = {{0,0,0}};
    const M34Q15* CBMQ = 0; const s32 (*WZ)[4] = 0;
    const s16 (*LB)[3] = rigLB; const s16 (*HB)[3] = rigHB;
    int allIn = 0;
    if (isRigid) {
        M34 t, rw, rwCam;
        BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw);
        BL4_MatMul(camM, rw, rwCam); packM34Q15(rwCam, &rwCamQ);
        rigWZ[0] = clamp15(rw[8]); rigWZ[1] = clamp15(rw[9]); rigWZ[2] = clamp15(rw[10]); rigWZ[3] = rw[11];
        s32 vW[3] = { cam->eye[0] - rw[3], cam->eye[1] - rw[7], cam->eye[2] - rw[11] }, hW[3] = {0,0,0};
        if (needSpec) {
            normalize16(vW);
            hW[0] = vW[0] + WL[0]; hW[1] = vW[1] + WL[1]; hW[2] = vW[2] + WL[2];
            normalize16(hW);
        }
        for (int j = 0; j < 3; ++j) {
            rigLB[0][j] = (s16)(((s64)rw[0*4+j]*WL[0] + (s64)rw[1*4+j]*WL[1] + (s64)rw[2*4+j]*WL[2]) >> 18);
            if (needSpec) rigHB[0][j] = (s16)(((s64)rw[0*4+j]*hW[0] + (s64)rw[1*4+j]*hW[1] + (s64)rw[2*4+j]*hW[2]) >> 18);
        }
        const s32 p0 = rwCamQ.rp[0], p1 = rwCamQ.rp[1], p2 = rwCamQ.rp[2], p3 = rwCamQ.rp[3], p4 = rwCamQ.rp[4];
        const s32 t0 = rwCamQ.t[0], t1 = rwCamQ.t[1], t2 = rwCamQ.t[2];
        int ocOr = 0;
        const u8* vp = part->vtx;
        for (int vi = 0; vi < nv; ++vi, vp += 20) {
            LitVtx* lv = &lvBuf[vi]; s32 tc[3];
            const s32 pxpy = *(const s32*)(vp), pz16 = *(const s16*)(vp + 4);
            lv->u12 = *(const s16*)(vp + 6); lv->v12 = *(const s16*)(vp + 8);
            lv->b0 = 0; lv->pad = 0;
            tc[0] = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 5) + t0;
            tc[1] = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 5) + t1;
            tc[2] = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 5) + t2;
            if (fclamp) {
                s32 wz = (smlabb(smlabb(smulbb((s16)pxpy, rigWZ[0]), (s16)(pxpy >> 16), rigWZ[1]), pz16, rigWZ[2]) >> 5) + rigWZ[3];
                applyFloorClampCam(camZcol, fz, wz, tc);
            }
            s16 oc = outcodeCam(C, tc);
            lv->oc = oc; ocOr |= oc;
            if (!(oc & 31)) finishLitVtx(cam, tc, lv); else lv->iz = 0;
        }
        allIn = ((ocOr & 31) == 0);
    } else {
        BL4SkinSlot* skSlot = *pSkSlot;
        if (!skSlot) { skSlot = getSkinSlot(m, P, place); *pSkSlot = skSlot; }
        int preOk = skSlot->preValid && (skSlot->preMode <= fastMode) && (!needSpec || skSlot->preHasHB);
        if (preOk) {
            for (int k = 0; k < 12; ++k) if (skSlot->preCam[k] != camM[k]) { preOk = 0; break; }
            if (preOk && (skSlot->preWL[0] != WL[0] || skSlot->preWL[1] != WL[1] || skSlot->preWL[2] != WL[2])) preOk = 0;
        }
        if (!preOk) {
            int nb = m->nBones;
            M34Q15 camMQ; packM34Q15(camM, &camMQ);
            for (int i = 0; i < nb; ++i) {
                if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue;
                const s32* sm = skSlot->SW[i];
                matMulCamBoneQ15(&camMQ, camM, sm, &skSlot->CBMQ[i]);
                s32 hW[3] = {0,0,0};
                if (needSpec) {
                    s32 vW[3] = { cam->eye[0] - sm[3], cam->eye[1] - sm[7], cam->eye[2] - sm[11] };
                    normalize16(vW);
                    hW[0] = vW[0] + WL[0]; hW[1] = vW[1] + WL[1]; hW[2] = vW[2] + WL[2];
                    normalize16(hW);
                }
                for (int j = 0; j < 3; ++j) {
                    skSlot->LB[i][j] = (s16)(((s64)sm[0*4+j]*WL[0] + (s64)sm[1*4+j]*WL[1] + (s64)sm[2*4+j]*WL[2]) >> 18);
                    if (needSpec) skSlot->HB[i][j] = (s16)(((s64)sm[0*4+j]*hW[0] + (s64)sm[1*4+j]*hW[1] + (s64)sm[2*4+j]*hW[2]) >> 18);
                }
            }
            for (int k = 0; k < 12; ++k) skSlot->preCam[k] = camM[k];
            skSlot->preWL[0] = WL[0]; skSlot->preWL[1] = WL[1]; skSlot->preWL[2] = WL[2];
            skSlot->preMode = fastMode; skSlot->preNeedSpec = 0; skSlot->preHasHB = needSpec;
            skSlot->preAllIn = computeSkinAllInGuard(C, m, P, place, camM);
            skSlot->preValid = 1;
        }
        CBMQ = skSlot->CBMQ; WZ = skSlot->WZ; LB = skSlot->LB; HB = skSlot->HB;
        allIn = (!fclamp && skSlot->preAllIn);
        if (allIn)        skinLitVtxAllIn(cam, part, nv, CBMQ, lvBuf);
        else if (!fclamp) skinLitVtxClip(C, cam, part, nv, CBMQ, lvBuf);
        else              skinLitVtxClamp(C, cam, part, nv, CBMQ, WZ, fz, camZcol, lvBuf);
    }
    C->st.tris += nt;
    if (allIn) {
        for (int ti = 0; ti < nt; ++ti) {
            if (needSpec) rasterTriAlphaLit16T<1>(C, &lvBuf[idx[ti*3]], &lvBuf[idx[ti*3+1]], &lvBuf[idx[ti*3+2]], T, S, LB, HB);
            else          rasterTriAlphaLit16T<0>(C, &lvBuf[idx[ti*3]], &lvBuf[idx[ti*3+1]], &lvBuf[idx[ti*3+2]], T, S, LB, HB);
        }
    } else {
        for (int ti = 0; ti < nt; ++ti) {
            int i0 = idx[ti*3], i1 = idx[ti*3+1], i2 = idx[ti*3+2];
            const LitVtx *a = &lvBuf[i0], *b = &lvBuf[i1], *c = &lvBuf[i2];
            if (a->oc & b->oc & c->oc) continue;
            if (!((a->oc | b->oc | c->oc) & 31)) {
                if (needSpec) rasterTriAlphaLit16T<1>(C, a, b, c, T, S, LB, HB);
                else          rasterTriAlphaLit16T<0>(C, a, b, c, T, S, LB, HB);
                continue;
            }
            s32 cam3[3][3];
            skinLitCamPos(part, i0, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[0]);
            skinLitCamPos(part, i1, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[1]);
            skinLitCamPos(part, i2, isRigid, &rwCamQ, CBMQ, fclamp, fz, camZcol, rigWZ, WZ, cam3[2]);
            LitVtx poly[10];
            int n = clipLitTri(C, lvBuf, i0, i1, i2, cam3, poly);
            for (int i = 1; i + 1 < n; ++i) {
                if (needSpec) rasterTriAlphaLit16T<1>(C, &poly[0], &poly[i], &poly[i+1], T, S, LB, HB);
                else          rasterTriAlphaLit16T<0>(C, &poly[0], &poly[i], &poly[i+1], T, S, LB, HB);
            }
        }
    }
    return 1;
}

static BL4_NOINLINE void drawModelPasses(BL4Ctx* C, const BL4Model* m, const BL4Pose* P, const s32* place, int pStart, int pEnd) {
    /* Early exit if model has no parts matching requested pass range (e.g. Shen Lo has 0 alpha parts!) */
    int anyPart = 0;
    for (int pi = 0; pi < m->nParts; ++pi) {
        int b = m->part[pi].flags & 1;
        if (b >= pStart && b < pEnd) { anyPart = 1; break; }
    }
    if (!anyPart) return;
    const BL4Cam* cam = &C->cam; C->gx = ratio16(C->w, cam->foc); C->gy = ratio16(C->h, cam->foc);
    /* camera 3x4: rot | -rot*eye */
    M34 camM; for (int r = 0; r < 3; ++r) { for (int c = 0; c < 3; ++c) camM[r*4+c] = cam->rot[r*3+c];
        camM[r*4+3] = -(s32)(((s64)cam->rot[r*3]*cam->eye[0] + (s64)cam->rot[r*3+1]*cam->eye[1] + (s64)cam->rot[r*3+2]*cam->eye[2]) >> 16); }
    s32 WL[3] = { -C->light.dir[0], -C->light.dir[1], -C->light.dir[2] }; normalize16(WL);
    Shade S;
    S.ambR = C->light.amb[0] >> 3; S.ambG = C->light.amb[1] >> 3; S.ambB = C->light.amb[2] >> 3;
    S.dltR = (C->light.col[0] - C->light.amb[0]) >> 3; S.dltG = (C->light.col[1] - C->light.amb[1]) >> 3; S.dltB = (C->light.col[2] - C->light.amb[2]) >> 3;
    S.lcR = C->light.col[0]; S.lcG = C->light.col[1]; S.lcB = C->light.col[2];
    S.litR = S.ambR + ((46000 * S.dltR) >> 16); S.litG = S.ambG + ((46000 * S.dltG) >> 16); S.litB = S.ambB + ((46000 * S.dltB) >> 16);
    BL4SkinSlot* skSlot = 0;
    int nb = m->nBones;
    const int fastMode = C->charFast;
    for (int pass = pStart; pass < pEnd; ++pass)                  /* opaque parts first, then blended */
    for (int pi = 0; pi < m->nParts; ++pi) {
        const BL4Part* part = &m->part[pi]; int blend = part->flags & 1; if (blend != pass) continue;
        const BL4Tex* T = &m->tex[part->tex];
        if (fastMode == 2 && C->fb16 != 0 && !blend && T->dif565[T->dif565Shift] != 0) {
            drawPartFast16(C, m, part, T, P, place, camM, WL, &S, &skSlot);
            continue;
        }
        const int needSpec = (fastMode == 0) && (T->hasSpec != 0);
        if (C->fb16 != 0 && !blend && !C->bilinear && fastMode <= 1) {
            drawPartLit16(C, m, part, T, P, place, camM, WL, &S, fastMode, needSpec, &skSlot);
            continue;
        }
        if (C->fb16 != 0 && blend && !C->bilinear && fastMode <= 2 && T->alpha[0] != 0) {
            if (drawPartAlpha16(C, m, part, T, P, place, camM, WL, &S, fastMode, needSpec, &skSlot)) continue;
        }
        int nv = part->nv; if (nv > 3000) nv = 3000;
        const int fclamp = C->floorClampOn;
        const s32 fz = C->floorClampZ;
        const s32 camZcol[3] = { clamp15(camM[2]), clamp15(camM[6]), clamp15(camM[10]) };
        if (part->flags & 2) {                                    /* rigid part (hair): single matrix + bone-space eye */
            M34 t, rw, rwCam; M34Q15 rwCamQ;
            BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw);
            BL4_MatMul(camM, rw, rwCam); packM34Q15(rwCam, &rwCamQ);
            const s32 rigWZ[4] = { clamp15(rw[8]), clamp15(rw[9]), clamp15(rw[10]), rw[11] };
            s32 rL[3] = {0,0,0}, rE[3] = {0,0,0};
            s16 rLq[3] = {0,0,0};
            {
                s32 ex = cam->eye[0] - rw[3], ey = cam->eye[1] - rw[7], ez = cam->eye[2] - rw[11];
                int j0 = (fastMode == 2) ? 2 : 0;
                for (int j = j0; j < 3; ++j) {
                    rL[j] = (s32)(((s64)rw[0*4+j]*WL[0] + (s64)rw[1*4+j]*WL[1] + (s64)rw[2*4+j]*WL[2]) >> 16);
                    rLq[j] = (s16)(rL[j] >> 2);
                    if (needSpec) rE[j] = (s32)(((s64)rw[0*4+j]*ex + (s64)rw[1*4+j]*ey + (s64)rw[2*4+j]*ez) >> 16);
                }
            }
            for (int vi = 0; vi < nv; ++vi) {
                const u8* vp = part->vtx + vi * 20; TV* tv = &g_tv[vi]; s32* tc = g_tvCam[vi];
                s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
                tv->u = (s32)(*(const s16*)(vp+6)) << 4; tv->v = (s32)(*(const s16*)(vp+8)) << 4;
                xformChar32(&rwCamQ, px, py, pz, tc);
                if (fclamp) {
                    s32 wz = (smlawb(smlawb(smulwb(px, rigWZ[0]), py, rigWZ[1]), pz, rigWZ[2]) << 1) + rigWZ[3];
                    applyFloorClampCam(camZcol, fz, wz, tc);
                }
                if (fastMode == 2) {
                    tv->L[2] = rLq[2];
                } else {
                    tv->L[0] = rLq[0]; tv->L[1] = rLq[1]; tv->L[2] = rLq[2];
                    if (needSpec) {
                        s32 VV[3] = { rE[0] - px, rE[1] - py, rE[2] - pz }; normalize16(VV);
                        s32 Hh[3] = { VV[0] + rL[0], VV[1] + rL[1], VV[2] + rL[2] }; normalize16(Hh);
                        g_tvH[vi][0] = (s16)(Hh[0] >> 2); g_tvH[vi][1] = (s16)(Hh[1] >> 2); g_tvH[vi][2] = (s16)(Hh[2] >> 2);
                    }
                }
                tv->iz = 0; tv->oc = outcodeCam(C, tc);
            }
        } else {
            if (!skSlot) skSlot = getSkinSlot(m, P, place);
            int preOk = skSlot->preValid && (skSlot->preMode <= fastMode) && (!needSpec || skSlot->preNeedSpec);
            if (preOk) {
                for (int k = 0; k < 12; ++k) if (skSlot->preCam[k] != camM[k]) { preOk = 0; break; }
                if (preOk && (skSlot->preWL[0] != WL[0] || skSlot->preWL[1] != WL[1] || skSlot->preWL[2] != WL[2])) preOk = 0;
            }
            if (!preOk) {
                int j0 = (fastMode == 2) ? 2 : 0;
                for (int i = 0; i < nb; ++i) {
                    if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue;
                    const s32* sm = skSlot->SW[i];
                    M34 cbm; BL4_MatMul(camM, sm, cbm); packM34Q15(cbm, &skSlot->CBMQ[i]);
                    s32 ex = 0, ey = 0, ez = 0;
                    if (needSpec) { ex = cam->eye[0] - sm[3]; ey = cam->eye[1] - sm[7]; ez = cam->eye[2] - sm[11]; }
                    for (int j = j0; j < 3; ++j) {
                        skSlot->LB[i][j] = (s16)((((s64)sm[0*4+j]*WL[0] + (s64)sm[1*4+j]*WL[1] + (s64)sm[2*4+j]*WL[2]) >> 18));
                        if (needSpec) skSlot->EB[i][j] = (s32)(((s64)sm[0*4+j]*ex + (s64)sm[1*4+j]*ey + (s64)sm[2*4+j]*ez) >> 16);
                    }
                }
                for (int k = 0; k < 12; ++k) skSlot->preCam[k] = camM[k];
                skSlot->preWL[0] = WL[0]; skSlot->preWL[1] = WL[1]; skSlot->preWL[2] = WL[2];
                skSlot->preMode = fastMode; skSlot->preNeedSpec = needSpec; skSlot->preHasHB = 0; skSlot->preValid = 1;
            }
            const M34Q15* CBMQ = skSlot->CBMQ;
            const s32 (*WZ)[4] = skSlot->WZ;
            const s16 (*LB)[3] = skSlot->LB;
            const s32 (*EB)[3] = skSlot->EB;
            for (int vi = 0; vi < nv; ++vi) {
                const u8* vp = part->vtx + vi * 20; TV* tv = &g_tv[vi]; s32* tc = g_tvCam[vi];
                s32 px = (s32)(*(const s16*)(vp)) << 10, py = (s32)(*(const s16*)(vp+2)) << 10, pz = (s32)(*(const s16*)(vp+4)) << 10;
                tv->u = (s32)(*(const s16*)(vp+6)) << 4; tv->v = (s32)(*(const s16*)(vp+8)) << 4;      /* 1/4096 -> 16.16 */
                if (vp[14] == 255) {                               /* fast path 1: 1-bone vertex (9x 1-cycle SMULWB/SMLAWB!) */
                    int b0 = vp[10];
                    xformChar32(&CBMQ[b0], px, py, pz, tc);
                    if (fclamp) {
                        const s32* wzr = WZ[b0];
                        s32 wz = (smlawb(smlawb(smulwb(px, wzr[0]), py, wzr[1]), pz, wzr[2]) << 1) + wzr[3];
                        applyFloorClampCam(camZcol, fz, wz, tc);
                    }
                    if (fastMode == 2) {
                        tv->L[2] = LB[b0][2];
                    } else {
                        tv->L[0] = LB[b0][0]; tv->L[1] = LB[b0][1]; tv->L[2] = LB[b0][2];
                        if (needSpec) {
                            s32 VV[3] = { EB[b0][0] - px, EB[b0][1] - py, EB[b0][2] - pz }; normalize16(VV);
                            s32 Hh[3] = { VV[0] + ((s32)tv->L[0] << 2), VV[1] + ((s32)tv->L[1] << 2), VV[2] + ((s32)tv->L[2] << 2) }; normalize16(Hh);
                            g_tvH[vi][0] = (s16)(Hh[0] >> 2); g_tvH[vi][1] = (s16)(Hh[1] >> 2); g_tvH[vi][2] = (s16)(Hh[2] >> 2);
                        }
                    }
                } else if (vp[16] == 0 && vp[17] == 0) {           /* fast path 2: 2-bone vertex (~45% of all fighter verts!) */
                    int b0 = vp[10], b1 = vp[11], w0 = vp[14], w1 = vp[15];
                    s32 p0[3], p1[3];
                    xformChar32(&CBMQ[b0], px, py, pz, p0);
                    xformChar32(&CBMQ[b1], px, py, pz, p1);
                    for (int r = 0; r < 3; ++r) {
                        s32 acc = (p0[r] >> 4) * w0 + (p1[r] >> 4) * w1;
                        tc[r] = ((acc + (acc >> 8)) >> 4);
                    }
                    if (fclamp) {
                        const s32* r0 = WZ[b0]; const s32* r1 = WZ[b1];
                        s32 z0 = (smlawb(smlawb(smulwb(px, r0[0]), py, r0[1]), pz, r0[2]) << 1) + r0[3];
                        s32 z1 = (smlawb(smlawb(smulwb(px, r1[0]), py, r1[1]), pz, r1[2]) << 1) + r1[3];
                        s32 za = (z0 >> 4) * w0 + (z1 >> 4) * w1;
                        applyFloorClampCam(camZcol, fz, (za + (za >> 8)) >> 4, tc);
                    }
                    if (fastMode == 2) {
                        s32 la = (s32)LB[b0][2] * w0 + (s32)LB[b1][2] * w1;
                        tv->L[2] = (s16)((la + (la >> 8)) >> 8);
                    } else {
                        for (int r = 0; r < 3; ++r) {
                            s32 la = (s32)LB[b0][r] * w0 + (s32)LB[b1][r] * w1;
                            tv->L[r] = (s16)((la + (la >> 8)) >> 8);
                        }
                        if (needSpec) {
                            s32 VV[3];
                            for (int r = 0; r < 3; ++r) {
                                s32 ea = (EB[b0][r] >> 4) * w0 + (EB[b1][r] >> 4) * w1;
                                VV[r] = ((ea + (ea >> 8)) >> 4) - (r == 0 ? px : (r == 1 ? py : pz));
                            }
                            normalize16(VV);
                            s32 Hh[3] = { VV[0] + ((s32)tv->L[0] << 2), VV[1] + ((s32)tv->L[1] << 2), VV[2] + ((s32)tv->L[2] << 2) }; normalize16(Hh);
                            g_tvH[vi][0] = (s16)(Hh[0] >> 2); g_tvH[vi][1] = (s16)(Hh[1] >> 2); g_tvH[vi][2] = (s16)(Hh[2] >> 2);
                        }
                    }
                } else {                                           /* 3..4-bone vertex */
                    s32 cAcc[3] = {0,0,0}, lAcc[3] = {0,0,0}, eAcc[3] = {0,0,0}, zAcc = 0;
                    for (int j = 0; j < 4; ++j) {
                        int w = vp[14+j]; if (!w) continue;
                        int b = vp[10+j];
                        s32 pj[3]; xformChar32(&CBMQ[b], px, py, pz, pj);
                        cAcc[0] += (pj[0] >> 4) * w; cAcc[1] += (pj[1] >> 4) * w; cAcc[2] += (pj[2] >> 4) * w;
                        if (fclamp) {
                            const s32* rj = WZ[b];
                            s32 zj = (smlawb(smlawb(smulwb(px, rj[0]), py, rj[1]), pz, rj[2]) << 1) + rj[3];
                            zAcc += (zj >> 4) * w;
                        }
                        if (fastMode == 2) {
                            lAcc[2] += (s32)LB[b][2] * w;
                        } else {
                            lAcc[0] += (s32)LB[b][0] * w; lAcc[1] += (s32)LB[b][1] * w; lAcc[2] += (s32)LB[b][2] * w;
                            if (needSpec) { eAcc[0] += (EB[b][0] >> 4) * w; eAcc[1] += (EB[b][1] >> 4) * w; eAcc[2] += (EB[b][2] >> 4) * w; }
                        }
                    }
                    for (int r = 0; r < 3; ++r) tc[r] = (cAcc[r] + (cAcc[r] >> 8)) >> 4;
                    if (fclamp) applyFloorClampCam(camZcol, fz, (zAcc + (zAcc >> 8)) >> 4, tc);
                    if (fastMode == 2) {
                        tv->L[2] = (s16)((lAcc[2] + (lAcc[2] >> 8)) >> 8);
                    } else {
                        for (int r = 0; r < 3; ++r) tv->L[r] = (s16)((lAcc[r] + (lAcc[r] >> 8)) >> 8);
                        if (needSpec) {
                            s32 VV[3] = { ((eAcc[0] + (eAcc[0] >> 8)) >> 4) - px, ((eAcc[1] + (eAcc[1] >> 8)) >> 4) - py, ((eAcc[2] + (eAcc[2] >> 8)) >> 4) - pz };
                            normalize16(VV);
                            s32 Hh[3] = { VV[0] + ((s32)tv->L[0] << 2), VV[1] + ((s32)tv->L[1] << 2), VV[2] + ((s32)tv->L[2] << 2) }; normalize16(Hh);
                            g_tvH[vi][0] = (s16)(Hh[0] >> 2); g_tvH[vi][1] = (s16)(Hh[1] >> 2); g_tvH[vi][2] = (s16)(Hh[2] >> 2);
                        }
                    }
                }
                tv->iz = 0; tv->oc = outcodeCam(C, tc);
            }
        }
        for (int ti = 0; ti < part->nt; ++ti) {
            int i0 = part->idx[ti*3], i1 = part->idx[ti*3+1], i2 = part->idx[ti*3+2];
            submitChar(C, i0, i1, i2, needSpec, T, blend, &S);
        }
    }
}
void BL4_DrawModel(BL4Ctx* C, const BL4Model* m, const BL4Pose* P, const s32* place) {
    drawModelPasses(C, m, P, place, 0, 2);
}
void BL4_DrawModelPass(BL4Ctx* C, const BL4Model* m, const BL4Pose* P, const s32* place, int pass) {
    drawModelPasses(C, m, P, place, pass ? 1 : 0, pass ? 2 : 1);
}


/* ============================================================ planar shadow (100% bit-exact, dirty-row clear + 32-bit word skip!) */
static u32 g_shMask[(640 * 480 + 31) / 32];
static int g_shY0 = 0, g_shY1 = 479, g_shLastW = 0;
void BL4_ShadowBegin(BL4Ctx* C) {
    const int cw = C->w, ch = C->h;
    if ((cw & 31) == 0 && cw == g_shLastW) {
        if (g_shY0 <= g_shY1) {
            int y0 = g_shY0 < 0 ? 0 : g_shY0;
            int y1 = g_shY1 >= ch ? (ch - 1) : g_shY1;
            const int wpr = cw >> 5;
            u32* p = g_shMask + y0 * wpr;
            int cnt = (y1 - y0 + 1) * wpr;
            for (int i = 0; i < cnt; ++i) p[i] = 0u;
        }
    } else {
        int n = (cw * ch + 31) / 32;
        if (n > (int)(sizeof(g_shMask) / 4)) n = (int)(sizeof(g_shMask) / 4);
        for (int i = 0; i < n; ++i) g_shMask[i] = 0u;
        g_shLastW = cw;
    }
    g_shY0 = ch; g_shY1 = -1;
}
static BL4_NOINLINE void shadowSpan16Aligned(u16* fbr16, const u16* zbr, u32* mrow, int xi0, int xi1, int zq) {
    const int wi0 = xi0 >> 5, wi1 = (xi1 - 1) >> 5;
    for (int wi = wi0; wi <= wi1; ++wi) {
        int b0 = (wi == wi0) ? (xi0 & 31) : 0;
        int b1 = (wi == wi1) ? ((xi1 - 1) & 31) : 31;
        u32 sm = ((b1 == 31) ? 0xFFFFFFFFu : ((2u << b1) - 1u)) & ~((1u << b0) - 1u);
        u32 todo = sm & ~mrow[wi];
        if (!todo) continue;
        u32 done = 0u;
        const int xBase = wi << 5;
        while (todo) {
            u32 lsb = todo & (0u - todo);
            todo ^= lsb;
            int px = xBase + (31 - clz32(lsb));
            if (zq >= zbr[px]) {
                done |= lsb;
                fbr16[px] = (u16)((fbr16[px] >> 1) & 0x7BEFu);
            }
        }
        if (done) mrow[wi] |= done;
    }
}
struct ShTri { const ShVtx *a, *b, *c; s32 ys, ye; int zq; };
static BL4_NOINLINE void shadowTriSlow(BL4Ctx* C, const ShTri* st) {
    const ShVtx *a = st->a, *b = st->b, *c = st->c;
    const s32 ys = st->ys, ye = st->ye;
    const int zq = st->zq, cw = C->w, aligned32 = ((cw & 31) == 0), wpr = cw >> 5, use16 = (C->fb16 != 0);
    const s32 asx = (s32)a->sx4 << 12, bsx = (s32)b->sx4 << 12;
    const s32 ymid = ((s32)b->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c->sx4 - (s32)a->sx4, (s32)c->sy4 - (s32)a->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b->sx4 - (s32)a->sx4, (s32)b->sy4 - (s32)a->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c->sx4 - (s32)b->sx4, (s32)c->sy4 - (s32)b->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a->sy4;
    s32 xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    s32 xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                         : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b->sy4) * slBC) >> 4));
    int inBot = (ys >= ymid);
    for (int y = ys; y < ye; ++y) {
        if (!inBot && y >= ymid) {
            xb = bsx + (s32)(((s64)((y << 4) + 8 - (s32)b->sy4) * slBC) >> 4);
            inBot = 1;
        }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += inBot ? slBC : slAB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 >= xi1) continue;
        const u16* zbr = C->zb + y * cw;
        const int rb = y * cw;
        if (use16) {
            u16* fbr16 = C->fb16 + rb;
            for (int x = xi0; x < xi1; ++x) {
                const int bi = rb + x; u32* mw = &g_shMask[bi >> 5]; const u32 mb = 1u << (bi & 31);
                if (!(*mw & mb) && zq >= zbr[x]) { *mw |= mb; fbr16[x] = (u16)((fbr16[x] >> 1) & 0x7BEFu); }
            }
        } else {
            u32* fbr = C->fb + rb;
            for (int x = xi0; x < xi1; ++x) {
                const int bi = aligned32 ? ((y * wpr << 5) + x) : (rb + x);
                u32* mw = &g_shMask[bi >> 5]; const u32 mb = 1u << (bi & 31);
                if (!(*mw & mb) && zq >= zbr[x]) { *mw |= mb; fbr[x] = (fbr[x] >> 1) & 0x007F7F7F; }
            }
        }
    }
}
struct ShadowTriCtx {
    s32 ys, ye, ymid, cw, zq;     /* +0, +4, +8, +12, +16 */
    s32 xa, xb, xbBot;            /* +20, +24, +28 */
    s32 slAC, slB, slBC;          /* +32, +36, +40 */
};

#if BL4_ARMV6
/* 0-spill ARMv6 ASM whole-triangle planar shadow rasterizer (v0.40.0):
 * Eliminates 83 stack spills/tri in shadowTri() with 32-bit CLZ word-mask loop & hidden load-use slots! */
static BL4_NOIPA void shadowTri16_ARM(u16* fb16, const u16* zb, u32* shMask, ShadowTriCtx* s) {
    register u32 r0_v __asm__("r0") = (u32)fb16;
    register u32 r1_v __asm__("r1") = (u32)zb;
    register u32 r2_v __asm__("r2") = (u32)shMask;
    register u32 r3_v __asm__("r3") = (u32)s;
    __asm__ __volatile__(
        "sub    sp,  sp,  #16\n\t"
        "str    r3,  [sp, #12]\n\t"
        "ldmia  r3,  {r7, r8, r9, r10, r11}\n\t"
        "cmp    r7,  r8\n\t"
        "bge    9f\n\t"
        "mov    r5,  r11\n\t"
        "mov    r6,  #0x7B00\n\t"
        "orr    r6,  r6,  #0x00EF\n\t"
        "mul    lr,  r7,  r10\n\t"
        "add    r0,  r0,  lr, lsl #1\n\t"
        "add    r1,  r1,  lr, lsl #1\n\t"
        "lsr    lr,  lr,  #5\n\t"
        "add    r2,  r2,  lr, lsl #2\n\t"
        "stmia  sp,  {r0, r1, r2}\n\t"
        "1:\n\t"
        "add    lr,  r3,  #20\n\t"
        "ldmia  lr,  {r0, r1, r4, r8, r11}\n\t"
        "cmp    r7,  r9\n\t"
        "moveq  r1,  r4\n\t"
        "ldreq  r11, [r3, #40]\n\t"
        "streq  r11, [r3, #36]\n\t"
        "cmp    r0,  r1\n\t"
        "movle  r4,  r0\n\t"
        "movle  r12, r1\n\t"
        "movgt  r4,  r1\n\t"
        "movgt  r12, r0\n\t"
        "add    r0,  r0,  r8\n\t"
        "add    r1,  r1,  r11\n\t"
        "stmia  lr,  {r0, r1}\n\t"
        "movs   r4,  r4,  asr #16\n\t"
        "movlt  r4,  #0\n\t"
        "mov    r12, r12, asr #16\n\t"
        "cmp    r12, r10\n\t"
        "movgt  r12, r10\n\t"
        "cmp    r4,  r12\n\t"
        "bge    7f\n\t"
        "sub    r10, r12, #1\n\t"
        "lsr    r3,  r4,  #5\n\t"
        "lsr    r11, r10, #5\n\t"
        "ldmia  sp,  {r0, r1, r2}\n\t"
        "add    r2,  r2,  r3, lsl #2\n\t"
        "and    r4,  r4,  #31\n\t"
        "and    r10, r10, #31\n\t"
        "rsb    r10, r10, #31\n\t"
        "mov    r7,  #-1\n\t"
        "lsl    r7,  r7,  r4\n\t"
        "2:\n\t"
        "ldr    r12, [r2]\n\t"
        "cmp    r3,  r11\n\t"
        "mvneq  r9,  #0\n\t"
        "andeq  r7,  r7,  r9,  lsr r10\n\t"
        "bics   r7,  r7,  r12\n\t"
        "beq    4f\n\t"
        "mov    r8,  #0\n\t"
        "lsl    r4,  r3,  #5\n\t"
        "add    r4,  r4,  #31\n\t"
        "3:\n\t"
        "rsb    r9,  r7,  #0\n\t"
        "and    r9,  r7,  r9\n\t"
        "clz    r12, r9\n\t"
        "sub    r12, r4,  r12\n\t"
        "lsl    r12, r12, #1\n\t"
        "ldrh   lr,  [r1, r12]\n\t"
        "eor    r7,  r7,  r9\n\t"
        "cmp    r5,  lr\n\t"
        "blt    31f\n\t"
        "ldrh   lr,  [r0, r12]\n\t"
        "orr    r8,  r8,  r9\n\t"
        "lsr    lr,  lr,  #1\n\t"
        "and    lr,  lr,  r6\n\t"
        "strh   lr,  [r0, r12]\n\t"
        "31:\n\t"
        "cmp    r7,  #0\n\t"
        "bne    3b\n\t"
        "cmp    r8,  #0\n\t"
        "ldrne  r12, [r2]\n\t"
        "orrne  r12, r12, r8\n\t"
        "strne  r12, [r2]\n\t"
        "4:\n\t"
        "add    r3,  r3,  #1\n\t"
        "add    r2,  r2,  #4\n\t"
        "cmp    r3,  r11\n\t"
        "movle  r7,  #-1\n\t"
        "ble    2b\n\t"
        "7:\n\t"
        "ldr    r3,  [sp, #12]\n\t"
        "ldmia  r3,  {r7, r8, r9, r10}\n\t"
        "add    r7,  r7,  #1\n\t"
        "cmp    r7,  r8\n\t"
        "bge    9f\n\t"
        "str    r7,  [r3]\n\t"
        "ldmia  sp,  {r0, r1, r2}\n\t"
        "add    r0,  r0,  r10, lsl #1\n\t"
        "add    r1,  r1,  r10, lsl #1\n\t"
        "lsr    lr,  r10, #5\n\t"
        "add    r2,  r2,  lr,  lsl #2\n\t"
        "stmia  sp,  {r0, r1, r2}\n\t"
        "b      1b\n\t"
        "9:\n\t"
        "add    sp,  sp,  #16\n\t"
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v), "+r"(r3_v)
        :
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#endif

static BL4_NOINLINE void shadowTri(BL4Ctx* C, const ShTri* st) {
    const s32 ys = st->ys, ye = st->ye;
    if (ys < g_shY0) g_shY0 = ys;
    if (ye - 1 > g_shY1) g_shY1 = ye - 1;
    const int cw = C->w;
    if (!C->fb16 || (cw & 31)) { shadowTriSlow(C, st); return; }
    const ShVtx *a = st->a, *b = st->b, *c = st->c;
    const int zq = st->zq;
    const s32 asx = ((s32)a->sx4 << 12) + 0x7FFF, bsx = ((s32)b->sx4 << 12) + 0x7FFF;
    const s32 ymid = ((s32)b->sy4 + 7) >> 4;
    const s32 slAC = edgeSlope4((s32)c->sx4 - (s32)a->sx4, (s32)c->sy4 - (s32)a->sy4);
    const s32 slAB = (ys < ymid) ? edgeSlope4((s32)b->sx4 - (s32)a->sx4, (s32)b->sy4 - (s32)a->sy4) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((s32)c->sx4 - (s32)b->sx4, (s32)c->sy4 - (s32)b->sy4) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (s32)a->sy4;
    s32 xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    const s32 xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (s32)b->sy4) * slBC) >> 4)) : 0;
    s32 xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                         : (bsx + (s32)(((s64)((ys << 4) + 8 - (s32)b->sy4) * slBC) >> 4));
    s32 slB = (ys < ymid) ? slAB : slBC;
#if BL4_ARMV6
    ShadowTriCtx sc = { ys, ye, ymid, cw, zq, xa, xb, xbBot, slAC, slB, slBC };
    shadowTri16_ARM(C->fb16, C->zb, g_shMask, &sc);
#else
    const int wpr = cw >> 5;
    u16* fbr16 = C->fb16 + ys * cw;
    const u16* zbr = C->zb + ys * cw;
    u32* mrow = g_shMask + ys * wpr;
    for (int y = ys; y < ye; ++y, fbr16 += cw, zbr += cw, mrow += wpr) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
        if (xi0 < xi1) shadowSpan16Aligned(fbr16, zbr, mrow, xi0, xi1, zq);
    }
#endif
}
/* Split low-spill shadow vertex projection & triangle submission helpers (cuts 160 stack spills out of BL4_DrawShadow!) */
static BL4_NOINLINE void skinShadowVtx(const BL4Cam* cam, const BL4Part* part, int nv, int rigid,
                                       const M34Q15* rigQ, const M34Q15* MshQ, ShVtx* svBuf) {
    const u8* vp = part->vtx;
    const int fastFoc = (cam->foc <= 1024);
    const s32 cx4 = (cam->cx + 0x800) >> 12, cy4 = (cam->cy + 0x800) >> 12, foc4 = cam->foc << 4;
    for (int vi = 0; vi < nv; ++vi, vp += 20) {
        ShVtx* sv = &svBuf[vi];
        const s32 pxpy = *(const s32*)(vp);
        const s32 pz16 = *(const s16*)(vp + 4);
        const M34Q15* sm = rigid ? rigQ : &MshQ[vp[10]];
        const s32 p3 = sm->rp[3], p4 = sm->rp[4];
        const s32 cz = (smlabb(smlatt(smulbb(pxpy, p3), pxpy, p3), pz16, p4) >> 4) + sm->t[2];
        if (cz < NEAR16) { sv->ok = 0; continue; }
        const s32 p0 = sm->rp[0], p1 = sm->rp[1], p2 = sm->rp[2];
        const s32 cx = (smlabb(smlatt(smulbb(pxpy, p0), pxpy, p0), pz16, p1) >> 4) + sm->t[0];
        const s32 cy = (smlabt(smlatb(smulbt(pxpy, p1), pxpy, p2), pz16, p2) >> 4) + sm->t[1];
        const int lz = clz32((u32)cz);
        const s32 iz = (s32)(rcp61f((u32)cz << lz) >> (15 - lz));
        s32 sx4, sy4;
        if (fastFoc && (u32)(cx + (1 << 28)) < (1u << 29) && (u32)(cy + (1 << 28)) < (1u << 29)) {
            sx4 = cx4 + smulwb(smmul(cx << 2, iz), foc4);
            sy4 = cy4 - smulwb(smmul(cy << 2, iz), foc4);
        } else {
            s32 psx = cam->cx + (s32)((((s64)cx*iz) >> 30) * cam->foc);
            s32 psy = cam->cy - (s32)((((s64)cy*iz) >> 30) * cam->foc);
            sx4 = (psx + 0x800) >> 12; sy4 = (psy + 0x800) >> 12;
        }
        if (sx4 < -15999) sx4 = -15999; else if (sx4 > 15999) sx4 = 15999;
        if (sy4 < -15999) sy4 = -15999; else if (sy4 > 15999) sy4 = 15999;
        sv->sx4 = (s16)sx4; sv->sy4 = (s16)sy4; sv->zq = (u16)(iz >> 10); sv->ok = 1;
    }
}
static BL4_NOINLINE void submitShadowTris(BL4Ctx* C, const BL4Part* part, const ShVtx* svBuf,
                                          int cw, int ch, int aligned32, int wpr) {
    const int nt = part->nt;
    const u16* idx = part->idx;
    for (int ti = 0; ti < nt; ++ti) {
        const ShVtx *A = &svBuf[idx[ti*3]], *B = &svBuf[idx[ti*3+1]], *D = &svBuf[idx[ti*3+2]];
        if (!(A->ok & B->ok & D->ok)) continue;
        /* skinShadowVtx clamps sx4/sy4 to [-15999..15999] -> ssub16 cannot overflow -> unconditional 2-cycle SIMD backface! */
        const s32 xy0 = *(const s32*)&A->sx4;
        const s32 xy1 = *(const s32*)&B->sx4;
        const s32 xy2 = *(const s32*)&D->sx4;
        const s32 e = smusdx(ssub16(xy1, xy0), ssub16(xy2, xy0));
        if (e <= 16) continue;
        const ShVtx *a = A, *b = B, *c = D, *t;
        if (b->sy4 < a->sy4) { t = a; a = b; b = t; }
        if (c->sy4 < b->sy4) { t = b; b = c; c = t; }
        if (b->sy4 < a->sy4) { t = a; a = b; b = t; }
        s32 ys = ((s32)a->sy4 + 7) >> 4, ye = ((s32)c->sy4 + 7) >> 4;
        if (ys < 0) ys = 0; if (ye > ch) ye = ch;
        if (ys >= ye) continue;
        s32 minx4 = a->sx4 < b->sx4 ? a->sx4 : b->sx4; if (c->sx4 < minx4) minx4 = c->sx4;
        s32 maxx4 = a->sx4 > b->sx4 ? a->sx4 : b->sx4; if (c->sx4 > maxx4) maxx4 = c->sx4;
        if (maxx4 < 0 || minx4 >= (cw << 4)) continue;
        int X0 = (minx4 + 7) >> 4, X1 = ((maxx4 + 7) >> 4) - 1;
        if (X0 < 0) X0 = 0; if (X1 >= cw) X1 = cw - 1;
        if (X0 > X1) continue;
        /* 100% bit-exact early g_shMask bbox word reject BEFORE shadowTri / edgeSlope4 (kills 60-75% interior overlap!) */
        if (aligned32 && ys >= g_shY0 && (ye - 1) <= g_shY1) {
            int wi0 = X0 >> 5, wi1 = X1 >> 5;
            if (wi0 == wi1) {
                u32 bm = (0xFFFFFFFFu >> (31 - (X1 & 31))) & (0xFFFFFFFFu << (X0 & 31));
                u32 cov = bm;
                const u32* mp = g_shMask + ys * wpr + wi0;
                for (int y = ys; y < ye; ++y, mp += wpr) { cov &= *mp; if (cov != bm) break; }
                if (cov == bm) continue;
            } else if (wi0 + 1 == wi1) {
                u32 bm0 = 0xFFFFFFFFu << (X0 & 31);
                u32 bm1 = 0xFFFFFFFFu >> (31 - (X1 & 31));
                u32 c0 = bm0, c1 = bm1;
                const u32* mp = g_shMask + ys * wpr + wi0;
                for (int y = ys; y < ye; ++y, mp += wpr) { c0 &= mp[0]; c1 &= mp[1]; if (c0 != bm0 || c1 != bm1) break; }
                if (c0 == bm0 && c1 == bm1) continue;
            }
        }
        int z = A->zq > B->zq ? A->zq : B->zq; if (D->zq > z) z = D->zq;
        /* Inline 1-column / 1-scanline micro shadow fast path (v0.42.0: fixes ye-ys==1 fallthrough -> kills ~45% of shadowTri calls!) */
        if (aligned32 && C->fb16 && (ye - ys == 1 || X0 == X1)) {
            if (ys < g_shY0) g_shY0 = ys;
            if (ye - 1 > g_shY1) g_shY1 = ye - 1;
            if (X0 == X1) {
                const int wi = X0 >> 5;
                const u32 mb = 1u << (X0 & 31);
                for (int y = ys; y < ye; ++y) {
                    u32* mw = g_shMask + y * wpr + wi;
                    if (!(*mw & mb) && z >= C->zb[y * cw + X0]) {
                        *mw |= mb;
                        u16* fp = &C->fb16[y * cw + X0];
                        *fp = (u16)((*fp >> 1) & 0x7BEFu);
                    }
                }
                continue;
            }
            /* 100% bit-exact 1-scanline horizontal shadow span (only 2 edgeSlope4s, 0 ShadowTriCtx, 0 BL shadowTri!) */
            const s32 ymid = ((s32)b->sy4 + 7) >> 4;
            const s32 yc4 = (ys << 4) + 8;
            const s32 slAC = edgeSlope4((s32)c->sx4 - (s32)a->sx4, (s32)c->sy4 - (s32)a->sy4);
            const s32 xa = ((s32)a->sx4 << 12) + (s32)(((s64)(yc4 - (s32)a->sy4) * slAC) >> 4);
            s32 xb;
            if (ys < ymid) {
                const s32 slAB = edgeSlope4((s32)b->sx4 - (s32)a->sx4, (s32)b->sy4 - (s32)a->sy4);
                xb = ((s32)a->sx4 << 12) + (s32)(((s64)(yc4 - (s32)a->sy4) * slAB) >> 4);
            } else {
                const s32 slBC = edgeSlope4((s32)c->sx4 - (s32)b->sx4, (s32)c->sy4 - (s32)b->sy4);
                xb = ((s32)b->sx4 << 12) + (s32)(((s64)(yc4 - (s32)b->sy4) * slBC) >> 4);
            }
            const s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
            int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
            if (xi0 < 0) xi0 = 0; if (xi1 > cw) xi1 = cw;
            if (xi0 < xi1) shadowSpan16Aligned(C->fb16 + ys * cw, C->zb + ys * cw, g_shMask + ys * wpr, xi0, xi1, z);
            continue;
        }
        ShTri st = { a, b, c, ys, ye, z };
        shadowTri(C, &st);
    }
}
/* Verified against CBLRSWithoutOccluders::Render (libdefault.so 0x227cf0..0x227f1c) + shaders/programs/character/shadow.program:
 *   8-byte ShVtx (24 KB fits 100% in E72 32KB L1D!), 1-pass projection, early g_shMask bbox word reject BEFORE ratio16 (100% bit-exact!). */
void BL4_DrawShadow(BL4Ctx* C, const BL4Model* m, const BL4Pose* P, const s32* place, s32 floorZ) {
    const BL4Cam* cam = &C->cam; M34 camM;
    for (int r = 0; r < 3; ++r) { for (int c = 0; c < 3; ++c) camM[r*4+c] = cam->rot[r*3+c];
        camM[r*4+3] = -(s32)(((s64)cam->rot[r*3]*cam->eye[0] + (s64)cam->rot[r*3+1]*cam->eye[1] + (s64)cam->rot[r*3+2]*cam->eye[2]) >> 16); }
    s32 L[3] = { -C->light.dir[0], -C->light.dir[1], -C->light.dir[2] }; normalize16(L);
    if (L[2] >= -39322) L[2] = -39322;
    const s32 sx = ratio16(L[0], L[2]);
    const s32 sy = ratio16(L[1], L[2]);
    const s32 sz = floorZ + 13107; /* +0.20 cm above floor (~18 Z-units: zero floor Z-fight, stays cleanly UNDER +0.55 cm laying fighters!) */
    M34 Psh = { 65536, 0, sx, -mulf(sx, floorZ),  0, 65536, sy, -mulf(sy, floorZ),  0, 0, 0, sz };
    M34 camSh; BL4_MatMul(camM, Psh, camSh);
    const M34* skinnedSW = getSkinSlot(m, P, place)->SW;
    static M34Q15 MshQ[BL4_MAXBONES];
    int nb = m->nBones;
    for (int i = 0; i < nb; ++i) {
        if (!(m->boneUsed[i >> 5] & (1u << (i & 31)))) continue; /* skip unused helper/facial bones! */
        M34 msh; BL4_MatMul(camSh, skinnedSW[i], msh);
        packM34Q14(msh, &MshQ[i]);
    }
    const int cw = C->w, ch = C->h, aligned32 = ((cw & 31) == 0), wpr = cw >> 5;
    ShVtx* svBuf = (ShVtx*)g_tv;
    for (int pi = 0; pi < m->nParts; ++pi) {
        const BL4Part* part = &m->part[pi];
        if (part->flags & 1) continue;
        M34Q15 rigQ;
        const int rigid = (part->flags & 2) ? 1 : 0;
        if (rigid) {
            M34 t, rw, rm; BL4_MatMul(P->W[part->rigidBone], part->rigid, t); BL4_MatMul(place, t, rw); BL4_MatMul(camSh, rw, rm);
            packM34Q14(rm, &rigQ);
        }
        int nv = part->nv; if (nv > 3000) nv = 3000;
        skinShadowVtx(cam, part, nv, rigid, &rigQ, MshQ, svBuf);
        submitShadowTris(C, part, svBuf, cw, ch, aligned32, wpr);
    }
}

/* Forward declarations for zero-division quaternion helpers */
static void qnorm4(s32* q);
static void q2m16(const s32* q, const s32* t, s32* m);

/* ============================================================ scene (unlit textured) */
/* Static zero-malloc pools for load-time spatial chunking + frame256==0 skinned scenery cache (generation-guarded!) */
#define BL4_SCIDX_CAP 32768
static u16 g_scIdx[BL4_SCIDX_CAP];
static u32 g_scIdxUsed = 0;
static u32 g_scPoolGen = 1;
static u16 g_vStamp[3000];
static u16 g_vStampCur = 1;

#define BL4_SKZERO_CAP 3072
static s32 g_skZeroPos[BL4_SKZERO_CAP][3];
static u16 g_skZeroOff[BL4_MAXSOBJ];
static u8  g_skZeroFast[BL4_MAXSOBJ];
static s32 g_anM0[BL4_MAXSOBJ][12];
static s32 g_an0BMin[BL4_MAXSOBJ][3];
static s32 g_an0BMax[BL4_MAXSOBJ][3];
static s32 g_an0Bs[BL4_MAXSOBJ][4];
static u8  g_an0Valid[BL4_MAXSOBJ];
static u32 g_skZeroGen = 1;

static inline int wrapIdx(int f, int n) {
    if (f >= 0 && f < n) return f;
    if (f >= n && f < n + n) return f - n;
    f %= n;
    return f < 0 ? f + n : f;
}

void BL4_SceneBoneMat(const BL4SObj* o, s32 f256, int bone, s32* D) {
    static const s32 I[12] = { 65536,0,0,0, 0,65536,0,0, 0,0,65536,0 };
    if (!o->an || o->nAn <= 0) { for (int i = 0; i < 12; ++i) D[i] = I[i]; return; }
    int n = o->nAn; int f0 = wrapIdx((int)(f256 >> 8), n);
    int frac = f256 & 255;
    int nb = o->nBn;
    if (o->mat) {
        const s32* m0 = (const s32*)(o->an + (f0 * nb + bone) * 48);
        if (!frac) { for (int i = 0; i < 12; ++i) D[i] = m0[i]; return; }
        int f1 = f0 + 1; if (f1 >= n) f1 = 0;
        const s32* m1 = (const s32*)(o->an + (f1 * nb + bone) * 48);
        s32 w2 = frac << 8; for (int i = 0; i < 12; ++i) D[i] = (s32)(m0[i] + (((s64)m1[i] - m0[i]) * w2 >> 16));
        return;
    }
    const u8* r0 = o->an + (f0 * nb + bone) * 20;
    const s16* q0 = (const s16*)r0;
    const s32* t0 = (const s32*)(r0 + 8);
    if (!frac) {
        s32 q[4] = { (s32)q0[0] << 2, (s32)q0[1] << 2, (s32)q0[2] << 2, (s32)q0[3] << 2 };
        q2m16(q, t0, D);
        return;
    }
    int f1 = f0 + 1; if (f1 >= n) f1 = 0;
    const u8* r1 = o->an + (f1 * nb + bone) * 20;
    const s16* q1 = (const s16*)r1;
    const s32* t1 = (const s32*)(r1 + 8);
    s32 w = frac << 8;                                              /* weight of the next frame, 16.16 */
    s32 dot = (s32)q0[0]*q1[0] + (s32)q0[1]*q1[1] + (s32)q0[2]*q1[2] + (s32)q0[3]*q1[3]; int sg = dot < 0 ? -1 : 1;
    s32 q[4], t[3];
    for (int i = 0; i < 4; ++i) q[i] = (s32)(((s64)q0[i] * (65536 - w) + (s64)q1[i] * sg * w) >> 14); /* Q14 -> Q16 */
    for (int i = 0; i < 3; ++i) t[i] = (s32)(((s64)t0[i] * (65536 - w) + (s64)t1[i] * w) >> 16);
    qnorm4(q);
    q2m16(q, t, D);
}
void BL4_SceneObjMat(const BL4SObj* o, s32 f256, s32* D) { BL4_SceneBoneMat(o, f256, 0, D); }
void BL4_SceneSkinPos(const BL4SObj* o, const s32* K, int vi, s32* out) {
    const u8* s = o->sk + vi * 12; const s32* v = o->vtx + vi * 5;
    u32 w0 = (u32)s[4] | ((u32)s[5] << 8);
    if (w0 == 32768u && s[6] == 0 && s[7] == 0) {
        int b = s[0];
        if (b < o->nBn) {
            const s32* k = K + b * 12;
            out[0] = (s32)(((s64)k[0]*v[0] + (s64)k[1]*v[1] + (s64)k[2]*v[2]) >> 16) + k[3];
            out[1] = (s32)(((s64)k[4]*v[0] + (s64)k[5]*v[1] + (s64)k[6]*v[2]) >> 16) + k[7];
            out[2] = (s32)(((s64)k[8]*v[0] + (s64)k[9]*v[1] + (s64)k[10]*v[2]) >> 16) + k[11];
            return;
        }
    }
    s64 acc[3] = { 0, 0, 0 };
    for (int j = 0; j < 4; ++j) {
        u32 w = (u32)s[4 + 2*j] | ((u32)s[5 + 2*j] << 8); if (!w) continue; int b = s[j]; if (b >= o->nBn) continue; const s32* k = K + b * 12;
        for (int r = 0; r < 3; ++r) acc[r] += (s64)w * ((((s64)k[r*4]*v[0] + (s64)k[r*4+1]*v[1] + (s64)k[r*4+2]*v[2]) >> 16) + k[r*4+3]);
    }
    for (int r = 0; r < 3; ++r) out[r] = (s32)(acc[r] >> 15);
}
static inline void makeSphereFromBox(const s32 bmin[3], const s32 bmax[3], s32 bs[4]) {
    s32 cx = (s32)(((s64)bmin[0] + bmax[0]) >> 1), cy = (s32)(((s64)bmin[1] + bmax[1]) >> 1), cz = (s32)(((s64)bmin[2] + bmax[2]) >> 1);
    s64 hx = ((s64)bmax[0] - bmin[0]) >> 1, hy = ((s64)bmax[1] - bmin[1]) >> 1, hz = ((s64)bmax[2] - bmin[2]) >> 1;
    s64 mh = hx > hy ? hx : hy; if (hz > mh) mh = hz;
    int sh = (mh < (200 << 16)) ? 8 : ((mh < (3200 << 16)) ? 12 : 16);
    u32 sx = (u32)(hx >> sh), sy = (u32)(hy >> sh), sz = (u32)(hz >> sh);
    u64 d2 = (u64)sx * sx + (u64)sy * sy + (u64)sz * sz;
    if (d2 > 0xFFFFFFFFull) { sh += 2; sx >>= 2; sy >>= 2; sz >>= 2; d2 = (u64)sx * sx + (u64)sy * sy + (u64)sz * sz; }
    u64 rr = ((u64)(isqrt32((u32)d2) + 2u)) << sh;
    bs[0] = cx; bs[1] = cy; bs[2] = cz;
    bs[3] = (rr < 0x3F000000ull) ? ((s32)rr + 65536) : 0x3F000000;
}
u32 BL4_ScenePrefix512(const u8* hdr32, u32 fileSize) {
    if (!hdr32 || rd32(hdr32) != 0x31534C42u) return fileSize;
    if (rd32(hdr32 + 20) == 3u) {
        u32 p512 = rd32(hdr32 + 24);
        if (p512 >= 32u && p512 <= fileSize) return p512;
    }
    return fileSize;
}
BL4_NOINLINE BL4_OPT_COLD int BL4_LoadScene(BL4Scene* S, const u8* d, int len) {
    if (!g_rcpInit) rcpInit();
    if (len < 32 || rd32(d) != 0x31534C42u) return 1;
    u32 fmt = rd32(d+20);
    if (fmt != 2u && fmt != 3u) return 3;          /* word5 = 2 (legacy ARGB32) or 3 (BLS2 4x4 tiled RGB565 + ARGB32 alpha) */
    int no = (int)rd32(d+4), nt = (int)rd32(d+8); if (no > BL4_MAXSOBJ || nt > BL4_MAXSTEX) return 2;
    u32 offO = rd32(d+12), offT = rd32(d+16); S->nObjs = no; S->nTex = nt; S->hasSky = 0; S->frame256 = 0;
    S->nChunks = 0;
    g_scIdxUsed = 0; S->chunkPoolGen = ++g_scPoolGen;
    u32 skZeroUsed = 0; S->skZeroGen = ++g_skZeroGen;
    for (int i = 0; i < BL4_MAXSOBJ; ++i) { g_skZeroOff[i] = 0xFFFFu; g_skZeroFast[i] = 0; g_an0Valid[i] = 0; }
    for (int i = 0; i < no; ++i) { const u8* p = d + offO + i*32; BL4SObj* o = &S->obj[i];
        o->nv = (int)rd32(p); o->nt = (int)rd32(p+4); o->tex = (int)rd32(p+8); o->flags = (int)rd32(p+12); o->vtx = (const s32*)(d + rd32(p+16)); o->idx = (const u16*)(d + rd32(p+20));
        if (o->flags & 2) S->hasSky = 1;
        o->an = 0; o->nAn = 0; o->nBn = 0; o->sk = 0; o->du = 0; o->bs = 0; o->col = 0; o->mat = 0; o->hasSbs = 0;
        o->chunkStart = 0; o->chunkCount = 0; o->cullBack = 0; o->fastXform = 0;
        { u32 oa = rd32(p+24);   /* header: u32 nFrames, nBones, offSkin, flags (bit0 U-offset track, bit1 bounding sphere, bit2 colour track, bit3 affine matrices) */
          if (oa && !(oa & 3) && (u64)oa + 16 <= (u64)len) { u32 nf = rd32(d + oa), nb = rd32(d + oa + 4), os = rd32(d + oa + 8), fl = rd32(d + oa + 12);
            u32 hdr = (fl & 2) ? 32 : 16, rs = (fl & 8) ? 48 : 20;
            if (nf > 0 && nb > 0 && nb <= (u32)BL4_MAXSBONES && (u64)oa + hdr + (u64)nf * nb * rs <= (u64)len && !((fl & 8) && (os || nb != 1))) {
                u64 endF = (u64)hdr + (u64)nf * nb * rs, endS = endF; int ok = 1;
                if (os) { if ((os & 3) || os < endF || (u64)oa + os + (u64)o->nv * 12 > (u64)len) ok = 0; else endS = (u64)os + (u64)o->nv * 12; }
                u64 endU = endS;
                if (ok && (fl & 1)) { if ((endS & 3) || (u64)oa + endS + (u64)nf * 4 > (u64)len) ok = 0; else { o->du = (const s32*)(d + oa + endS); endU = endS + (u64)nf * 4; } }
                if (ok && (fl & 4)) { if ((endU & 3) || (u64)oa + endU + (u64)nf * 4 > (u64)len) ok = 0; else o->col = d + oa + endU; }
                if (ok) { o->an = d + oa + hdr; o->nAn = (int)nf; o->nBn = (int)nb; o->mat = (fl & 8) ? 1 : 0; if (os) o->sk = d + oa + os; o->bs = (fl & 2) ? (const s32*)(d + oa + 16) : 0; }
                else { o->du = 0; o->col = 0; } } } }
        s64 sx = 0, sy = 0, sz = 0;
        s32 x0 = 0x7FFFFFFF, x1 = -0x7FFFFFFF, y0 = 0x7FFFFFFF, y1 = -0x7FFFFFFF, z0 = 0x7FFFFFFF, z1 = -0x7FFFFFFF;
        s32 maxAbs = 0;
        for (int v = 0; v < o->nv; ++v) {
            s32 vx = o->vtx[v*5], vy = o->vtx[v*5+1], vz = o->vtx[v*5+2];
            sx += vx; sy += vy; sz += vz;
            if (vx < x0) x0 = vx; if (vx > x1) x1 = vx;
            if (vy < y0) y0 = vy; if (vy > y1) y1 = vy;
            if (vz < z0) z0 = vz; if (vz > z1) z1 = vz;
            s32 ax = vx < 0 ? -vx : vx, ay = vy < 0 ? -vy : vy, az = vz < 0 ? -vz : vz;
            if (ax > maxAbs) maxAbs = ax; if (ay > maxAbs) maxAbs = ay; if (az > maxAbs) maxAbs = az;
        }
        /* Safe for 1-cycle ARMv6 SMULWB/SMLAWB transform if pure rotation (!o->mat) & all coords < 9000 cm (2x safety margin!) */
        if (!o->mat && maxAbs < (9000 << 16)) o->fastXform = 1;
        /* Exact original Android libdefault.so parity (CStateManager::_SetPixelMode @ 0x32f1bc):
         * GL_CULL_FACE = GL_BACK is permanently enabled for all 3D scene meshes (opaque + alpha + skinned).
         * Keeps skybox (flags & 2) 2-sided as safety guard; eliminates 2x double-blended Harbour smoke & -17% Market tris! */
        if (!(o->flags & 2)) o->cullBack = 1;
        if (o->nv) {
            o->ctr[0] = sdiv64(sx, o->nv); o->ctr[1] = sdiv64(sy, o->nv); o->ctr[2] = sdiv64(sz, o->nv);
            o->bmin[0] = x0; o->bmin[1] = y0; o->bmin[2] = z0;
            o->bmax[0] = x1; o->bmax[1] = y1; o->bmax[2] = z1;
            if (!o->an && !o->bs && !(o->flags & 2)) {
                makeSphereFromBox(o->bmin, o->bmax, o->sbs);
                if (o->sbs[3] < 0x7E000000) o->hasSbs = 1;
            }
            /* Spatial 4x4 grid + giant-tri chunking for large/wide static meshes across all 10 arenas (cuts off-screen vertices & improves front-to-back sort!) */
            if (!o->an && !(o->flags & 2) && o->nt >= 20 && o->nv <= 3000 &&
                (u32)S->nChunks + 17 <= (u32)BL4_MAXCHUNKS && g_scIdxUsed + (u32)o->nt * 3 <= (u32)BL4_SCIDX_CAP) {
                s64 spanX = (s64)x1 - x0, spanY = (s64)y1 - y0;
                const s64 minSpan = (o->nt > 96) ? ((s64)120 << 16) : ((s64)350 << 16);
                if (spanX > minSpan || spanY > minSpan) {
                    s64 giantX = (spanX * 9) >> 4, giantY = (spanY * 9) >> 4; /* >56% of object span -> separate bucket 16 */
                    static u8 triBuck[4096];
                    int bCnt[17]; for (int b = 0; b < 17; ++b) bCnt[b] = 0;
                    int ntLim = o->nt <= 4096 ? o->nt : 4096;
                    for (int ti = 0; ti < ntLim; ++ti) {
                        int i0 = o->idx[ti*3], i1 = o->idx[ti*3+1], i2 = o->idx[ti*3+2];
                        s32 tx0 = o->vtx[i0*5], tx1 = tx0, ty0 = o->vtx[i0*5+1], ty1 = ty0;
                        s32 vx1 = o->vtx[i1*5], vy1 = o->vtx[i1*5+1], vx2 = o->vtx[i2*5], vy2 = o->vtx[i2*5+1];
                        if (vx1 < tx0) tx0 = vx1; if (vx1 > tx1) tx1 = vx1; if (vx2 < tx0) tx0 = vx2; if (vx2 > tx1) tx1 = vx2;
                        if (vy1 < ty0) ty0 = vy1; if (vy1 > ty1) ty1 = vy1; if (vy2 < ty0) ty0 = vy2; if (vy2 > ty1) ty1 = vy2;
                        int b;
                        if (((s64)tx1 - tx0) > giantX || ((s64)ty1 - ty0) > giantY) {
                            b = 16;
                        } else {
                            s64 cx = ((s64)tx0 + tx1) >> 1, cy = ((s64)ty0 + ty1) >> 1;
                            s32 sx32 = (s32)(spanX >> 12) + 1, sy32 = (s32)(spanY >> 12) + 1;
                            int bx = spanX > 0 ? (int)((((s32)((cx - x0) >> 12)) * 4) / sx32) : 0;
                            int by = spanY > 0 ? (int)((((s32)((cy - y0) >> 12)) * 4) / sy32) : 0;
                            if (bx < 0) bx = 0; if (bx > 3) bx = 3; if (by < 0) by = 0; if (by > 3) by = 3;
                            b = by * 4 + bx;
                        }
                        triBuck[ti] = (u8)b;
                        bCnt[b]++;
                    }
                    int nonEmpty = 0; for (int b = 0; b < 17; ++b) if (bCnt[b] > 0) nonEmpty++;
                    if (nonEmpty >= 2 && ntLim == o->nt) {
                        u32 bOff[17], bWr[17];
                        u32 baseOff = g_scIdxUsed;
                        for (int b = 0; b < 17; ++b) { bOff[b] = bWr[b] = baseOff; baseOff += (u32)bCnt[b] * 3; }
                        for (int ti = 0; ti < o->nt; ++ti) {
                            int b = triBuck[ti];
                            u32 wo = bWr[b];
                            g_scIdx[wo] = o->idx[ti*3]; g_scIdx[wo+1] = o->idx[ti*3+1]; g_scIdx[wo+2] = o->idx[ti*3+2];
                            bWr[b] = wo + 3;
                        }
                        g_scIdxUsed = baseOff;
                        o->chunkStart = (u16)S->nChunks;
                        for (int b = 0; b < 17; ++b) {
                            if (bCnt[b] <= 0) continue;
                            BL4SChunk* ch = &S->chunks[S->nChunks++];
                            ch->objIdx = (u16)i;
                            ch->nt = (u16)bCnt[b];
                            ch->idxOff = bOff[b];
                            s32 cx0 = 0x7FFFFFFF, cx1 = -0x7FFFFFFF, cy0 = 0x7FFFFFFF, cy1 = -0x7FFFFFFF, cz0 = 0x7FFFFFFF, cz1 = -0x7FFFFFFF;
                            s64 csx = 0, csy = 0, csz = 0;
                            int nidx = bCnt[b] * 3;
                            const u16* ci = g_scIdx + bOff[b];
                            for (int k = 0; k < nidx; ++k) {
                                int vi = ci[k];
                                s32 vx = o->vtx[vi*5], vy = o->vtx[vi*5+1], vz = o->vtx[vi*5+2];
                                csx += vx; csy += vy; csz += vz;
                                if (vx < cx0) cx0 = vx; if (vx > cx1) cx1 = vx;
                                if (vy < cy0) cy0 = vy; if (vy > cy1) cy1 = vy;
                                if (vz < cz0) cz0 = vz; if (vz > cz1) cz1 = vz;
                            }
                            ch->bmin[0] = cx0; ch->bmin[1] = cy0; ch->bmin[2] = cz0;
                            ch->bmax[0] = cx1; ch->bmax[1] = cy1; ch->bmax[2] = cz1;
                            ch->ctr[0] = sdiv64(csx, nidx); ch->ctr[1] = sdiv64(csy, nidx); ch->ctr[2] = sdiv64(csz, nidx);
                            makeSphereFromBox(ch->bmin, ch->bmax, ch->bs);
                        }
                        o->chunkCount = (u16)(S->nChunks - o->chunkStart);
                    }
                }
            }
            /* Pre-bake frame256==0 world positions + tight world AABB/sphere for skinned scenery
             * (enables 6-plane AABB frustum culling & tight front-to-back minCamZ sort on 1,781 Market / 1,412 Rooftops verts!) */
            if (o->an && o->sk && skZeroUsed + (u32)o->nv <= (u32)BL4_SKZERO_CAP) {
                s32 skK[BL4_MAXSBONES * 12];
                for (int b = 0; b < o->nBn; ++b) BL4_SceneBoneMat(o, 0, b, skK + b * 12);
                g_skZeroOff[i] = (u16)skZeroUsed;
                s32 zMaxAbs = 0;
                s32 sx0 = 0x7FFFFFFF, sx1 = -0x7FFFFFFF, sy0 = 0x7FFFFFFF, sy1 = -0x7FFFFFFF, sz0 = 0x7FFFFFFF, sz1 = -0x7FFFFFFF;
                for (int vi = 0; vi < o->nv; ++vi) {
                    s32* dst = g_skZeroPos[skZeroUsed + vi];
                    BL4_SceneSkinPos(o, skK, vi, dst);
                    if (dst[0] < sx0) sx0 = dst[0]; if (dst[0] > sx1) sx1 = dst[0];
                    if (dst[1] < sy0) sy0 = dst[1]; if (dst[1] > sy1) sy1 = dst[1];
                    if (dst[2] < sz0) sz0 = dst[2]; if (dst[2] > sz1) sz1 = dst[2];
                    s32 ax = dst[0] < 0 ? -dst[0] : dst[0], ay = dst[1] < 0 ? -dst[1] : dst[1], az = dst[2] < 0 ? -dst[2] : dst[2];
                    if (ax > zMaxAbs) zMaxAbs = ax; if (ay > zMaxAbs) zMaxAbs = ay; if (az > zMaxAbs) zMaxAbs = az;
                }
                g_skZeroFast[i] = (zMaxAbs < (9000 << 16)) ? 1 : 0;
                g_an0BMin[i][0] = sx0; g_an0BMin[i][1] = sy0; g_an0BMin[i][2] = sz0;
                g_an0BMax[i][0] = sx1; g_an0BMax[i][1] = sy1; g_an0BMax[i][2] = sz1;
                makeSphereFromBox(g_an0BMin[i], g_an0BMax[i], g_an0Bs[i]);
                if (g_an0Bs[i][3] < 0x7E000000) g_an0Valid[i] = 1;
                skZeroUsed += (u32)o->nv;
            }
            /* Pre-bake frame256==0 rigid animated matrix + world AABB/sphere (enables tight frustum culling & minCamZ sort on 80+ Harbour/Temple rigid objects when SceneAnim==OFF!) */
            if (o->an && !o->sk) {
                s32* m0 = g_anM0[i];
                BL4_SceneObjMat(o, 0, m0);
                s32 ax0 = 0x7FFFFFFF, ax1 = -0x7FFFFFFF, ay0 = 0x7FFFFFFF, ay1 = -0x7FFFFFFF, az0 = 0x7FFFFFFF, az1 = -0x7FFFFFFF;
                for (int vi = 0; vi < o->nv; ++vi) {
                    const s32* vp = o->vtx + vi * 5;
                    s32 wx = (s32)(((s64)m0[0]*vp[0] + (s64)m0[1]*vp[1] + (s64)m0[2]*vp[2]) >> 16) + m0[3];
                    s32 wy = (s32)(((s64)m0[4]*vp[0] + (s64)m0[5]*vp[1] + (s64)m0[6]*vp[2]) >> 16) + m0[7];
                    s32 wz = (s32)(((s64)m0[8]*vp[0] + (s64)m0[9]*vp[1] + (s64)m0[10]*vp[2]) >> 16) + m0[11];
                    if (wx < ax0) ax0 = wx; if (wx > ax1) ax1 = wx;
                    if (wy < ay0) ay0 = wy; if (wy > ay1) ay1 = wy;
                    if (wz < az0) az0 = wz; if (wz > az1) az1 = wz;
                }
                g_an0BMin[i][0] = ax0; g_an0BMin[i][1] = ay0; g_an0BMin[i][2] = az0;
                g_an0BMax[i][0] = ax1; g_an0BMax[i][1] = ay1; g_an0BMax[i][2] = az1;
                makeSphereFromBox(g_an0BMin[i], g_an0BMax[i], g_an0Bs[i]);
                if (g_an0Bs[i][3] < 0x7E000000) g_an0Valid[i] = 1;
            }
        } else o->ctr[0] = o->ctr[1] = o->ctr[2] = 0; }
    for (int i = 0; i < nt; ++i) { const u8* p = d + offT + i*64; BL4STex* t = &S->tex[i];
        int w = (int)rd32(p), h = (int)rd32(p+4), nl = (int)rd32(p+8), fl = (int)rd32(p+12);
        int bpp = (fmt == 3u && (fl & 2)) ? 2 : 4;
        /* Skip any top mip levels that lie beyond truncated buffer `len` (e.g. 512px RAM prefix of BLS2!) */
        int first = 0;
        while (first + 1 < nl) {
            u32 off = rd32(p + 16 + first * 4);
            u32 mw = (u32)(w >> first), mh = (u32)(h >> first);
            u64 need = (u64)mw * (u64)mh * (u64)bpp;
            if (off > 0 && (u64)off + need <= (u64)len) break;
            ++first;
        }
        t->w = w >> first; t->h = h >> first; t->nlev = nl - first; t->flags = (fmt == 3u) ? fl : (fl & 1);
        t->lw = ilog2i(t->w); t->lh = ilog2i(t->h);
        for (int k = 0; k < BL4_MAXLEV; ++k) {
            int sk = first + k;
            if (k < t->nlev && sk < BL4_MAXLEV) {
                u32 off = rd32(p + 16 + sk * 4);
                t->lev[k] = (off > 0 && (int)off < len) ? (d + off) : 0;
            } else t->lev[k] = 0;
        }
    }
    /* Strip redundant alpha-blend flag on unmodulated RGB565 skyboxes (e.g. harbourb obj[50] has flags=3 with
     * opaque RGB565 texture -> without this it fell through to 32-bit rasterSceneSlow for 24,021 px/frame!) */
    for (int i = 0; i < no; ++i) {
        BL4SObj* o = &S->obj[i];
        if ((o->flags & 3) == 3 && !o->col && o->tex >= 0 && o->tex < nt && (S->tex[o->tex].flags & 2)) {
            o->flags &= ~1;
        }
        /* Remove dark industrial sky smoke on Harbour B (obj[81..88], avgR~148) per user request,
         * while strictly preserving sunset white steam on Harbour A (obj[88..91], avgR~206)! Zero data re-copy! */
        if ((o->flags & 1) && o->mat && o->col && o->nv == 8 && o->nt == 4 && o->nAn == 141 &&
            o->tex >= 0 && o->tex < nt && !(S->tex[o->tex].flags & 2) && S->tex[o->tex].lev[0]) {
            const BL4STex* T = &S->tex[o->tex];
            const u32* px = (const u32*)T->lev[0];
            int np = T->w * T->h;
            u64 rSum = 0, cnt = 0;
            for (int k = 0; k < np; k += 4) {
                u32 c = px[k];
                if ((c >> 24) >= 16u) { rSum += (c >> 16) & 255u; ++cnt; }
            }
            if (cnt > 0 && rSum < cnt * 175ull) {
                o->nt = 0;
                o->nv = 0;
            }
        }
    }
    /* Auto-detect exact arena fight-ring floor plane z(x,y) = floorZ + floorDx*x + floorDy*y (16.16 cm).
     * Captures flat arenas (Square A 0.00, Square B +0.10, Rooftops -0.64, Harbour A -1.04) AND sloped arenas
     * (Temple Yard -0.87 sloping -0.78..-1.26, Harbour B -9.37 sloping -9.68..-9.06) to <0.05 cm accuracy! */
    S->floorZ = 0; S->floorDx = 0; S->floorDy = 0;
    {
        s64 wSum = 0, wzSum = 0, wdxSum = 0, wdySum = 0;
        const s32 R = 260 << 16;
        for (int oi = 0; oi < S->nObjs; ++oi) {
            const BL4SObj* o = &S->obj[oi];
            if ((o->flags & 3) || o->an) continue;
            for (int ti = 0; ti < o->nt; ++ti) {
                const s32* v0 = o->vtx + o->idx[ti * 3] * 5;
                const s32* v1 = o->vtx + o->idx[ti * 3 + 1] * 5;
                const s32* v2 = o->vtx + o->idx[ti * 3 + 2] * 5;
                /* XY AABB overlap with fight ring [-260..+260] (catches huge dock planks on harbourb whose centroid lies outside!) */
                s32 tx0 = v0[0] < v1[0] ? v0[0] : v1[0]; if (v2[0] < tx0) tx0 = v2[0];
                s32 tx1 = v0[0] > v1[0] ? v0[0] : v1[0]; if (v2[0] > tx1) tx1 = v2[0];
                if (tx1 < -R || tx0 > R) continue;
                s32 ty0 = v0[1] < v1[1] ? v0[1] : v1[1]; if (v2[1] < ty0) ty0 = v2[1];
                s32 ty1 = v0[1] > v1[1] ? v0[1] : v1[1]; if (v2[1] > ty1) ty1 = v2[1];
                if (ty1 < -R || ty0 > R) continue;
                s32 ax = (v1[0] - v0[0]) >> 8, ay = (v1[1] - v0[1]) >> 8, az = (v1[2] - v0[2]) >> 8;
                s32 bx = (v2[0] - v0[0]) >> 8, by = (v2[1] - v0[1]) >> 8, bz = (v2[2] - v0[2]) >> 8;
                s64 nx = (s64)ay * bz - (s64)az * by;
                s64 ny = (s64)az * bx - (s64)ax * bz;
                s64 nz = (s64)ax * by - (s64)ay * bx;
                if (nz < 0) { nx = -nx; ny = -ny; nz = -nz; }
                if (nz < (1ll << 16)) continue;
                s64 anx = nx < 0 ? -nx : nx, any = ny < 0 ? -ny : ny;
                if ((anx << 2) > nz || (any << 2) > nz) continue; /* reject walls steeper than ~14 deg */
                s64 nzs = nz, nxs = nx, nys = ny;
                while (nzs > 0x3FFFFFFFll) { nzs >>= 2; nxs >>= 2; nys >>= 2; }
                if (nzs <= 0) continue;
                s32 tx = -ratio16((s32)nxs, (s32)nzs); /* dz/dx in Q16 */
                s32 ty = -ratio16((s32)nys, (s32)nzs); /* dz/dy in Q16 */
                s32 tz0 = v0[2] - (s32)(((s64)tx * v0[0] + (s64)ty * v0[1]) >> 16);
                if (tz0 > (6 << 16) || tz0 < -(18 << 16)) continue; /* reject roofs/ledges >+6cm and water/abyss <-18cm */
                /* Clamp overlap box to fight ring so a 20m outer dock cannot drown out local ring geometry */
                s32 ox0 = tx0 > -R ? tx0 : -R, ox1 = tx1 < R ? tx1 : R;
                s32 oy0 = ty0 > -R ? ty0 : -R, oy1 = ty1 < R ? ty1 : R;
                s64 ow = (s64)((ox1 - ox0) >> 16) * (s64)((oy1 - oy0) >> 16);
                s64 area2 = nz >> 16;
                s64 w = (ow > 0 && ow < area2) ? ow : area2;
                if (w <= 0) w = 1;
                wSum += w;
                wzSum += w * (s64)tz0;
                wdxSum += w * (s64)tx;
                wdySum += w * (s64)ty;
            }
        }
        if (wSum > 0) {
            while (wSum > 0x3FFFFFFFll) { wSum >>= 4; wzSum >>= 4; wdxSum >>= 4; wdySum >>= 4; }
            s32 fz = sdiv64(wzSum, (s32)wSum);
            s32 dx = sdiv64(wdxSum, (s32)wSum);
            s32 dy = sdiv64(wdySum, (s32)wSum);
            if (fz < -(15 << 16)) fz = -(15 << 16);
            else if (fz > (6 << 16)) fz = (6 << 16);
            if (dx < -4096) dx = -4096; else if (dx > 4096) dx = 4096;
            if (dy < -4096) dy = -4096; else if (dy > 4096) dy = 4096;
            S->floorZ = fz; S->floorDx = dx; S->floorDy = dy;
        }
    }
    return 0;
}

s32 BL4_SceneFloorAt(const BL4Scene* S, s32 x, s32 y) {
    if (!S) return 0;
    s32 dz = (s32)(((s64)S->floorDx * x + (s64)S->floorDy * y) >> 16);
    if (dz < -(4 << 16)) dz = -(4 << 16);
    else if (dz > (4 << 16)) dz = (4 << 16);
    return S->floorZ + dz;
}

/* Hybrid Scene Tiling + In-Place Alpha Pre-Pack/Tiling (0 extra RAM!):
 * 1) RGB565: un-tile <=128px (<=32 KB fits L1D -> 4-insn linear), keep 256/512 4x4 tiled (4.67x faster on ARM1176).
 * 2) Non-sMod 32-bit Alpha (37/38 textures across all 10 arenas!): pre-pack in-place to (a5<<27)|((s565|(s565<<16))&0x07E0F81Fu)
 *    (flags|=32) + 4x4 tile 256/512 alpha mips in-place (flags|=64) -> eliminates 6-insn RGB888->565 conversion + 256KB linear thrash! */
BL4_NOINLINE void BL4_LinearizeSceneTex(BL4Scene* S, u8* writableBase, int len) {
    if (!S || !writableBase || len <= 0) return;
    u16* bandBuf = (u16*)g_tileBand; /* 16 KB BSS buffer */
    u8 alUsed[BL4_MAXSTEX], alNoPack[BL4_MAXSTEX];
    for (int i = 0; i < BL4_MAXSTEX; ++i) { alUsed[i] = 0; alNoPack[i] = 0; }
    for (int oi = 0; oi < S->nObjs; ++oi) {
        const BL4SObj* o = &S->obj[oi];
        if (o->nt == 0 || o->tex < 0 || o->tex >= S->nTex) continue;
        if (o->flags & 1) {
            alUsed[o->tex] = 1;
            if (o->col) alNoPack[o->tex] = 1;
        } else {
            alNoPack[o->tex] = 1;
        }
    }
    for (int i = 0; i < S->nTex; ++i) {
        BL4STex* t = &S->tex[i];
        if (t->flags & 2) {
            if (t->flags & 16) continue;
            for (int k = 0; k < t->nlev; ++k) {
                int mw = t->w >> k, mh = t->h >> k;
                if (mw < 4 || mh < 4 || mw > 128 || mh > 128 || !t->lev[k]) continue;
                if (t->lev[k] < writableBase || t->lev[k] + (mw * mh * 2) > writableBase + len) continue;
                int lw = t->lw - k;
                u16* lp = (u16*)(writableBase + (t->lev[k] - writableBase));
                for (int y0 = 0; y0 < mh; y0 += 4) {
                    u16* band = lp + (y0 << lw);
                    for (int dy = 0; dy < 4; ++dy) {
                        u16* dst = bandBuf + (dy << lw);
                        for (int x = 0; x < mw; ++x) {
                            dst[x] = band[((x & ~3) << 2) | (dy << 2) | (x & 3)];
                        }
                    }
                    const int nPix = mw * 4;
                    for (int q = 0; q < nPix; ++q) band[q] = bandBuf[q];
                }
            }
            t->flags |= 16;
        } else if (alUsed[i] && !alNoPack[i] && !(t->flags & 32)) {
            int okAll = 1;
            for (int k = 0; k < t->nlev; ++k) {
                int mw = t->w >> k, mh = t->h >> k;
                if (mw < 1) mw = 1; if (mh < 1) mh = 1;
                if (!t->lev[k]) continue;
                if (t->lev[k] < writableBase || t->lev[k] + (mw * mh * 4) > writableBase + len) { okAll = 0; break; }
            }
            if (!okAll) continue;
            int tiledAny = 0;
            u32* band32 = g_tileBand; /* 4*512*2 u32s = 16 KB >= 4*512*4B (8 KB) */
            for (int k = 0; k < t->nlev; ++k) {
                int mw = t->w >> k, mh = t->h >> k;
                if (mw < 1) mw = 1; if (mh < 1) mh = 1;
                if (!t->lev[k]) continue;
                u32* lp = (u32*)(writableBase + (t->lev[k] - writableBase));
                const int nPix = mw * mh;
                for (int q = 0; q < nPix; ++q) {
                    u32 c = lp[q];
                    u32 a5 = c >> 27;
                    u32 s565 = ((c >> 8) & 0xF800u) | ((c >> 5) & 0x07E0u) | ((c >> 3) & 0x001Fu);
                    u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                    lp[q] = (a5 << 27) | s32v;
                }
                /* In-place 4x4 tile 256/512 alpha mips (kills 256KB-1MB linear L1D thrash on ARM1176!) */
                if ((mw == 256 && mh == 256) || (mw == 512 && mh == 512)) {
                    int lw = t->lw - k;
                    for (int y0 = 0; y0 < mh; y0 += 4) {
                        u32* band = lp + (y0 << lw);
                        for (int dy = 0; dy < 4; ++dy) {
                            const u32* src = band + (dy << lw);
                            for (int x = 0; x < mw; ++x) {
                                band32[((x & ~3) << 2) | (dy << 2) | (x & 3)] = src[x];
                            }
                        }
                        const int bPix = mw * 4;
                        for (int q = 0; q < bPix; ++q) band[q] = band32[q];
                    }
                    tiledAny = 1;
                }
            }
            t->flags |= 32 | (tiledAny ? 64 : 0);
        }
    }
}

/* Fast 32-bit affine rasterizer for small / shallow-Z opaque BLS2 RGB565 scene triangles (~79% of Market tris!).
   16-px early-Z vis/allVis span hoisting + native fb16 direct u16->u16 write — crisp full 320x240! */
static BL4_NOINLINE void rasterSceneAffine(BL4Ctx* C, const TV* A, const TV* B, const TV* D,
                              const TV* a_, const TV* b_, const TV* c_, s32 ys, s32 ye,
                              u32 recip, int k, const BL4STex* T, int bil, int sw) {
    s64 x0 = A->sx, y0 = A->sy, x1 = B->sx, y1 = B->sy, x2 = D->sx, y2 = D->sy;
    s64 ay = y2 - y0, by = y1 - y0, ax = x1 - x0, bx = x2 - x0;
    s32 iz0 = A->iz << 4;
    s64 diz1 = (s64)(B->iz << 4) - iz0, diz2 = (s64)(D->iz << 4) - iz0;
    s32 dizx = gradq(diz1 * ay - diz2 * by, recip, k, 0, 1);
    s32 dizy = gradq(diz2 * ax - diz1 * bx, recip, k, 0, 1);
    s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u;
    s64 dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
    s32 dux = gradq(du1 * ay - du2 * by, recip, k, 4, 1);
    s32 duy = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
    s32 dvx = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1);
    s32 dvy = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);

    /* Compute mip level ONCE per triangle directly from affine UV gradients! */
    s64 tux = ((s64)dux * T->w) >> 16, tvx = ((s64)dvx * T->h) >> 16;
    s64 tuy = ((s64)duy * T->w) >> 16, tvy = ((s64)dvy * T->h) >> 16;
    s64 mx = tux * tux + tvx * tvx, my = tuy * tuy + tvy * tvy;
    s64 m = mx > my ? mx : my;
    int l = (ilog2q4((u64)m) / 2) - 64 + C->lodBias;
    int lev = (l + 8) >> 4;
    if (l + 8 < 0 || lev < 0) lev = 0;
    if (lev >= T->nlev) lev = T->nlev - 1;
    const u8* levPtr = T->lev[lev];
    if (!levPtr) return;
    int lw = T->lw - lev, lh = T->lh - lev;
    if (lw < 2 || lh < 2) { if (lw < 0) lw = 0; if (lh < 0) lh = 0; }
    const int wm = (1 << lw) - 1, hm = (1 << lh) - 1;
    const u16* lp16 = (const u16*)levPtr;
    const int tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
    const int shX = 32 - lw, shY = 32 - lh;
    const u32 duu = (u32)dux << 12, dvv = (u32)dvx << 12;
    const u32 duy32 = (u32)duy << 12, dvy32 = (u32)dvy << 12;
    const u32 bilOffX = (bil && lw >= 2 && lh >= 2) ? ((1u << (26 - lw)) - (1u << (31 - lw))) : 0u;
    const u32 bilOffY = (bil && lw >= 2 && lh >= 2) ? ((1u << (26 - lh)) - (1u << (31 - lh))) : 0u;
    const int fshX = 27 - lw, fshY = 27 - lh;
    const int use16 = (C->fb16 != 0);

    s32 slAC = (c_->sy != a_->sy) ? ratio16(c_->sx - a_->sx, c_->sy - a_->sy) : 0;
    s32 slAB = (b_->sy != a_->sy) ? ratio16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    s32 slBC = (c_->sy != b_->sy) ? ratio16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    C->st.trisDrawn++;

    s32 ymid = (b_->sy + 0x7FFF) >> 16;
    s64 yc0 = ((s64)ys << 16) + 0x8000;
    s32 xa = a_->sx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    s32 xb = (ys < ymid) ? (a_->sx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                         : (b_->sx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    int inBot = (ys >= ymid);
    int pix = 0, lastY = -1;
    s32 izRow = 0; u32 uRow = 0, vRow = 0;

    for (int y = ys; y < ye; ++y) {
        if (!inBot && y >= ymid) {
            s64 ycb = ((s64)y << 16) + 0x8000;
            xb = b_->sx + (s32)(((ycb - b_->sy) * slBC) >> 16);
            inBot = 1;
        }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += inBot ? slBC : slAB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        if (lastY < 0) {
            s64 dyp = (((s64)y << 16) + 0x8000) - y0;
            izRow = iz0 + (s32)((dyp * dizy) >> 16);
            uRow = ((u32)A->u << 16) + (u32)((dyp * duy) >> 4);
            vRow = ((u32)A->v << 16) + (u32)((dyp * dvy) >> 4);
        } else {
            int dy = y - lastY;
            izRow += dizy * dy;
            uRow += duy32 * (u32)dy;
            vRow += dvy32 * (u32)dy;
        }
        lastY = y;
        s64 dxp = (((s64)xi0 << 16) + 0x8000) - x0;
        s32 iz4 = izRow + (s32)((dxp * dizx) >> 16);
        u32 uu = uRow + (u32)((dxp * dux) >> 4) + bilOffX;
        u32 vv = vRow + (u32)((dxp * dvx) >> 4) + bilOffY;
        u32* fbr = use16 ? 0 : (C->fb + y * sw + xi0);
        u16* fbr16 = use16 ? (C->fb16 + y * sw + xi0) : 0;
        u16* zbr = C->zb + y * sw + xi0;
        int rem = xi1 - xi0;
        while (rem > 0) {
            int n = rem > 16 ? 16 : rem;
            int vis = 0, allVis = 1;
            {
                s32 zz = iz4;
                for (int i = 0; i < n; ++i) {
                    if ((zz >> 14) > zbr[i]) vis = 1; else allVis = 0;
                    if (vis && !allVis) break;
                    zz += dizx;
                }
            }
            if (!vis) {
                iz4 += dizx * n; uu += duu * (u32)n; vv += dvv * (u32)n;
                if (use16) fbr16 += n; else fbr += n;
                zbr += n; rem -= n;
                continue;
            }
            if (!bil) {
                if (tiled) {
                    if (use16) {
                        if (allVis) {
                            for (int i = 0; i < n; ++i) {
                                int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                fbr16[i] = lp16[tile4x4_idx(tx, ty, lw)];
                                zbr[i] = (u16)(iz4 >> 14);
                                iz4 += dizx; uu += duu; vv += dvv;
                            }
                            pix += n;
                        } else {
                            for (int i = 0; i < n; ++i) {
                                int zq = iz4 >> 14;
                                if (zq > zbr[i]) {
                                    int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                    fbr16[i] = lp16[tile4x4_idx(tx, ty, lw)];
                                    zbr[i] = (u16)zq; ++pix;
                                }
                                iz4 += dizx; uu += duu; vv += dvv;
                            }
                        }
                    } else if (allVis) {
                        for (int i = 0; i < n; ++i) {
                            int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                            fbr[i] = rgb565_to_888(lp16[tile4x4_idx(tx, ty, lw)]);
                            zbr[i] = (u16)(iz4 >> 14);
                            iz4 += dizx; uu += duu; vv += dvv;
                        }
                        pix += n;
                    } else {
                        for (int i = 0; i < n; ++i) {
                            int zq = iz4 >> 14;
                            if (zq > zbr[i]) {
                                int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                fbr[i] = rgb565_to_888(lp16[tile4x4_idx(tx, ty, lw)]);
                                zbr[i] = (u16)zq; ++pix;
                            }
                            iz4 += dizx; uu += duu; vv += dvv;
                        }
                    }
                } else {
                    for (int i = 0; i < n; ++i) {
                        int zq = iz4 >> 14;
                        if (zq > zbr[i]) {
                            int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                            u16 c16 = lp16[(ty << lw) + tx];
                            if (use16) fbr16[i] = c16; else fbr[i] = rgb565_to_888(c16);
                            zbr[i] = (u16)zq; ++pix;
                        }
                        iz4 += dizx; uu += duu; vv += dvv;
                    }
                }
            } else if (tiled) {
                for (int i = 0; i < n; ++i) {
                    int zq = iz4 >> 14;
                    if (allVis || zq > zbr[i]) {
                        int x0_ = (int)(uu >> shX), y0_ = (int)(vv >> shY);
                        u32 fx5 = (uu >> fshX) & 31u, fy5 = (vv >> fshY) & 31u;
                        u16 c00, c10, c01, c11;
                        if (((x0_ & 3) < 3) & ((y0_ & 3) < 3)) {
                            const u16* tp = lp16 + tile4x4_idx(x0_, y0_, lw);
                            c00 = tp[0]; c10 = tp[1]; c01 = tp[4]; c11 = tp[5];
                        } else {
                            int x1_ = (x0_ + 1) & wm, y1_ = (y0_ + 1) & hm;
                            c00 = lp16[tile4x4_idx(x0_, y0_, lw)];
                            c10 = lp16[tile4x4_idx(x1_, y0_, lw)];
                            c01 = lp16[tile4x4_idx(x0_, y1_, lw)];
                            c11 = lp16[tile4x4_idx(x1_, y1_, lw)];
                        }
                        if (use16) fbr16[i] = bilerp565_to_565(c00, c10, c01, c11, fx5, fy5);
                        else fbr[i] = bilerp565_to_888(c00, c10, c01, c11, fx5, fy5);
                        zbr[i] = (u16)zq; ++pix;
                    }
                    iz4 += dizx; uu += duu; vv += dvv;
                }
            } else if (lw >= 2 && lh >= 2) {
                for (int i = 0; i < n; ++i) {
                    int zq = iz4 >> 14;
                    if (allVis || zq > zbr[i]) {
                        int x0_ = (int)(uu >> shX), y0_ = (int)(vv >> shY);
                        int x1_ = (x0_ + 1) & wm, y1_ = (y0_ + 1) & hm;
                        u32 fx5 = (uu >> fshX) & 31u, fy5 = (vv >> fshY) & 31u;
                        const u16* r0p = lp16 + (y0_ << lw);
                        const u16* r1p = lp16 + (y1_ << lw);
                        if (use16) fbr16[i] = bilerp565_to_565(r0p[x0_], r0p[x1_], r1p[x0_], r1p[x1_], fx5, fy5);
                        else fbr[i] = bilerp565_to_888(r0p[x0_], r0p[x1_], r1p[x0_], r1p[x1_], fx5, fy5);
                        zbr[i] = (u16)zq; ++pix;
                    }
                    iz4 += dizx; uu += duu; vv += dvv;
                }
            } else {
                for (int i = 0; i < n; ++i) {
                    int zq = iz4 >> 14;
                    if (zq > zbr[i]) {
                        int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                        u16 c16 = lp16[(ty << lw) + tx];
                        if (use16) fbr16[i] = c16; else fbr[i] = rgb565_to_888(c16);
                        zbr[i] = (u16)zq; ++pix;
                    }
                    iz4 += dizx; uu += duu; vv += dvv;
                }
            }
            if (use16) fbr16 += n; else fbr += n;
            zbr += n; rem -= n;
        }
    }
    C->st.pixels += pix;
}

/* ============================================================ L1-L4 Turbo 16-bit scene kernels (0-spill ARMv6 ASM spans + Dynamic Hi-Z allVis + TinyTri!) */
struct SceneTri {
    const TV *A, *B, *D;
    const TV *a_, *b_, *c_;
    s32 ys, ye;
    s64 area;
    s32 izMin, izMax;
    const BL4STex* T;
    int nodepthw, sw, allVis;
};

struct SceneSpanRun {
    const u8* lp8;
    s32 dizx;
    u32 duu, dvv;
    s32 iz4;
    u32 uu, vv;
    u32 maskY;
    s16 lw, texMode;
    u8  shX, shY, rshY, allVis;
};

#if BL4_ARMV6
#define BL4_OFF256_ASM \
    "and r11, r9, #0xFC000000\n\t" \
    "and r12, r8, #0xFC000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "and r12, r9, #0x03000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "and r12, r8, #0x03000000\n\t" \
    "orr r11, r11, r12, lsr #8\n\t" \
    "lsr r11, r11, #15\n\t"
#define BL4_OFF512_ASM \
    "and r11, r9, #0xFE000000\n\t" \
    "and r12, r8, #0xFE000000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "and r12, r9, #0x01800000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "and r12, r8, #0x01800000\n\t" \
    "orr r11, r11, r12, lsr #9\n\t" \
    "lsr r11, r11, #13\n\t"
#define BL4_OFF1024_ASM \
    "and r11, r9, #0xFF000000\n\t" \
    "and r12, r8, #0xFF000000\n\t" \
    "orr r11, r11, r12, lsr #8\n\t" \
    "and r12, r9, #0x00C00000\n\t" \
    "orr r11, r11, r12, lsr #8\n\t" \
    "and r12, r8, #0x00C00000\n\t" \
    "orr r11, r11, r12, lsr #10\n\t" \
    "lsr r11, r11, #11\n\t"
#define BL4_OFFLIN128_ASM \
    "and r11, r9, #0xFE000000\n\t" \
    "and r12, r8, #0xFE000000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "lsr r11, r11, #17\n\t"
#define BL4_OFFLIN64_ASM \
    "and r11, r9, #0xFC000000\n\t" \
    "and r12, r8, #0xFC000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "lsr r11, r11, #19\n\t"
#define BL4_OFFLIN32_ASM \
    "and r11, r9, #0xF8000000\n\t" \
    "and r12, r8, #0xF8000000\n\t" \
    "orr r11, r11, r12, lsr #5\n\t" \
    "lsr r11, r11, #21\n\t"
#define BL4_OFFLIN16_ASM \
    "and r11, r9, #0xF0000000\n\t" \
    "and r12, r8, #0xF0000000\n\t" \
    "orr r11, r11, r12, lsr #4\n\t" \
    "lsr r11, r11, #23\n\t"
#define BL4_OFFLIN128_4B_ASM \
    "and r11, r9, #0xFE000000\n\t" \
    "and r12, r8, #0xFE000000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "lsr r11, r11, #16\n\t"
#define BL4_OFFLIN64_4B_ASM \
    "and r11, r9, #0xFC000000\n\t" \
    "and r12, r8, #0xFC000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "lsr r11, r11, #18\n\t"
#define BL4_OFFLIN32_4B_ASM \
    "and r11, r9, #0xF8000000\n\t" \
    "and r12, r8, #0xF8000000\n\t" \
    "orr r11, r11, r12, lsr #5\n\t" \
    "lsr r11, r11, #20\n\t"
#define BL4_OFF256_4B_ASM \
    "and r11, r9, #0xFC000000\n\t" \
    "and r12, r8, #0xFC000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "and r12, r9, #0x03000000\n\t" \
    "orr r11, r11, r12, lsr #6\n\t" \
    "and r12, r8, #0x03000000\n\t" \
    "orr r11, r11, r12, lsr #8\n\t" \
    "lsr r11, r11, #14\n\t"
#define BL4_OFF512_4B_ASM \
    "and r11, r9, #0xFE000000\n\t" \
    "and r12, r8, #0xFE000000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "and r12, r9, #0x01800000\n\t" \
    "orr r11, r11, r12, lsr #7\n\t" \
    "and r12, r8, #0x01800000\n\t" \
    "orr r11, r11, r12, lsr #9\n\t" \
    "lsr r11, r11, #12\n\t"

#define BL4_DEF_SPAN_ZPAIR(FN, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA HOT_ATTR void FN(u16* fp, u16* zp, int n, const SceneSpanRun* sr) { \
    register u16* r_fp __asm__("r0") = fp; \
    register u16* r_zp __asm__("r1") = zp; \
    register int  r_n  __asm__("r2") = n; \
    register const SceneSpanRun* r_sr __asm__("r3") = sr; \
    __asm__ __volatile__( \
        "cmp    r2, #0\n\t" \
        "ble    9f\n\t" \
        "ldmia  r3, {r3, r4, r5, r6, r7, r8, r9}\n\t" \
        "tst    r1, #2\n\t" \
        "beq    1f\n\t" \
        "ldrh   r10, [r1], #2\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "add    r7, r7, r4\n\t" \
        "cmp    r10, r12\n\t" \
        "bge    0f\n\t" \
        "strh   r12, [r1, #-2]\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "strh   r11, [r0], #2\n\t" \
        "subs   r2, r2, #1\n\t" \
        "beq    9f\n\t" \
        "b      1f\n\t" \
        "0:\n\t" \
        "add    r0, r0, #2\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #1\n\t" \
        "beq    9f\n\t" \
        "1:\n\t" \
        "subs   r2, r2, #2\n\t" \
        "blt    8f\n\t" \
        "cmp    r4, #0\n\t" \
        "beq    30f\n\t" \
        "2:\n\t" \
        "ldr    r10, [r1]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "add    r7, r7, r4\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    4f\n\t" \
        "21:\n\t" \
        "mov    r10, r7, asr #14\n\t" \
        "add    r7, r7, r4\n\t" \
        "pkhbt  r10, r12, r10, lsl #16\n\t" \
        "str    r10, [r1], #4\n\t" \
        OFF_ASM \
        "ldrh   r10, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #2\n\t" \
        "pkhbt  r10, r10, r11, lsl #16\n\t" \
        "str    r10, [r0], #4\n\t" \
        "bge    2b\n\t" \
        "b      8f\n\t" \
        "4:\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r12\n\t" \
        "bge    5f\n\t" \
        "strh   r12, [r1]\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "strh   r11, [r0]\n\t" \
        "ble    6f\n\t" \
        "41:\n\t" \
        "strh   r12, [r1, #2]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r7, r7, r4\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "strh   r11, [r0, #-2]\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    2b\n\t" \
        "b      8f\n\t" \
        "5:\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "bgt    41b\n\t" \
        "mov    lr,  r1\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "65:\n\t" \
        "add    r1,  r1,  #4\n\t" \
        "subs   r2,  r2,  #2\n\t" \
        "blt    68f\n\t" \
        "ldr    r10, [r1]\n\t" \
        "add    r12, r7,  r4\n\t" \
        "mov    r12, r12, asr #14\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r7,  asr #14\n\t" \
        "blt    67f\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "add    r7,  r7,  r4, lsl #1\n\t" \
        "ble    65b\n\t" \
        "sub    r7,  r7,  r4, lsl #1\n\t" \
        "67:\n\t" \
        "sub    r12, r1,  lr\n\t" \
        "add    r0,  r0,  r12\n\t" \
        "mov    r12, r12, lsr #1\n\t" \
        "mla    r8,  r5,  r12, r8\n\t" \
        "mla    r9,  r6,  r12, r9\n\t" \
        "mov    r12, r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    4b\n\t" \
        "b      21b\n\t" \
        "68:\n\t" \
        "cmn    r2,  #1\n\t" \
        "bne    9f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, r7,  asr #14\n\t" \
        "bge    9f\n\t" \
        "sub    r12, r1,  lr\n\t" \
        "add    r0,  r0,  r12\n\t" \
        "mov    r12, r12, lsr #1\n\t" \
        "mla    r8,  r5,  r12, r8\n\t" \
        "mla    r9,  r6,  r12, r9\n\t" \
        "b      81f\n\t" \
        "6:\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r7, r7, r4\n\t" \
        "add    r8, r8, r5, lsl #1\n\t" \
        "add    r9, r9, r6, lsl #1\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    2b\n\t" \
        "b      8f\n\t" \
        "30:\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "pkhbt  r4,  r12, r12, lsl #16\n\t" \
        "31:\n\t" \
        "ldr    r10, [r1]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    34f\n\t" \
        "311:\n\t" \
        "str    r4, [r1], #4\n\t" \
        OFF_ASM \
        "ldrh   r10, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #2\n\t" \
        "pkhbt  r10, r10, r11, lsl #16\n\t" \
        "str    r10, [r0], #4\n\t" \
        "bge    31b\n\t" \
        "b      8f\n\t" \
        "34:\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r12\n\t" \
        "bge    35f\n\t" \
        "strh   r4, [r1]\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "strh   r11, [r0]\n\t" \
        "ble    36f\n\t" \
        "341:\n\t" \
        "strh   r4, [r1, #2]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "strh   r11, [r0, #-2]\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    31b\n\t" \
        "b      8f\n\t" \
        "35:\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "bgt    341b\n\t" \
        "mov    lr,  r1\n\t" \
        "365:\n\t" \
        "add    r1,  r1,  #4\n\t" \
        "subs   r2,  r2,  #2\n\t" \
        "blt    368f\n\t" \
        "ldr    r10, [r1]\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r12\n\t" \
        "blt    367f\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "ble    365b\n\t" \
        "367:\n\t" \
        "sub    r11, r1,  lr\n\t" \
        "add    r0,  r0,  r11\n\t" \
        "mov    r11, r11, lsr #1\n\t" \
        "mla    r8,  r5,  r11, r8\n\t" \
        "mla    r9,  r6,  r11, r9\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    34b\n\t" \
        "b      311b\n\t" \
        "368:\n\t" \
        "cmn    r2,  #1\n\t" \
        "bne    9f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, r12\n\t" \
        "bge    9f\n\t" \
        "sub    r11, r1,  lr\n\t" \
        "add    r0,  r0,  r11\n\t" \
        "mov    r11, r11, lsr #1\n\t" \
        "mla    r8,  r5,  r11, r8\n\t" \
        "mla    r9,  r6,  r11, r9\n\t" \
        "b      81f\n\t" \
        "36:\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r8, r8, r5, lsl #1\n\t" \
        "add    r9, r9, r6, lsl #1\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    31b\n\t" \
        "8:\n\t" \
        "cmn    r2, #1\n\t" \
        "bne    9f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, r7, asr #14\n\t" \
        "bge    9f\n\t" \
        "81:\n\t" \
        OFF_ASM \
        "mov    r10, r7, asr #14\n\t" \
        "ldrh   r11, [r3, r11]\n\t" \
        "strh   r10, [r1]\n\t" \
        "strh   r11, [r0]\n\t" \
        "9:\n\t" \
        : "+r"(r_fp), "+r"(r_zp), "+r"(r_n), "+r"(r_sr) \
        : \
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}

#define BL4_DEF_SPAN_SKY(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fp, const u16* zp, int n, const SceneSpanRun* sr) { \
    register u16* r_fp __asm__("r0") = fp; \
    register const u16* r_zp __asm__("r1") = zp; \
    register int  r_n  __asm__("r2") = n; \
    register const SceneSpanRun* r_sr __asm__("r3") = sr; \
    __asm__ __volatile__( \
        "cmp    r2, #0\n\t" \
        "ble    9f\n\t" \
        "ldmia  r3, {r3, r4, r5, r6, r7, r8, r9}\n\t" \
        "tst    r1, #2\n\t" \
        "beq    1f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    0f\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "strh   r11, [r0]\n\t" \
        "0:\n\t" \
        "add    r0, r0, #2\n\t" \
        "add    r1, r1, #2\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #1\n\t" \
        "beq    9f\n\t" \
        "1:\n\t" \
        "mov    r4, #1\n\t" \
        "orr    r4, r4, r4, lsl #16\n\t" \
        "mov    r7, #0x8000\n\t" \
        "orr    r7, r7, r7, lsl #16\n\t" \
        "subs   r2, r2, #2\n\t" \
        "blt    8f\n\t" \
        "15:\n\t" \
        "cmp    r2, #2\n\t" \
        "blt    2f\n\t" \
        "ldmia  r1, {r10, r11}\n\t" \
        "sub    r12, r10, r4\n\t" \
        "bic    r12, r12, r10\n\t" \
        "sub    lr,  r11, r4\n\t" \
        "bic    lr,  lr,  r11\n\t" \
        "orr    r12, r12, lr\n\t" \
        "tst    r12, r7\n\t" \
        "bne    2f\n\t" \
        "add    r1,  r1,  #8\n\t" \
        "add    r0,  r0,  #8\n\t" \
        "add    r8,  r8,  r5, lsl #2\n\t" \
        "add    r9,  r9,  r6, lsl #2\n\t" \
        "subs   r2,  r2,  #4\n\t" \
        "bge    15b\n\t" \
        "b      8f\n\t" \
        "2:\n\t" \
        "ldr    r10, [r1], #4\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    4f\n\t" \
        OFF_ASM \
        "ldrh   r10, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #2\n\t" \
        "pkhbt  r10, r10, r11, lsl #16\n\t" \
        "str    r10, [r0], #4\n\t" \
        "bge    2b\n\t" \
        "b      8f\n\t" \
        "4:\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, #0\n\t" \
        "bne    5f\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "strh   r11, [r0]\n\t" \
        "5:\n\t" \
        "movs   r11, r10, lsr #16\n\t" \
        "bne    6f\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "strh   r11, [r0, #-2]\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    2b\n\t" \
        "b      8f\n\t" \
        "6:\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r8, r8, r5, lsl #1\n\t" \
        "add    r9, r9, r6, lsl #1\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    15b\n\t" \
        "8:\n\t" \
        "cmn    r2, #1\n\t" \
        "bne    9f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    9f\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "strh   r11, [r0]\n\t" \
        "9:\n\t" \
        : "+r"(r_fp), "+r"(r_zp), "+r"(r_n), "+r"(r_sr) \
        : \
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}

#else
#define BL4_OFF256_ASM ""
#define BL4_OFF512_ASM ""
#define BL4_OFFLIN128_ASM ""
#define BL4_OFFLIN64_ASM ""
#define BL4_OFFLIN32_ASM ""
#define BL4_OFFLIN16_ASM ""
#define BL4_OFFLIN128_4B_ASM ""
#define BL4_OFFLIN64_4B_ASM ""
#define BL4_OFFLIN32_4B_ASM ""
#define BL4_OFF256_4B_ASM ""
#define BL4_OFF512_4B_ASM ""
#define BL4_DEF_SPAN_ZPAIR(FN, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA HOT_ATTR void FN(u16* fp, u16* zp, int n, const SceneSpanRun* sr) { \
    const u8* const lp8 = sr->lp8; \
    const s32 dizx = sr->dizx; \
    const u32 duu = sr->duu, dvv = sr->dvv; \
    s32 iz4 = sr->iz4; \
    u32 uu = sr->uu, vv = sr->vv; \
    if (n <= 0) return; \
    if ((((unsigned long)zp) & 2u) != 0u) { \
        int zq = iz4 >> 14; \
        if (zq > *zp) { *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); *zp = (u16)zq; } \
        iz4 += dizx; uu += duu; vv += dvv; ++fp; ++zp; --n; \
    } \
    int pairs = n >> 1; \
    while (pairs-- > 0) { \
        u32 z2 = *(const u32*)zp; \
        int zq0 = iz4 >> 14; \
        iz4 += dizx; \
        int zq1 = iz4 >> 14; \
        iz4 += dizx; \
        if (z2 == 0u) { \
            u32 c0 = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
            uu += duu; vv += dvv; \
            u32 c1 = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
            uu += duu; vv += dvv; \
            *(u32*)fp = c0 | (c1 << 16); \
            *(u32*)zp = (u32)(u16)zq0 | ((u32)(u16)zq1 << 16); \
        } else { \
            if (zq0 > (int)(z2 & 0xFFFFu)) { fp[0] = *(const u16*)(lp8 + OFF_FN(uu, vv)); zp[0] = (u16)zq0; } \
            uu += duu; vv += dvv; \
            if (zq1 > (int)(z2 >> 16))     { fp[1] = *(const u16*)(lp8 + OFF_FN(uu, vv)); zp[1] = (u16)zq1; } \
            uu += duu; vv += dvv; \
        } \
        fp += 2; zp += 2; \
    } \
    if (n & 1) { \
        int zq = iz4 >> 14; \
        if (zq > *zp) { *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); *zp = (u16)zq; } \
    } \
}
#define BL4_DEF_SPAN_SKY(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fp, const u16* zp, int n, const SceneSpanRun* sr) { \
    const u8* const lp8 = sr->lp8; \
    const u32 duu = sr->duu, dvv = sr->dvv; \
    u32 uu = sr->uu, vv = sr->vv; \
    if (n <= 0) return; \
    if ((((unsigned long)zp) & 2u) != 0u) { \
        if (*zp == 0) *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
        uu += duu; vv += dvv; ++fp; ++zp; --n; \
    } \
    int pairs = n >> 1; \
    while (pairs-- > 0) { \
        u32 z2 = *(const u32*)zp; \
        if (z2 == 0u) { \
            u32 c0 = *(const u16*)(lp8 + OFF_FN(uu, vv)); uu += duu; vv += dvv; \
            u32 c1 = *(const u16*)(lp8 + OFF_FN(uu, vv)); uu += duu; vv += dvv; \
            *(u32*)fp = c0 | (c1 << 16); \
        } else { \
            if ((z2 & 0xFFFFu) == 0u) fp[0] = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
            uu += duu; vv += dvv; \
            if ((z2 >> 16) == 0u)     fp[1] = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
            uu += duu; vv += dvv; \
        } \
        fp += 2; zp += 2; \
    } \
    if ((n & 1) && *zp == 0) *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); \
}
#endif

BL4_DEF_SPAN_ZPAIR(spanSceneZ256,    tile4x4_off256,  BL4_OFF256_ASM,    )
BL4_DEF_SPAN_ZPAIR(spanSceneZ512,    tile4x4_off512,  BL4_OFF512_ASM,    BL4_HOT)
BL4_DEF_SPAN_ZPAIR(spanSceneZ1024,   tile4x4_off1024, BL4_OFF1024_ASM,   )
BL4_DEF_SPAN_ZPAIR(spanSceneZLin128, lin128_off,      BL4_OFFLIN128_ASM, )
BL4_DEF_SPAN_ZPAIR(spanSceneZLin64,  lin64_off,       BL4_OFFLIN64_ASM,  )
BL4_DEF_SPAN_ZPAIR(spanSceneZLin32,  lin32_off,       BL4_OFFLIN32_ASM,  )
BL4_DEF_SPAN_ZPAIR(spanSceneZLin16,  lin16_off,       BL4_OFFLIN16_ASM,  )
BL4_DEF_SPAN_SKY(spanSceneSky256,    tile4x4_off256, BL4_OFF256_ASM)
BL4_DEF_SPAN_SKY(spanSceneSky512,    tile4x4_off512, BL4_OFF512_ASM)
BL4_DEF_SPAN_SKY(spanSceneSkyLin128, lin128_off,     BL4_OFFLIN128_ASM)

/* Cold fallback span for non-standard mip dims (<=64px, non-square, 1x1) -> keeps rasterSceneAff16 & Persp16 ultra-lean! */
static BL4_NOIPA void spanSceneGen(u16* fp, u16* zp, int n, const SceneSpanRun* sr) {
    const u16* lp16 = (const u16*)sr->lp8;
    const s32 dizx = sr->dizx;
    const u32 duu = sr->duu, dvv = sr->dvv, maskY = sr->maskY;
    const int lw = sr->lw, tm = sr->texMode, shX = sr->shX, shY = sr->shY, rshY = sr->rshY, av = sr->allVis;
    s32 iz4 = sr->iz4; u32 uu = sr->uu, vv = sr->vv;
    u16* fpEnd = fp + n;
    if (tm == 2) {
        for (; fp < fpEnd; ++fp, ++zp) {
            int zq = iz4 >> 14;
            if (av || zq > *zp) { *fp = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; *zp = (u16)zq; }
            iz4 += dizx; uu += duu; vv += dvv;
        }
    } else if (tm == 5) {
        for (; fp < fpEnd; ++fp, ++zp) {
            int zq = iz4 >> 14;
            if (av || zq > *zp) { *fp = lp16[tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)]; *zp = (u16)zq; }
            iz4 += dizx; uu += duu; vv += dvv;
        }
    } else {
        u16 c0 = lp16[0];
        for (; fp < fpEnd; ++fp, ++zp) {
            int zq = iz4 >> 14;
            if (av || zq > *zp) { *fp = c0; *zp = (u16)zq; }
            iz4 += dizx;
        }
    }
}

static BL4_NOINLINE int computeSceneAffGrads64(const TV* A, const TV* B, const TV* D, s64 area, s32 out[6]) {
    u64 a = (u64)(-area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u << 29)) return 0;
    u32 recip = rcp61f((u32)(an << 2));
    s64 x0 = A->sx, y0 = A->sy;
    s64 ay = (s64)D->sy - y0, by = (s64)B->sy - y0, ax = (s64)B->sx - x0, bx = (s64)D->sx - x0;
    s32 iz0 = A->iz << 4;
    s64 diz1 = (s64)(B->iz << 4) - iz0, diz2 = (s64)(D->iz << 4) - iz0;
    s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u;
    s64 dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
    out[0] = gradq(diz1 * ay - diz2 * by, recip, k, 0, 1);
    out[1] = gradq(diz2 * ax - diz1 * bx, recip, k, 0, 1);
    out[2] = gradq(du1 * ay - du2 * by, recip, k, 4, 1);
    out[3] = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
    out[4] = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1);
    out[5] = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
    return 1;
}
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) int computeSceneAffGrads64Ar32(const TV* A, const TV* B, const TV* D, s32 ar, s32 out[6]) __asm__("bl4_scene_aff_grads64_ar32");
static BL4_NOIPA __attribute__((used)) int computeSceneAffGrads64Ar32(const TV* A, const TV* B, const TV* D, s32 ar, s32 out[6]) {
    return computeSceneAffGrads64(A, B, D, ((s64)ar) << 24, out);
}
#endif

/* Whole-triangle 0-spill, 0-load-use-stall ARMv6 ASM affine opaque RGB565 rasterizer (v0.41.0):
 * - Eliminates ALL 3-cycle ldrh load-use stalls in 10: short-span (len<=4, 65% of scene spans!), 20: prefix, 24: pair-0, 28: tail, & 70: epilogue!
 * - Hybrid dispatch: len<=4 ultra-tight 0-stall 1-px loop; len>=5 32-bit paired LDR/STR + PKHBT + both-occluded skip! */
struct SceneAffLoopCtx {
    const u8* lp8;          /* +0  -> r3 persistent */
    s32 dizx;               /* +4  -> r4 persistent */
    u32 duu;                /* +8  -> r5 persistent */
    u32 dvv;                /* +12 -> r6 persistent */
    s32 ys, ye, ymid, sw;   /* +16, +20, +24, +28 */
    s32 xa, xb, xbBot;      /* +32, +36, +40 */
    s32 slAC, slB, slBC;    /* +44, +48, +52 */
    s32 dizy;               /* +56 */
    u32 duy32, dvy32;       /* +60, +64 */
    u32 izRow, uRow, vRow;  /* +68, +72, +76 */
    int lw, lh, texMode;    /* +80, +84, +88 */
};

#if BL4_ARMV6
#define BL4_DEF_TRI_AFF_ARM(FN, ASM_SYM, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA __attribute__((used)) HOT_ATTR void FN(u16* fb16, u16* zb, SceneAffLoopCtx* s) __asm__(ASM_SYM); \
static BL4_NOIPA __attribute__((used)) HOT_ATTR void FN(u16* fb16, u16* zb, SceneAffLoopCtx* s) { \
    register u32 r0_v __asm__("r0") = (u32)fb16; \
    register u32 r1_v __asm__("r1") = (u32)zb; \
    register u32 r2_v __asm__("r2") = (u32)s; \
    __asm__ __volatile__( \
        "sub    sp, sp, #64\n\t" \
        "ldmia  r2!, {r3, r4, r5, r6}\n\t" \
        "str    r2, [sp, #60]\n\t" \
        "ldmia  r2, {r7, r8, r9, r12}\n\t" \
        "cmp    r7, r8\n\t" \
        "bge    90f\n\t" \
        "mul    lr, r7, r12\n\t" \
        "add    r0, r0, lr, lsl #1\n\t" \
        "add    r1, r1, lr, lsl #1\n\t" \
        "str    r12, [sp, #44]\n\t" \
        "cmp    r7, r9\n\t" \
        "bge    01f\n\t" \
        "cmp    r9, r8\n\t" \
        "movgt  r9, r8\n\t" \
        "sub    r10, r9, r7\n\t" \
        "sub    r11, r8, r9\n\t" \
        "b      02f\n\t" \
        "01:\n\t" \
        "sub    r10, r8, r7\n\t" \
        "mov    r11, #0\n\t" \
        "02:\n\t" \
        "str    r10, [sp, #28]\n\t" \
        "str    r11, [sp, #32]\n\t" \
        "add    lr, r2, #28\n\t" \
        "ldmia  lr, {r7, r8}\n\t" \
        "add    r12, sp, #36\n\t" \
        "add    lr, r2, #40\n\t" \
        "stmia  r12, {r7, r8}\n\t" \
        "ldmia  lr, {r7, r8, r9}\n\t" \
        "add    r12, sp, #48\n\t" \
        "add    lr, r2, #16\n\t" \
        "stmia  r12, {r7, r8, r9}\n\t" \
        "ldmia  lr, {r7, r8}\n\t" \
        "add    lr, r2, #52\n\t" \
        "ldmia  lr, {r9, r10, r11}\n\t" \
        "ldr    r12, [sp, #44]\n\t" \
        "stmia  sp, {r0, r1, r7, r8, r9, r10, r11}\n\t" \
        "1:\n\t" \
        "cmp    r7, r8\n\t" \
        "mov    r2, r7\n\t" \
        "mov    lr, r8\n\t" \
        "movgt  r2, r8\n\t" \
        "movgt  lr, r7\n\t" \
        "movs   r2, r2, asr #16\n\t" \
        "movlt  r2, #0\n\t" \
        "mov    lr, lr, asr #16\n\t" \
        "cmp    lr, r12\n\t" \
        "movgt  lr, r12\n\t" \
        "subs   r12, lr, r2\n\t" \
        "ble    70f\n\t" \
        "add    r0, r0, r2, lsl #1\n\t" \
        "add    r1, r1, r2, lsl #1\n\t" \
        "mla    r7, r4, r2, r9\n\t" \
        "mla    r8, r5, r2, r10\n\t" \
        "mla    r9, r6, r2, r11\n\t" \
        "mov    r2, r12\n\t" \
        "cmp    r2, #4\n\t" \
        "bgt    20f\n\t" \
        "10:\n\t" \
        "ldrh   r10, [r1], #2\n\t" \
        "mov    lr,  r7, asr #14\n\t" \
        "add    r7,  r7, r4\n\t" \
        "cmp    r10, lr\n\t" \
        "bge    11f\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8,  r8, r5\n\t" \
        "add    r9,  r9, r6\n\t" \
        "strh   lr,  [r1, #-2]\n\t" \
        "strh   r11, [r0], #2\n\t" \
        "subs   r2,  r2, #1\n\t" \
        "bne    10b\n\t" \
        "b      70f\n\t" \
        "11:\n\t" \
        "add    r0,  r0, #2\n\t" \
        "add    r8,  r8, r5\n\t" \
        "add    r9,  r9, r6\n\t" \
        "subs   r2,  r2, #1\n\t" \
        "bne    10b\n\t" \
        "b      70f\n\t" \
        "20:\n\t" \
        "tst    r1, #2\n\t" \
        "beq    21f\n\t" \
        "ldrh   r10, [r1], #2\n\t" \
        "mov    lr,  r7, asr #14\n\t" \
        "add    r7,  r7, r4\n\t" \
        "cmp    r10, lr\n\t" \
        "bge    29f\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8,  r8, r5\n\t" \
        "add    r9,  r9, r6\n\t" \
        "strh   lr,  [r1, #-2]\n\t" \
        "strh   r11, [r0], #2\n\t" \
        "sub    r2,  r2, #1\n\t" \
        "b      21f\n\t" \
        "29:\n\t" \
        "add    r0,  r0, #2\n\t" \
        "add    r8,  r8, r5\n\t" \
        "add    r9,  r9, r6\n\t" \
        "sub    r2,  r2, #1\n\t" \
        "21:\n\t" \
        "subs   r2, r2, #2\n\t" \
        "22:\n\t" \
        "ldr    r10, [r1]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "add    r7, r7, r4\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    24f\n\t" \
        "221:\n\t" \
        "mov    r10, r7, asr #14\n\t" \
        "add    r7, r7, r4\n\t" \
        "pkhbt  r10, r12, r10, lsl #16\n\t" \
        "str    r10, [r1], #4\n\t" \
        OFF_ASM \
        "ldrh   r10, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "subs   r2, r2, #2\n\t" \
        "pkhbt  r10, r10, r11, lsl #16\n\t" \
        "str    r10, [r0], #4\n\t" \
        "bge    22b\n\t" \
        "b      28f\n\t" \
        "24:\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r12\n\t" \
        "bge    25f\n\t" \
        "strh   r12, [r1]\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "strh   r11, [r0]\n\t" \
        "ble    26f\n\t" \
        "251:\n\t" \
        "strh   r12, [r1, #2]\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r7, r7, r4\n\t" \
        "add    r8, r8, r5\n\t" \
        "add    r9, r9, r6\n\t" \
        "strh   r11, [r0, #-2]\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    22b\n\t" \
        "b      28f\n\t" \
        "25:\n\t" \
        "mov    r12, r7, asr #14\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "bgt    251b\n\t" \
        "mov    lr,  r1\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "265:\n\t" \
        "add    r1,  r1,  #4\n\t" \
        "subs   r2,  r2,  #2\n\t" \
        "blt    268f\n\t" \
        "ldr    r10, [r1]\n\t" \
        "add    r12, r7,  r4\n\t" \
        "mov    r12, r12, asr #14\n\t" \
        "uxth   r11, r10\n\t" \
        "cmp    r11, r7,  asr #14\n\t" \
        "blt    267f\n\t" \
        "cmp    r12, r10, lsr #16\n\t" \
        "add    r7,  r7,  r4, lsl #1\n\t" \
        "ble    265b\n\t" \
        "sub    r7,  r7,  r4, lsl #1\n\t" \
        "267:\n\t" \
        "sub    r12, r1,  lr\n\t" \
        "add    r0,  r0,  r12\n\t" \
        "mov    r12, r12, lsr #1\n\t" \
        "mla    r8,  r5,  r12, r8\n\t" \
        "mla    r9,  r6,  r12, r9\n\t" \
        "mov    r12, r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r10, #0\n\t" \
        "bne    24b\n\t" \
        "b      221b\n\t" \
        "268:\n\t" \
        "cmn    r2,  #1\n\t" \
        "bne    70f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "cmp    r10, r7,  asr #14\n\t" \
        "bge    70f\n\t" \
        "sub    r12, r1,  lr\n\t" \
        "add    r0,  r0,  r12\n\t" \
        "mov    r12, r12, lsr #1\n\t" \
        "mla    r8,  r5,  r12, r8\n\t" \
        "mla    r9,  r6,  r12, r9\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "b      281f\n\t" \
        "26:\n\t" \
        "add    r0, r0, #4\n\t" \
        "add    r1, r1, #4\n\t" \
        "add    r7, r7, r4\n\t" \
        "add    r8, r8, r5, lsl #1\n\t" \
        "add    r9, r9, r6, lsl #1\n\t" \
        "subs   r2, r2, #2\n\t" \
        "bge    22b\n\t" \
        "28:\n\t" \
        "cmn    r2, #1\n\t" \
        "bne    70f\n\t" \
        "ldrh   r10, [r1]\n\t" \
        "mov    lr,  r7, asr #14\n\t" \
        "cmp    r10, lr\n\t" \
        "bge    70f\n\t" \
        "281:\n\t" \
        OFF_ASM \
        "ldrh   r11, [r3, r11]\n\t" \
        "strh   lr,  [r1]\n\t" \
        "strh   r11, [r0]\n\t" \
        "70:\n\t" \
        "ldr    r12, [sp, #28]\n\t" \
        "add    lr, sp, #36\n\t" \
        "ldmia  lr, {r2, r10, r11}\n\t" \
        "subs   r12, r12, #1\n\t" \
        "ble    80f\n\t" \
        "str    r12, [sp, #28]\n\t" \
        "ldmia  sp, {r0, r1, r7, r8}\n\t" \
        "add    lr, sp, #48\n\t" \
        "add    r0, r0, r11, lsl #1\n\t" \
        "add    r1, r1, r11, lsl #1\n\t" \
        "add    r7, r7, r2\n\t" \
        "add    r8, r8, r10\n\t" \
        "ldmia  lr, {r2, r10, r11}\n\t" \
        "add    lr, sp, #16\n\t" \
        "ldmia  lr, {r9, r12, lr}\n\t" \
        "add    r9,  r9,  r2\n\t" \
        "add    r10, r12, r10\n\t" \
        "add    r11, lr,  r11\n\t" \
        "ldr    r12, [sp, #44]\n\t" \
        "stmia  sp, {r0, r1, r7, r8, r9, r10, r11}\n\t" \
        "b      1b\n\t" \
        "80:\n\t" \
        "ldr    r12, [sp, #32]\n\t" \
        "ldr    r2,  [sp, #60]\n\t" \
        "cmp    r12, #0\n\t" \
        "ble    90f\n\t" \
        "str    r12, [sp, #28]\n\t" \
        "mov    r12, #0\n\t" \
        "str    r12, [sp, #32]\n\t" \
        "ldmia  sp,  {r0, r1, r7, r8, r9, r10, r11}\n\t" \
        "ldr    r8,  [r2, #24]\n\t" \
        "ldr    r12, [r2, #36]\n\t" \
        "ldr    lr,  [sp, #44]\n\t" \
        "ldr    r2,  [sp, #36]\n\t" \
        "str    r12, [sp, #40]\n\t" \
        "add    r0,  r0, lr, lsl #1\n\t" \
        "add    r1,  r1, lr, lsl #1\n\t" \
        "add    r7,  r7, r2\n\t" \
        "add    lr,  sp, #48\n\t" \
        "ldmia  lr,  {r2, r12, lr}\n\t" \
        "add    r9,  r9,  r2\n\t" \
        "add    r10, r10, r12\n\t" \
        "add    r11, r11, lr\n\t" \
        "ldr    r12, [sp, #44]\n\t" \
        "stmia  sp,  {r0, r1, r7, r8, r9, r10, r11}\n\t" \
        "b      1b\n\t" \
        "90:\n\t" \
        "add    sp, sp, #64\n\t" \
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v) \
        : \
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}
#else
#define BL4_DEF_TRI_AFF_ARM(FN, ASM_SYM, OFF_FN, OFF_ASM, HOT_ATTR) \
static BL4_NOIPA void FN(u16* fb16, u16* zb, SceneAffLoopCtx* s) { \
    const u8* const lp8 = s->lp8; \
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid; \
    const int sw = s->sw; \
    const s32 dizx = s->dizx, dizy = s->dizy; \
    const u32 duu = s->duu, dvv = s->dvv, duy32 = s->duy32, dvy32 = s->dvy32; \
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot; \
    s32 xa = s->xa, xb = s->xb, slB = s->slB; \
    u32 izRow = s->izRow, uRow = s->uRow, vRow = s->vRow; \
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) { \
        if (y == ymid) { xb = xbBot; slB = slBC; } \
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa; \
        xa += slAC; xb += slB; \
        int xi0 = xl >> 16, xi1 = xr >> 16; \
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw; \
        if (xi0 < xi1) { \
            const int rowOff = y * sw + xi0; \
            int rem = xi1 - xi0; \
            u16* fp = fb16 + rowOff; \
            u16* zp = zb + rowOff; \
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0); \
            u32 uu = uRow + duu * (u32)xi0; \
            u32 vv = vRow + dvv * (u32)xi0; \
            if (rem <= 4) { \
                for (; rem > 0; --rem, ++fp, ++zp) { \
                    int zq = iz4 >> 14; \
                    if (zq > *zp) { *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); *zp = (u16)zq; } \
                    iz4 += dizx; uu += duu; vv += dvv; \
                } \
            } else { \
                if ((((unsigned long)zp) & 2u) != 0u) { \
                    int zq = iz4 >> 14; \
                    if (zq > *zp) { *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); *zp = (u16)zq; } \
                    iz4 += dizx; uu += duu; vv += dvv; ++fp; ++zp; --rem; \
                } \
                int pairs = rem >> 1; \
                while (pairs-- > 0) { \
                    u32 z2 = *(const u32*)zp; \
                    int zq0 = iz4 >> 14; iz4 += dizx; \
                    int zq1 = iz4 >> 14; iz4 += dizx; \
                    if (z2 == 0u) { \
                        u32 c0 = *(const u16*)(lp8 + OFF_FN(uu, vv)); uu += duu; vv += dvv; \
                        u32 c1 = *(const u16*)(lp8 + OFF_FN(uu, vv)); uu += duu; vv += dvv; \
                        *(u32*)fp = c0 | (c1 << 16); \
                        *(u32*)zp = (u32)(u16)zq0 | ((u32)(u16)zq1 << 16); \
                    } else { \
                        if (zq0 > (int)(z2 & 0xFFFFu)) { fp[0] = *(const u16*)(lp8 + OFF_FN(uu, vv)); zp[0] = (u16)zq0; } \
                        uu += duu; vv += dvv; \
                        if (zq1 > (int)(z2 >> 16))     { fp[1] = *(const u16*)(lp8 + OFF_FN(uu, vv)); zp[1] = (u16)zq1; } \
                        uu += duu; vv += dvv; \
                    } \
                    fp += 2; zp += 2; \
                } \
                if (rem & 1) { \
                    int zq = iz4 >> 14; \
                    if (zq > *zp) { *fp = *(const u16*)(lp8 + OFF_FN(uu, vv)); *zp = (u16)zq; } \
                } \
            } \
        } \
    } \
}
#endif

BL4_DEF_TRI_AFF_ARM(triSceneAff256_ARM,    "bl4_tri_aff256_arm",  tile4x4_off256,  BL4_OFF256_ASM,    BL4_HOT)
BL4_DEF_TRI_AFF_ARM(triSceneAff512_ARM,    "bl4_tri_aff512_arm",  tile4x4_off512,  BL4_OFF512_ASM,    BL4_HOT)
BL4_DEF_TRI_AFF_ARM(triSceneAffLin128_ARM, "bl4_tri_aff128_arm",  lin128_off,      BL4_OFFLIN128_ASM, BL4_HOT)
BL4_DEF_TRI_AFF_ARM(triSceneAffLin64_ARM,  "bl4_tri_aff64_arm",   lin64_off,       BL4_OFFLIN64_ASM,  )
/* Cold-section (.text) whole-tri ARMv6 ASM kernels (v0.43.0): 0 bytes added to .text.hot!
 * Eliminates triSceneAffLoopT<4/5> per-scanline BL across 113-336 tris/fr + accelerates L8 1024x1024! */
BL4_DEF_TRI_AFF_ARM(triSceneAffLin32_ARM,  "bl4_tri_aff32_arm",   lin32_off,       BL4_OFFLIN32_ASM,  )
BL4_DEF_TRI_AFF_ARM(triSceneAffLin16_ARM,  "bl4_tri_aff16_arm",   lin16_off,       BL4_OFFLIN16_ASM,  )
BL4_DEF_TRI_AFF_ARM(triSceneAff1024_ARM,   "bl4_tri_aff1024_arm", tile4x4_off1024, BL4_OFF1024_ASM,   )

static BL4_NOINLINE void triSceneAffLoopGen(BL4Ctx* C, const SceneAffLoopCtx* s) {
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid;
    const int sw = s->sw, lw = s->lw, lh = s->lh, tm = s->texMode;
    const s32 dizx = s->dizx, dizy = s->dizy;
    const u16* const lp16 = (const u16*)s->lp8;
    const u32 duu = s->duu, dvv = s->dvv, duy32 = s->duy32, dvy32 = s->dvy32;
    const u32 maskY = (u32)((1 << lh) - 1) << lw;
    const int shX = 32 - lw, shY = 32 - lh, rshY = 32 - lh - lw;
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot;
    s32 xa = s->xa, xb = s->xb, slB = s->slB;
    u32 izRow = s->izRow, uRow = s->uRow, vRow = s->vRow;
    int pix = 0;
    C->st.trisDrawn++;
    for (int y = ys; y < ye; ++y) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 < xi1) {
            const int rowOff = y * sw + xi0;
            int rem = xi1 - xi0;
            pix += rem;
            u16* fp = C->fb16 + rowOff;
            u16* zp = C->zb + rowOff;
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u32 uu = uRow + duu * (u32)xi0;
            u32 vv = vRow + dvv * (u32)xi0;
            if (tm == 2) {
                if (rem >= 1 && ((((unsigned long)zp) & 2u) != 0u)) {
                    int zq = iz4 >> 14;
                    if (zq > *zp) { *fp = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; *zp = (u16)zq; }
                    iz4 += dizx; uu += duu; vv += dvv; ++fp; ++zp; --rem;
                }
                while (rem >= 2) {
                    u32 z2 = *(const u32*)zp;
                    int zq0 = iz4 >> 14; iz4 += dizx;
                    int zq1 = iz4 >> 14; iz4 += dizx;
                    if (z2 == 0u && zq0 > 0 && zq1 > 0) {
                        u32 c0 = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; uu += duu; vv += dvv;
                        u32 c1 = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; uu += duu; vv += dvv;
                        *(u32*)fp = c0 | (c1 << 16);
                        *(u32*)zp = (u32)(u16)zq0 | ((u32)(u16)zq1 << 16);
                    } else {
                        if (zq0 > (int)(z2 & 0xFFFFu)) { fp[0] = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; zp[0] = (u16)zq0; }
                        uu += duu; vv += dvv;
                        if (zq1 > (int)(z2 >> 16))     { fp[1] = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; zp[1] = (u16)zq1; }
                        uu += duu; vv += dvv;
                    }
                    fp += 2; zp += 2; rem -= 2;
                }
                if (rem) {
                    int zq = iz4 >> 14;
                    if (zq > *zp) { *fp = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; *zp = (u16)zq; }
                }
            } else if (tm == 5) {
                for (u16* fpEnd = fp + rem; fp < fpEnd; ++fp, ++zp) {
                    int zq = iz4 >> 14;
                    if (zq > *zp) { *fp = lp16[tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)]; *zp = (u16)zq; }
                    iz4 += dizx; uu += duu; vv += dvv;
                }
            } else {
                u16 c0 = lp16[0];
                for (u16* fpEnd = fp + rem; fp < fpEnd; ++fp, ++zp) {
                    int zq = iz4 >> 14;
                    if (zq > *zp) { *fp = c0; *zp = (u16)zq; }
                    iz4 += dizx;
                }
            }
        }
        izRow += (u32)dizy; uRow += duy32; vRow += dvy32;
    }
    C->st.pixels += pix;
}

/* Ultra-lean affine RGB565 setup + direct tail dispatch (ZERO per-span BLX calls!) */
static BL4_NOINLINE void rasterSceneAff16(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const BL4STex* T = st->T;
    s32 iz0 = A->iz << 4;
    s32 dizx, dizy, dux, duy, dvx, dvy;
    s32 X0q = A->sx >> 12, Y0q = A->sy >> 12, X1q = B->sx >> 12, Y1q = B->sy >> 12, X2q = D->sx >> 12, Y2q = D->sy >> 12;
    s32 dx1 = X1q - X0q, dx2 = X2q - X0q, dy1 = Y1q - Y0q, dy2 = Y2q - Y0q;
    s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
    s32 du1 = B->u - A->u, du2 = D->u - A->u;
    s32 dv1 = B->v - A->v, dv2 = D->v - A->v;
    if ((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
        (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
        (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u &&
        (u32)(du1 + 262144) < 524288u && (u32)(du2 + 262144) < 524288u &&
        (u32)(dv1 + 262144) < 524288u && (u32)(dv2 + 262144) < 524288u) {
        s32 ar = smulbb(dx1, dy2) - smulbb(dx2, dy1);
        if (ar >= 0) return;
        u32 ua = (u32)(-ar);
        int lz = clz32(ua);
        u32 rq = rcp61f(ua << lz);
        int sh0 = 53 - lz, sh4 = 53 - lz;
        dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
        dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
        dux  = grad32_pos(du2 * dy1 - du1 * dy2, rq, sh4);
        duy  = grad32_pos(du1 * dx2 - du2 * dx1, rq, sh4);
        dvx  = grad32_pos(dv2 * dy1 - dv1 * dy2, rq, sh4);
        dvy  = grad32_pos(dv1 * dx2 - dv2 * dx1, rq, sh4);
    } else {
        s32 g6[6];
        if (!computeSceneAffGrads64(A, B, D, st->area, g6)) return;
        dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
    }
    int lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
    const u8* lp8 = T->lev[lev];
    if (!lp8) return;
    int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
    const int tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
    int texMode = 0;
    if (tiled) texMode = (lw == 8 && lh == 8) ? 3 : ((lw == 9 && lh == 9) ? 4 : ((lw == 10 && lh == 10) ? 9 : 5));
    else if (lw == 7 && lh == 7) texMode = 1;
    else if (lw == 6 && lh == 6) texMode = 6;
    else if (lw == 5 && lh == 5) texMode = 7;
    else if (lw == 4 && lh == 4) texMode = 8;
    else if (lw >= 1 && lh >= 1) texMode = 2;
    const s32 ys = st->ys, ye = st->ye, ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope4((c_->sx - a_->sx) >> 12, (c_->sy - a_->sy) >> 12);
    const s32 slAB = (ys < ymid) ? edgeSlope4((b_->sx - a_->sx) >> 12, (b_->sy - a_->sy) >> 12) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((c_->sx - b_->sx) >> 12, (c_->sy - b_->sy) >> 12) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (a_->sy >> 12);
    const s32 dx4 = 8 - X0q;
    const s32 dy4 = (ys << 4) + 8 - Y0q;
    SceneAffLoopCtx lc;
    const s32 asx = a_->sx + 0x7FFF, bsx = b_->sx + 0x7FFF;
    lc.ys = ys; lc.ye = ye; lc.ymid = ymid; lc.sw = st->sw;
    lc.xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    lc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4)) : 0;
    lc.xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                        : (bsx + (s32)(((s64)((ys << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4));
    lc.slAC = slAC; lc.slB = (ys < ymid) ? slAB : slBC; lc.slBC = slBC;
    lc.dizx = dizx; lc.dizy = dizy;
    lc.duu = (u32)dux << 12; lc.dvv = (u32)dvx << 12;
    lc.duy32 = (u32)duy << 12; lc.dvy32 = (u32)dvy << 12;
    lc.izRow = (u32)iz0 + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
    lc.uRow = ((u32)A->u << 16) + ((((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8);
    lc.vRow = ((u32)A->v << 16) + ((((u32)dx4 * (u32)dvx) + ((u32)dy4 * (u32)dvy)) << 8);
    lc.lp8 = lp8; lc.lw = lw; lc.lh = lh; lc.texMode = texMode;
    const u32 adz = (u32)(dizx < 0 ? -dizx : dizx) + (u32)(dizy < 0 ? -dizy : dizy);
    const int safeZ = (st->izMin >= 2048 && adz < 0x3FFFFFFFu && ((u32)st->izMin << 4) > adz + 32768u);
    if (!safeZ) {
        lc.texMode = tiled ? 5 : ((lw >= 1 && lh >= 1) ? 2 : 0);
        triSceneAffLoopGen(C, &lc);
        return;
    }
    if (texMode == 3)      { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAff256_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 4) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAff512_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 1) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAffLin128_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 6) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAffLin64_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 7) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAffLin32_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 8) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAffLin16_ARM(C->fb16, C->zb, &lc); }
    else if (texMode == 9) { C->st.trisDrawn++; C->st.pixels += (int)((-st->area) >> 33); triSceneAff1024_ARM(C->fb16, C->zb, &lc); }
    else                   triSceneAffLoopGen(C, &lc);
}

/* Cold rare-mip / unsafe-Z tail split out of rasterSceneFastAff16 -> keeps hot L1I footprint tiny (<1.4 KB) & cuts spills! */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) void rasterSceneFastAff16Cold(BL4Ctx* C, SceneAffLoopCtx* lc, int tiled, int safeZ, int estPx) __asm__("bl4_scene_aff_cold");
#endif
static BL4_NOIPA void rasterSceneFastAff16Cold(BL4Ctx* C, SceneAffLoopCtx* lc, int tiled, int safeZ, int estPx) {
    if (!safeZ) {
        lc->texMode = tiled ? 5 : ((lc->lw >= 1 && lc->lh >= 1) ? 2 : 0);
        triSceneAffLoopGen(C, lc);
        return;
    }
    if (lc->texMode == 7)      { C->st.trisDrawn++; C->st.pixels += estPx; triSceneAffLin32_ARM(C->fb16, C->zb, lc); }
    else if (lc->texMode == 8) { C->st.trisDrawn++; C->st.pixels += estPx; triSceneAffLin16_ARM(C->fb16, C->zb, lc); }
    else if (lc->texMode == 9) { C->st.trisDrawn++; C->st.pixels += estPx; triSceneAff1024_ARM(C->fb16, C->zb, lc); }
    else                       triSceneAffLoopGen(C, lc);
}

/* Straight-line 0-local-BL, 0-spill ARMv6ZK opaque RGB565 affine setup (v0.46.0: cuts 712->~315 ins, 183->0 spills, -1.6KB .text.hot!) */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) BL4_HOT void rasterSceneFastAff16(BL4Ctx* C, const TV* A, const TV* B, const TV* D, const BL4STex* T, s32 ar) __asm__("bl4_scene_fast_aff16");
static BL4_NOIPA __attribute__((used)) BL4_HOT void rasterSceneFastAff16(BL4Ctx* C, const TV* A, const TV* B, const TV* D, const BL4STex* T, s32 ar) {
    register u32 r0_v __asm__("r0") = (u32)C;
    register u32 r1_v __asm__("r1") = (u32)A;
    register u32 r2_v __asm__("r2") = (u32)B;
    register u32 r3_v __asm__("r3") = (u32)D;
    register u32 r4_v __asm__("r4") = (u32)T;
    register u32 r5_v __asm__("r5") = (u32)ar;
    register u32 r6_v __asm__("r6") = (u32)&g_asmTabs;
    __asm__ __volatile__(
        "sub    sp,  sp,  #172\n\t"
        "add    lr,  sp,  #100\n\t"
        "stmia  lr,  {r0, r4, r5, r6}\n\t"      /* [sp+100]=C, #104=T, #108=ar, #112=tabs */
        "mov    r4,  r1\n\t"                    /* r4=A */
        "mov    r5,  r2\n\t"                    /* r5=B */
        "mov    r6,  r3\n\t"                    /* r6=D */
        /* X0 / X1 early reject (zero-stall interleaved loads) */
        "ldr    r7,  [r4, #0]\n\t"
        "ldr    r8,  [r5, #0]\n\t"
        "ldr    r9,  [r6, #0]\n\t"
        "mov    r10, r7\n\t"
        "cmp    r8,  r10\n\t"
        "movlt  r10, r8\n\t"
        "cmp    r8,  r7\n\t"
        "movgt  r7,  r8\n\t"
        "cmp    r9,  r10\n\t"
        "movlt  r10, r9\n\t"
        "cmp    r9,  r7\n\t"
        "movgt  r7,  r9\n\t"
        "add    r10, r10, #0x8000\n\t"
        "sub    r10, r10, #1\n\t"
        "asr    r10, r10, #16\n\t"              /* X0 */
        "sub    r7,  r7,  #0x8000\n\t"
        "asr    r7,  r7,  #16\n\t"              /* X1 */
        "cmp    r7,  r10\n\t"
        "blt    99f\n\t"
        "str    r10, [sp, #140]\n\t"            /* X0 */
        "str    r7,  [sp, #144]\n\t"            /* X1 */
        /* Sort a_, b_, c_ by sy */
        "ldr    r7,  [r4, #4]\n\t"
        "ldr    r8,  [r5, #4]\n\t"
        "ldr    r9,  [r6, #4]\n\t"
        "mov    r10, r4\n\t"
        "mov    r11, r5\n\t"
        "mov    r12, r6\n\t"
        "cmp    r8,  r7\n\t"
        "movlt  lr,  r10\n\t"
        "movlt  r10, r11\n\t"
        "movlt  r11, lr\n\t"
        "movlt  lr,  r7\n\t"
        "movlt  r7,  r8\n\t"
        "movlt  r8,  lr\n\t"
        "cmp    r9,  r8\n\t"
        "movlt  lr,  r11\n\t"
        "movlt  r11, r12\n\t"
        "movlt  r12, lr\n\t"
        "movlt  lr,  r8\n\t"
        "movlt  r8,  r9\n\t"
        "movlt  r9,  lr\n\t"
        "cmp    r8,  r7\n\t"
        "movlt  lr,  r10\n\t"
        "movlt  r10, r11\n\t"
        "movlt  r11, lr\n\t"
        "movlt  lr,  r7\n\t"
        "movlt  r7,  r8\n\t"
        "movlt  r8,  lr\n\t"
        "ldr    r2,  [r0, #8]\n\t"              /* sw */
        "ldr    r3,  [r0, #12]\n\t"             /* sh */
        "add    r7,  r7,  #0x8000\n\t"
        "sub    r7,  r7,  #1\n\t"
        "asr    r7,  r7,  #16\n\t"
        "bic    r7,  r7,  r7,  asr #31\n\t"     /* ys = max(0, (a_->sy+0x7FFF)>>16) */
        "add    r9,  r9,  #0x8000\n\t"
        "sub    r9,  r9,  #1\n\t"
        "asr    r9,  r9,  #16\n\t"              /* ye */
        "cmp    r9,  r3\n\t"
        "movgt  r9,  r3\n\t"                    /* ye = min(sh, ye) */
        "cmp    r7,  r9\n\t"
        "bge    99f\n\t"
        "add    r8,  r8,  #0x8000\n\t"
        "sub    r8,  r8,  #1\n\t"
        "asr    r8,  r8,  #16\n\t"              /* ymid */
        "str    r7,  [sp, #24]\n\t"             /* lc.ys */
        "str    r9,  [sp, #28]\n\t"             /* lc.ye */
        "str    r8,  [sp, #32]\n\t"             /* lc.ymid */
        "str    r2,  [sp, #36]\n\t"             /* lc.sw */
        "add    lr,  sp,  #116\n\t"
        "stmia  lr,  {r10, r11, r12}\n\t"       /* [sp+116..124] = a_, b_, c_ */

        /* izMin, izMax, 1x1 early Z-reject, closeup Hi-Z reject (zero-stall loads) */
        "ldr    r10, [r4, #8]\n\t"
        "ldr    r11, [r5, #8]\n\t"
        "ldr    r12, [r6, #8]\n\t"
        "mov    r1,  r10\n\t"
        "cmp    r11, r1\n\t"
        "movlt  r1,  r11\n\t"
        "cmp    r11, r10\n\t"
        "movgt  r10, r11\n\t"
        "cmp    r12, r1\n\t"
        "movlt  r1,  r12\n\t"
        "cmp    r12, r10\n\t"
        "movgt  r10, r12\n\t"
        "mov    r11, r10\n\t"                   /* r11 = izMax */
        "str    r1,  [sp, #128]\n\t"            /* izMin */
        "ldr    r1,  [sp, #140]\n\t"            /* X0 */
        "ldr    r12, [sp, #144]\n\t"            /* X1 */
        "ldr    lr,  [sp, #112]\n\t"            /* tabs (scheduled early) */
        "cmp    r1,  r12\n\t"
        "bne    10f\n\t"
        "add    r10, r7,  #1\n\t"
        "cmp    r10, r9\n\t"
        "bne    10f\n\t"
        "cmp    r1,  #0\n\t"
        "blt    10f\n\t"
        "cmp    r1,  r2\n\t"
        "bge    10f\n\t"
        "ldr    r8,  [r0, #4]\n\t"              /* C->zb */
        "mla    r10, r7,  r2,  r1\n\t"          /* hides ldr r8 latency! */
        "lsl    r10, r10, #1\n\t"
        "ldrh   r8,  [r8, r10]\n\t"
        "mov    r10, r11, asr #10\n\t"          /* hides ldrh r8 latency! */
        "add    r10, r10, #2\n\t"
        "cmp    r10, r8\n\t"
        "ble    99f\n\t"
        "10:\n\t"
        "ldr    lr,  [lr, #12]\n\t"             /* &g_hizValid */
        "orr    r0,  r3,  r2,  lsl #16\n\t"     /* (sw<<16)|sh — fills ldr lr slot! */
        "ldr    lr,  [lr]\n\t"
        "cmp    r0,  lr\n\t"                    /* matches ONLY when g_hizValid == (sw<<16)|sh! */
        "bne    11f\n\t"
        "str    r11, [sp, #0]\n\t"              /* 5th arg: izMax */
        "mov    r0,  r1\n\t"                    /* X0 */
        "mov    r1,  r12\n\t"                   /* X1 */
        "mov    r2,  r7\n\t"                    /* ys */
        "mov    r3,  r9\n\t"                    /* ye */
        "bl     bl4_hiz_occ16\n\t"
        "cmp    r0,  #0\n\t"
        "bne    99f\n\t"

        /* Phase 1: Range checks + numerators + single-split 6-gradient smull (zero-stall interleaved!) */
        "11:\n\t"
        "ldr    r0,  [r4, #0]\n\t"
        "ldr    r1,  [r4, #4]\n\t"
        "ldr    r8,  [r5, #0]\n\t"
        "ldr    r9,  [r6, #0]\n\t"
        "asr    r0,  r0,  #12\n\t"              /* X0q */
        "ldr    r10, [r5, #4]\n\t"
        "ldr    r11, [r6, #4]\n\t"
        "asr    r1,  r1,  #12\n\t"              /* Y0q */
        "rsb    r8,  r0,  r8,  asr #12\n\t"     /* dx1 */
        "rsb    r9,  r0,  r9,  asr #12\n\t"     /* dx2 */
        "rsb    r10, r1,  r10, asr #12\n\t"     /* dy1 */
        "rsb    r11, r1,  r11, asr #12\n\t"     /* dy2 */
        "add    r0,  r8,  #2048\n\t"
        "add    r1,  r9,  #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "add    r1,  r10, #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "add    r1,  r11, #2048\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #4096\n\t"
        "bhs    40f\n\t"
        /* diz1r, diz2r */
        "ldr    r2,  [r4, #8]\n\t"
        "ldr    r12, [r5, #8]\n\t"
        "ldr    lr,  [r6, #8]\n\t"
        "sub    r12, r12, r2\n\t"
        "sub    lr,  lr,  r2\n\t"
        "add    r0,  r12, #0x40000\n\t"
        "add    r1,  lr,  #0x40000\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #0x80000\n\t"
        "bhs    40f\n\t"
        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"
        "mul    r1,  r12, r9\n\t"
        "mul    r2,  lr,  r8\n\t"
        "sub    r1,  r1,  r2\n\t"
        "str    r0,  [sp, #144]\n\t"            /* num_izx */
        "str    r1,  [sp, #148]\n\t"            /* num_izy */
        /* du1, du2 */
        "ldr    r2,  [r4, #12]\n\t"
        "ldr    r12, [r5, #12]\n\t"
        "ldr    lr,  [r6, #12]\n\t"
        "sub    r12, r12, r2\n\t"
        "sub    lr,  lr,  r2\n\t"
        "add    r0,  r12, #0x40000\n\t"
        "add    r1,  lr,  #0x40000\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #0x80000\n\t"
        "bhs    40f\n\t"
        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"
        "mul    r1,  r12, r9\n\t"
        "mul    r2,  lr,  r8\n\t"
        "sub    r1,  r1,  r2\n\t"
        "str    r0,  [sp, #152]\n\t"            /* num_ux */
        "str    r1,  [sp, #156]\n\t"            /* num_uy */
        /* dv1, dv2 */
        "ldr    r2,  [r4, #16]\n\t"
        "ldr    r12, [r5, #16]\n\t"
        "ldr    lr,  [r6, #16]\n\t"
        "sub    r12, r12, r2\n\t"
        "sub    lr,  lr,  r2\n\t"
        "add    r0,  r12, #0x40000\n\t"
        "add    r1,  lr,  #0x40000\n\t"
        "orr    r0,  r0,  r1\n\t"
        "cmp    r0,  #0x80000\n\t"
        "bhs    40f\n\t"
        "mul    r0,  lr,  r10\n\t"
        "mul    r1,  r12, r11\n\t"
        "sub    r0,  r0,  r1\n\t"
        "mul    r1,  r12, r9\n\t"
        "mul    r2,  lr,  r8\n\t"
        "sub    r1,  r1,  r2\n\t"
        "str    r0,  [sp, #160]\n\t"            /* num_vx */
        "str    r1,  [sp, #164]\n\t"            /* num_vy */

        /* rcp61f((-ar) << lz) -> r3=rq, r1=sh0 (zero-stall interleaved!) */
        "ldr    r0,  [sp, #108]\n\t"            /* ar */
        "ldr    r1,  [sp, #112]\n\t"            /* tabs */
        "rsb    r0,  r0,  #0\n\t"               /* ua */
        "ldr    r1,  [r1, #0]\n\t"              /* g_rcpTabF */
        "clz    r2,  r0\n\t"                    /* r2 = lz */
        "mov    r0,  r0,  lsl r2\n\t"           /* d */
        "mov    r3,  r0,  lsr #23\n\t"
        "sub    r3,  r3,  #256\n\t"
        "ldr    r3,  [r1, r3, lsl #2]\n\t"      /* r */
        "add    r1,  sp,  #144\n\t"             /* fills ldr->umull delay! */
        "umull  r12, lr,  r0,  r3\n\t"
        "rsbs   r12, r12, #0\n\t"
        "rsc    lr,  lr,  #0x40000000\n\t"
        "mov    r0,  r12, lsr #31\n\t"
        "orr    r0,  r0,  lr,  lsl #1\n\t"
        "umull  r12, lr,  r3,  r0\n\t"
        "rsb    r0,  r2,  #53\n\t"              /* sh0 */
        "mov    r3,  r12, lsr #30\n\t"
        "orr    r3,  r3,  lr,  lsl #2\n\t"      /* r3 = rq */

        /* Load all 6 numerators into r7..r12 & single split on sh0 = 53 - lz >= 32! */
        "ldmia  r1,  {r7, r8, r9, r10, r11, r12}\n\t"
        "mov    r1,  r0\n\t"                    /* sh0 (fills ldmia slot!) */
        "subs   r2,  r1,  #32\n\t"              /* sh0 - 32 */
        "blt    14f\n\t"
        "smull  r0,  lr,  r7,  r3\n\t"
        "asr    r7,  lr,  r2\n\t"               /* dizx */
        "smull  r0,  lr,  r8,  r3\n\t"
        "asr    r8,  lr,  r2\n\t"               /* dizy */
        "smull  r0,  lr,  r9,  r3\n\t"
        "asr    r9,  lr,  r2\n\t"               /* dux */
        "smull  r0,  lr,  r10, r3\n\t"
        "asr    r10, lr,  r2\n\t"               /* duy */
        "smull  r0,  lr,  r11, r3\n\t"
        "asr    r11, lr,  r2\n\t"               /* dvx */
        "smull  r0,  lr,  r12, r3\n\t"
        "asr    r12, lr,  r2\n\t"               /* dvy */
        "b      41f\n\t"

        "14:\n\t"
        "rsb    r2,  r1,  #32\n\t"              /* rsh = 32 - sh0 */
        "smull  r0,  lr,  r7,  r3\n\t"
        "lsr    r7,  r0,  r1\n\t"
        "orr    r7,  r7,  lr,  lsl r2\n\t"
        "smull  r0,  lr,  r8,  r3\n\t"
        "lsr    r8,  r0,  r1\n\t"
        "orr    r8,  r8,  lr,  lsl r2\n\t"
        "smull  r0,  lr,  r9,  r3\n\t"
        "lsr    r9,  r0,  r1\n\t"
        "orr    r9,  r9,  lr,  lsl r2\n\t"
        "smull  r0,  lr,  r10, r3\n\t"
        "lsr    r10, r0,  r1\n\t"
        "orr    r10, r10, lr,  lsl r2\n\t"
        "smull  r0,  lr,  r11, r3\n\t"
        "lsr    r11, r0,  r1\n\t"
        "orr    r11, r11, lr,  lsl r2\n\t"
        "smull  r0,  lr,  r12, r3\n\t"
        "lsr    r12, r0,  r1\n\t"
        "orr    r12, r12, lr,  lsl r2\n\t"
        "b      41f\n\t"

        "40:\n\t"
        "add    lr,  sp,  #144\n\t"
        "str    lr,  [sp, #0]\n\t"              /* 5th arg: out = g6 */
        "mov    r0,  r4\n\t"
        "mov    r1,  r5\n\t"
        "mov    r2,  r6\n\t"
        "ldr    r3,  [sp, #108]\n\t"            /* ar */
        "bl     bl4_scene_aff_grads64_ar32\n\t"
        "cmp    r0,  #0\n\t"
        "beq    99f\n\t"
        "add    lr,  sp,  #144\n\t"
        "ldmia  lr,  {r7, r8, r9, r10, r11, r12}\n\t"

        /* Shared merge: r4=A, r7..r12 = dizx, dizy, dux, duy, dvx, dvy; r0..r3, r5, r6, lr FREE! */
        "41:\n\t"
        "ldr    r5,  [sp, #104]\n\t"            /* T */
        "ldr    r3,  [sp, #112]\n\t"            /* tabs (interleaved!) */
        "ldr    r0,  [r5, #12]\n\t"             /* T->lw */
        "ldr    r1,  [r5, #16]\n\t"             /* T->lh */
        "ldr    r3,  [r3, #8]\n\t"              /* g_lodMul (fills r0/r1 slots!) */
        "rsb    r0,  r0,  #10\n\t"
        "rsb    r1,  r1,  #10\n\t"
        "bic    r0,  r0,  r0,  asr #31\n\t"     /* shU */
        "bic    r1,  r1,  r1,  asr #31\n\t"     /* shV */
        "cmp    r9,  #0\n\t"
        "rsblt  r2,  r9,  #0\n\t"
        "movge  r2,  r9\n\t"
        "lsr    r2,  r2,  r0\n\t"               /* tx_x */
        "cmp    r11, #0\n\t"
        "rsblt  lr,  r11, #0\n\t"
        "movge  lr,  r11\n\t"
        "lsr    lr,  lr,  r1\n\t"               /* ty_x */
        "cmp    r2,  lr\n\t"
        "addhi  r2,  r2,  lr,  lsr #1\n\t"
        "addls  r2,  lr,  r2,  lsr #1\n\t"      /* mx */
        "cmp    r10, #0\n\t"
        "rsblt  lr,  r10, #0\n\t"
        "movge  lr,  r10\n\t"
        "lsr    lr,  lr,  r0\n\t"               /* tx_y */
        "cmp    r12, #0\n\t"
        "rsblt  r6,  r12, #0\n\t"
        "movge  r6,  r12\n\t"
        "lsr    r6,  r6,  r1\n\t"               /* ty_y */
        "ldr    r0,  [sp, #100]\n\t"            /* C (scheduled early!) */
        "cmp    lr,  r6\n\t"
        "addhi  lr,  lr,  r6,  lsr #1\n\t"
        "addls  lr,  r6,  lr,  lsr #1\n\t"      /* my */
        "ldr    r0,  [r0, #136]\n\t"            /* C->lodBias */
        "cmp    lr,  r2\n\t"
        "movhi  r2,  lr\n\t"                    /* dm */
        "cmp    r2,  #0x01000000\n\t"
        "movhs  r2,  #0x01000000\n\t"
        "subhs  r2,  r2,  #1\n\t"
        "add    r0,  r0,  #8\n\t"
        "asr    r1,  r0,  #4\n\t"               /* lsh */
        "and    r0,  r0,  #15\n\t"              /* lf */
        "ldrb   r0,  [r3, r0]\n\t"
        "ldr    r6,  [r5, #8]\n\t"              /* T->nlev (fills ldrb->mul slot!) */
        "mul    r2,  r0,  r2\n\t"               /* dms */
        "sub    r6,  r6,  #1\n\t"               /* T->nlev - 1 (overlaps mul!) */
        "cmp    r2,  #0\n\t"
        "clzne  r0,  r2\n\t"
        "rsbne  r0,  r0,  #14\n\t"
        "mvneq  r0,  #16\n\t"
        "add    r0,  r0,  r1\n\t"               /* lev */
        "bic    r0,  r0,  r0,  asr #31\n\t"
        "cmp    r0,  r6\n\t"
        "movgt  r0,  r6\n\t"
        "add    r1,  r5,  #24\n\t"              /* T->lev */
        "ldr    r2,  [r1, r0, lsl #2]\n\t"      /* lp8 */
        "ldr    r1,  [r5, #12]\n\t"             /* T->lw (fills ldr r2 slot!) */
        "ldr    r6,  [r5, #16]\n\t"             /* T->lh */
        "cmp    r2,  #0\n\t"
        "beq    99f\n\t"
        "str    r2,  [sp, #8]\n\t"              /* lc.lp8 */
        "sub    r1,  r1,  r0\n\t"
        "sub    r2,  r6,  r0\n\t"
        "bic    r1,  r1,  r1,  asr #31\n\t"     /* lw */
        "bic    r2,  r2,  r2,  asr #31\n\t"     /* lh */
        "str    r1,  [sp, #88]\n\t"             /* lc.lw */
        "str    r2,  [sp, #92]\n\t"             /* lc.lh */
        "mov    r3,  #0\n\t"                    /* tiled */
        "cmp    r1,  #2\n\t"
        "cmpge  r2,  #2\n\t"
        "blt    42f\n\t"
        "ldr    r6,  [r5, #20]\n\t"             /* T->flags */
        "tst    r6,  #16\n\t"
        "beq    415f\n\t"
        "cmp    r1,  #7\n\t"
        "cmple  r2,  #7\n\t"
        "ble    42f\n\t"
        "415:\n\t"
        "mov    r3,  #1\n\t"
        "42:\n\t"
        "str    r3,  [sp, #132]\n\t"            /* tiled */
        "mov    r0,  #0\n\t"                    /* texMode */
        "cmp    r3,  #0\n\t"
        "beq    43f\n\t"
        "mov    r0,  #5\n\t"
        "cmp    r1,  r2\n\t"
        "bne    44f\n\t"
        "cmp    r1,  #9\n\t"
        "moveq  r0,  #4\n\t"
        "cmp    r1,  #8\n\t"
        "moveq  r0,  #3\n\t"
        "cmp    r1,  #10\n\t"
        "moveq  r0,  #9\n\t"
        "b      44f\n\t"
        "43:\n\t"
        "cmp    r1,  #1\n\t"
        "cmpge  r2,  #1\n\t"
        "movge  r0,  #2\n\t"
        "cmp    r1,  r2\n\t"
        "bne    44f\n\t"
        "cmp    r1,  #7\n\t"
        "moveq  r0,  #1\n\t"
        "cmp    r1,  #6\n\t"
        "moveq  r0,  #6\n\t"
        "cmp    r1,  #5\n\t"
        "moveq  r0,  #7\n\t"
        "cmp    r1,  #4\n\t"
        "moveq  r0,  #8\n\t"
        "44:\n\t"
        "str    r0,  [sp, #96]\n\t"             /* lc.texMode */

        /* Store grads, compute izRow/uRow/vRow & safeZ */
        "str    r7,  [sp, #12]\n\t"             /* lc.dizx */
        "lsl    r0,  r9,  #12\n\t"
        "lsl    r1,  r11, #12\n\t"
        "str    r0,  [sp, #16]\n\t"             /* lc.duu */
        "str    r1,  [sp, #20]\n\t"             /* lc.dvv */
        "str    r8,  [sp, #64]\n\t"             /* lc.dizy */
        "lsl    r0,  r10, #12\n\t"
        "lsl    r1,  r12, #12\n\t"
        "str    r0,  [sp, #68]\n\t"             /* lc.duy32 */
        "str    r1,  [sp, #72]\n\t"             /* lc.dvy32 */
        "ldr    r0,  [r4, #0]\n\t"
        "ldr    r1,  [r4, #4]\n\t"
        "ldr    r2,  [sp, #24]\n\t"             /* ys */
        "mov    r3,  #8\n\t"
        "sub    r0,  r3,  r0,  asr #12\n\t"     /* dx4 = 8 - (A->sx >> 12) */
        "lsl    r2,  r2,  #4\n\t"
        "add    r2,  r2,  #8\n\t"
        "sub    r1,  r2,  r1,  asr #12\n\t"     /* dy4 = (ys<<4)+8 - (A->sy >> 12) */
        "smull  r2,  r3,  r0,  r7\n\t"
        "ldr    r5,  [r4, #8]\n\t"              /* A->iz (scheduled early!) */
        "mov    r2,  r2,  lsr #4\n\t"
        "orr    r2,  r2,  r3,  lsl #28\n\t"
        "smull  r3,  lr,  r1,  r8\n\t"
        "ldr    r6,  [r4, #12]\n\t"             /* A->u */
        "mov    r3,  r3,  lsr #4\n\t"
        "orr    r3,  r3,  lr,  lsl #28\n\t"
        "add    r2,  r2,  r3\n\t"
        "add    r2,  r2,  r5,  lsl #4\n\t"      /* lc.izRow */
        "mul    r3,  r0,  r9\n\t"
        "mla    r3,  r1,  r10, r3\n\t"
        "ldr    r5,  [r4, #16]\n\t"             /* A->v */
        "lsl    r6,  r6,  #16\n\t"
        "add    r3,  r6,  r3,  lsl #8\n\t"      /* lc.uRow */
        "mul    r0,  r0,  r11\n\t"
        "mla    r0,  r1,  r12, r0\n\t"
        "lsl    r5,  r5,  #16\n\t"
        "add    r12, r5,  r0,  lsl #8\n\t"      /* lc.vRow */
        "add    lr,  sp,  #76\n\t"
        "stmia  lr,  {r2, r3, r12}\n\t"

        /* safeZ */
        "mov    r0,  #0\n\t"
        "ldr    r1,  [sp, #128]\n\t"            /* izMin */
        "cmp    r1,  #2048\n\t"
        "blt    46f\n\t"
        "cmp    r7,  #0\n\t"
        "rsblt  r2,  r7,  #0\n\t"
        "movge  r2,  r7\n\t"
        "cmp    r8,  #0\n\t"
        "rsblt  r3,  r8,  #0\n\t"
        "movge  r3,  r8\n\t"
        "add    r2,  r2,  r3\n\t"               /* adz */
        "mvn    r3,  #0xC0000000\n\t"           /* 0x3FFFFFFF */
        "cmp    r2,  r3\n\t"
        "bhs    46f\n\t"
        "add    r2,  r2,  #32768\n\t"
        "lsl    r1,  r1,  #4\n\t"
        "cmp    r1,  r2\n\t"
        "movhi  r0,  #1\n\t"
        "46:\n\t"
        "str    r0,  [sp, #136]\n\t"            /* safeZ */

        /* Phase 2: Edge slopes (straight-line, 0 local BL, zero-stall!) */
        "add    lr,  sp,  #116\n\t"
        "ldmia  lr,  {r4, r5, r6}\n\t"          /* a_, b_, c_ */
        "add    lr,  sp,  #24\n\t"
        "ldmia  lr,  {r7, r8, r9}\n\t"          /* ys, ye, ymid */
        "ldr    lr,  [sp, #112]\n\t"
        "lsl    r11, r7,  #4\n\t"               /* fills ldr lr slot! */
        "ldr    r10, [lr, #4]\n\t"              /* g_rcp4 */
        "ldr    r1,  [r4, #4]\n\t"              /* a_->sy */
        "ldr    r0,  [r6, #0]\n\t"              /* c_->sx */
        "ldr    r2,  [r4, #0]\n\t"              /* a_->sx */
        "add    r11, r11, #8\n\t"
        "sub    r11, r11, r1,  asr #12\n\t"     /* r11 = dyTopA4 */
        /* slAC */
        "ldr    r3,  [r6, #4]\n\t"              /* c_->sy */
        "sub    r0,  r0,  r2\n\t"
        "asr    r0,  r0,  #12\n\t"
        "sub    r1,  r3,  r1\n\t"
        "asr    r1,  r1,  #12\n\t"
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrle  r2,  [r4, #0]\n\t"
        "ble    51f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    50f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldr    r2,  [r4, #0]\n\t"
        "b      51f\n\t"
        "50:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldr    r2,  [r4, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "51:\n\t"
        "str    r0,  [sp, #52]\n\t"             /* lc.slAC */
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* asx */
        "smull  r12, lr,  r11, r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "str    r2,  [sp, #40]\n\t"             /* lc.xa */

        "cmp    r7,  r9\n\t"
        "bge    54f\n\t"
        /* ys < ymid: slAB -> lc.slB, lc.xb */
        "ldr    r0,  [r5, #0]\n\t"
        "ldr    r2,  [r4, #0]\n\t"
        "ldr    r1,  [r5, #4]\n\t"
        "ldr    r3,  [r4, #4]\n\t"
        "sub    r0,  r0,  r2\n\t"
        "asr    r0,  r0,  #12\n\t"
        "sub    r1,  r1,  r3\n\t"
        "asr    r1,  r1,  #12\n\t"
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrle  r2,  [r4, #0]\n\t"
        "ble    53f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    52f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldr    r2,  [r4, #0]\n\t"
        "b      53f\n\t"
        "52:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldr    r2,  [r4, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "53:\n\t"
        "str    r0,  [sp, #56]\n\t"             /* lc.slB = slAB */
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* asx */
        "smull  r12, lr,  r11, r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "str    r2,  [sp, #44]\n\t"             /* lc.xb */
        "cmp    r8,  r9\n\t"
        "ble    58f\n\t"
        /* Shared slBC (runs whenever ye > ymid, incl. ys >= ymid!) */
        "54:\n\t"
        "ldr    r0,  [r6, #0]\n\t"
        "ldr    r2,  [r5, #0]\n\t"
        "ldr    r1,  [r6, #4]\n\t"
        "ldr    r3,  [r5, #4]\n\t"
        "sub    r0,  r0,  r2\n\t"
        "asr    r0,  r0,  #12\n\t"
        "sub    r1,  r1,  r3\n\t"
        "asr    r1,  r1,  #12\n\t"
        "cmp    r1,  #0\n\t"
        "movle  r0,  #0\n\t"
        "ldrle  r2,  [r5, #0]\n\t"
        "ble    56f\n\t"
        "cmp    r1,  #512\n\t"
        "blt    55f\n\t"
        "bl     bl4_edge_slope4_big\n\t"
        "ldr    r2,  [r5, #0]\n\t"
        "b      56f\n\t"
        "55:\n\t"
        "ldr    r3,  [r10, r1, lsl #2]\n\t"
        "ldr    r2,  [r5, #0]\n\t"              /* fills ldr->smull slot! */
        "smull  r12, lr,  r0,  r3\n\t"
        "mov    r0,  r12, lsr #14\n\t"
        "orr    r0,  r0,  lr,  lsl #18\n\t"
        "56:\n\t"
        "str    r0,  [sp, #60]\n\t"             /* lc.slBC */
        "ldr    r1,  [r5, #4]\n\t"
        "add    r2,  r2,  #0x8000\n\t"
        "sub    r2,  r2,  #1\n\t"               /* bsx */
        "cmp    r7,  r9\n\t"
        "movlt  r3,  r9\n\t"
        "movge  r3,  r7\n\t"
        "lsl    r3,  r3,  #4\n\t"
        "add    r3,  r3,  #8\n\t"
        "sub    r3,  r3,  r1,  asr #12\n\t"
        "smull  r12, lr,  r3,  r0\n\t"
        "mov    r12, r12, lsr #4\n\t"
        "orr    r12, r12, lr,  lsl #28\n\t"
        "add    r2,  r2,  r12\n\t"
        "cmp    r7,  r9\n\t"
        "strlt  r2,  [sp, #48]\n\t"             /* ys < ymid -> lc.xbBot */
        "blt    65f\n\t"
        "str    r0,  [sp, #56]\n\t"             /* ys >= ymid -> lc.slB = slBC */
        "str    r2,  [sp, #44]\n\t"             /* lc.xb */
        "movne  r2,  #0\n\t"
        "str    r2,  [sp, #48]\n\t"             /* lc.xbBot = (ys == ymid) ? xb : 0 */
        "b      65f\n\t"
        "58:\n\t"
        "mov    r0,  #0\n\t"
        "str    r0,  [sp, #48]\n\t"
        "str    r0,  [sp, #60]\n\t"

        /* Dispatch: 512 FIRST, then 256, 128, 64, else cold (shared stats/arg setup -> -96B .text.hot!) */
        "65:\n\t"
        "ldr    r4,  [sp, #100]\n\t"            /* C */
        "ldr    r5,  [sp, #108]\n\t"            /* ar */
        "ldr    r6,  [sp, #136]\n\t"            /* safeZ */
        "ldr    r7,  [sp, #96]\n\t"             /* texMode */
        "cmp    r6,  #0\n\t"
        "beq    70f\n\t"
        "mov    r0,  #1\n\t"
        "mov    r0,  r0,  lsl r7\n\t"
        "tst    r0,  #0x5A\n\t"                 /* (1<<1)|(1<<3)|(1<<4)|(1<<6) = 2+8+16+64 = 90 = 0x5A! */
        "beq    70f\n\t"
        "ldr    r0,  [r4, #124]\n\t"
        "ldr    r1,  [r4, #128]\n\t"
        "rsb    r2,  r5,  #0\n\t"
        "add    r0,  r0,  #1\n\t"
        "add    r1,  r1,  r2,  asr #9\n\t"
        "str    r0,  [r4, #124]\n\t"
        "str    r1,  [r4, #128]\n\t"
        "ldr    r0,  [r4, #160]\n\t"
        "ldr    r1,  [r4, #4]\n\t"
        "add    r2,  sp,  #8\n\t"
        "cmp    r7,  #4\n\t"
        "bne    66f\n\t"
        "bl     bl4_tri_aff512_arm\n\t"
        "b      99f\n\t"
        "66:\n\t"
        "cmp    r7,  #3\n\t"
        "bne    67f\n\t"
        "bl     bl4_tri_aff256_arm\n\t"
        "b      99f\n\t"
        "67:\n\t"
        "cmp    r7,  #1\n\t"
        "bne    68f\n\t"
        "bl     bl4_tri_aff128_arm\n\t"
        "b      99f\n\t"
        "68:\n\t"
        "bl     bl4_tri_aff64_arm\n\t"
        "b      99f\n\t"
        "70:\n\t"
        "rsb    r0,  r5,  #0\n\t"
        "asr    r0,  r0,  #9\n\t"
        "str    r0,  [sp, #0]\n\t"              /* 5th arg: estPx */
        "mov    r0,  r4\n\t"                    /* C */
        "add    r1,  sp,  #8\n\t"               /* &lc */
        "ldr    r2,  [sp, #132]\n\t"            /* tiled */
        "mov    r3,  r6\n\t"                    /* safeZ */
        "bl     bl4_scene_aff_cold\n\t"
        "99:\n\t"
        "add    sp,  sp,  #172\n\t"
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v), "+r"(r3_v), "+r"(r4_v), "+r"(r5_v), "+r"(r6_v)
        :
        : "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#else
static BL4_NOINLINE BL4_HOT void rasterSceneFastAff16(BL4Ctx* C, const TV* A, const TV* B, const TV* D, const BL4STex* T, s32 ar) {
    const int sw = C->w, sh = C->h;
    s32 minx = A->sx, maxx = A->sx;
    if (B->sx < minx) minx = B->sx; else if (B->sx > maxx) maxx = B->sx;
    if (D->sx < minx) minx = D->sx; else if (D->sx > maxx) maxx = D->sx;
    const int X0 = (minx + 0x7FFF) >> 16, X1 = (maxx - 0x8000) >> 16;
    if (X1 < X0) return;
    const TV *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy < a_->sy) { tmp = a_; a_ = b_; b_ = tmp; }
    if (c_->sy < b_->sy) { tmp = b_; b_ = c_; c_ = tmp; }
    if (b_->sy < a_->sy) { tmp = a_; a_ = b_; b_ = tmp; }
    s32 ys = (a_->sy + 0x7FFF) >> 16, ye = (c_->sy + 0x7FFF) >> 16;
    if (ys < 0) ys = 0; if (ye > sh) ye = sh;
    if (ys >= ye) return;
    s32 izMin = A->iz < B->iz ? A->iz : B->iz; if (D->iz < izMin) izMin = D->iz;
    s32 izMax = A->iz > B->iz ? A->iz : B->iz; if (D->iz > izMax) izMax = D->iz;
    if (X0 == X1 && ys + 1 == ye && X0 >= 0 && X0 < sw && ((izMax >> 10) + 2) <= C->zb[ys * sw + X0]) return;
    if (__builtin_expect(g_hizValid == ((sw << 16) | sh), 0) && hizOccluded16(X0, X1, ys, ye, izMax)) return;

    SceneAffLoopCtx lc;
    lc.ys = ys; lc.ye = ye; lc.sw = sw;
    int tiled = 0, safeZ = 0, texMode = 0;
    {
        /* Phase 1: Gradients, mip level, and row-start values -> write directly into lc so ZERO grad regs survive into Phase 2! */
        s32 dizx, dizy, dux, duy, dvx, dvy;
        const s32 X0q = A->sx >> 12, Y0q = A->sy >> 12;
        const s32 dx1 = (B->sx >> 12) - X0q, dx2 = (D->sx >> 12) - X0q;
        const s32 dy1 = (B->sy >> 12) - Y0q, dy2 = (D->sy >> 12) - Y0q;
        const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
        const s32 du1 = B->u - A->u, du2 = D->u - A->u;
        const s32 dv1 = B->v - A->v, dv2 = D->v - A->v;
        if (__builtin_expect((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
            (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
            (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u &&
            (u32)(du1 + 262144) < 524288u && (u32)(du2 + 262144) < 524288u &&
            (u32)(dv1 + 262144) < 524288u && (u32)(dv2 + 262144) < 524288u, 1)) {
            const u32 ua = (u32)(-ar);
            const int lz = clz32(ua);
            const u32 rq = rcp61f(ua << lz);
            const int sh0 = 53 - lz;
            dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
            dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
            dux  = grad32_pos(du2 * dy1 - du1 * dy2, rq, sh0);
            duy  = grad32_pos(du1 * dx2 - du2 * dx1, rq, sh0);
            dvx  = grad32_pos(dv2 * dy1 - dv1 * dy2, rq, sh0);
            dvy  = grad32_pos(dv1 * dx2 - dv2 * dx1, rq, sh0);
        } else {
            s32 g6[6];
            if (!computeSceneAffGrads64(A, B, D, ((s64)ar) << 24, g6)) return;
            dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
        }
        const int lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
        const u8* lp8 = T->lev[lev];
        if (!lp8) return;
        int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
        tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
        if (tiled) texMode = (lw == 8 && lh == 8) ? 3 : ((lw == 9 && lh == 9) ? 4 : ((lw == 10 && lh == 10) ? 9 : 5));
        else if (lw == 7 && lh == 7) texMode = 1;
        else if (lw == 6 && lh == 6) texMode = 6;
        else if (lw == 5 && lh == 5) texMode = 7;
        else if (lw == 4 && lh == 4) texMode = 8;
        else if (lw >= 1 && lh >= 1) texMode = 2;
        const s32 dx4 = 8 - X0q, dy4 = (ys << 4) + 8 - Y0q;
        lc.dizx = dizx; lc.dizy = dizy;
        lc.duu = (u32)dux << 12; lc.dvv = (u32)dvx << 12;
        lc.duy32 = (u32)duy << 12; lc.dvy32 = (u32)dvy << 12;
        lc.izRow = (u32)(A->iz << 4) + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
        lc.uRow = ((u32)A->u << 16) + ((((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8);
        lc.vRow = ((u32)A->v << 16) + ((((u32)dx4 * (u32)dvx) + ((u32)dy4 * (u32)dvy)) << 8);
        lc.lp8 = lp8; lc.lw = lw; lc.lh = lh; lc.texMode = texMode;
        const u32 adz = (u32)(dizx < 0 ? -dizx : dizx) + (u32)(dizy < 0 ? -dizy : dizy);
        safeZ = (izMin >= 2048 && adz < 0x3FFFFFFFu && ((u32)izMin << 4) > adz + 32768u);
    }
    /* Phase 2: Edge slopes with ALL gradient registers freed! */
    const s32 ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope4((c_->sx - a_->sx) >> 12, (c_->sy - a_->sy) >> 12);
    const s32 slAB = (ys < ymid) ? edgeSlope4((b_->sx - a_->sx) >> 12, (b_->sy - a_->sy) >> 12) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((c_->sx - b_->sx) >> 12, (c_->sy - b_->sy) >> 12) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (a_->sy >> 12);
    const s32 asx = a_->sx + 0x7FFF, bsx = b_->sx + 0x7FFF;
    lc.ymid = ymid;
    lc.xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    lc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4)) : 0;
    lc.xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                        : (bsx + (s32)(((s64)((ys << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4));
    lc.slAC = slAC; lc.slB = (ys < ymid) ? slAB : slBC; lc.slBC = slBC;

    if (__builtin_expect(safeZ && (((1u << texMode) & ((1u << 3) | (1u << 4) | (1u << 1) | (1u << 6))) != 0u), 1)) {
        C->st.trisDrawn++; C->st.pixels += (int)((-ar) >> 9);
        if (__builtin_expect(texMode == 4, 1)) triSceneAff512_ARM(C->fb16, C->zb, &lc);
        else if (texMode == 3)                 triSceneAff256_ARM(C->fb16, C->zb, &lc);
        else if (texMode == 1)                 triSceneAffLin128_ARM(C->fb16, C->zb, &lc);
        else                                   triSceneAffLin64_ARM(C->fb16, C->zb, &lc);
        return;
    }
    rasterSceneFastAff16Cold(C, &lc, tiled, safeZ, (int)((-ar) >> 9));
}
#endif

/* Split cold path for skybox (nodepthw, keeps 16-px Z-skip) & animated color-modulated lanterns (sMod) -> keeps rasterSceneAff16 tiny & 0-spill! */
static BL4_NOINLINE void rasterSceneAff16Special(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const s32 ys = st->ys, ye = st->ye;
    const BL4STex* T = st->T;
    const int nodepthw = st->nodepthw, sw = st->sw;
    s64 x0 = A->sx, y0 = A->sy;
    s32 iz0 = A->iz << 4;
    s32 dizx = 0, dizy = 0, dux, duy, dvx, dvy;
    s32 X0q = A->sx >> 12, Y0q = A->sy >> 12, X1q = B->sx >> 12, Y1q = B->sy >> 12, X2q = D->sx >> 12, Y2q = D->sy >> 12;
    s32 dx1 = X1q - X0q, dx2 = X2q - X0q, dy1 = Y1q - Y0q, dy2 = Y2q - Y0q;
    if ((u32)(dx1 + 8192) < 16384u && (u32)(dx2 + 8192) < 16384u &&
        (u32)(dy1 + 8192) < 16384u && (u32)(dy2 + 8192) < 16384u) {
        s32 ar = dx1 * dy2 - dx2 * dy1;
        if (ar >= 0) return;
        u32 ua = (u32)(-ar);
        int lz = clz32(ua);
        u32 rq = rcp61f(ua << lz);
        int sh0 = 57 - lz, sh4 = 53 - lz;
        if (!nodepthw) {
            s32 diz1 = (B->iz << 4) - iz0, diz2 = (D->iz << 4) - iz0;
            dizx = grad32_aff((s64)diz1 * dy2 - (s64)diz2 * dy1, rq, sh0);
            dizy = grad32_aff((s64)diz2 * dx1 - (s64)diz1 * dx2, rq, sh0);
        }
        s32 du1 = B->u - A->u, du2 = D->u - A->u;
        s32 dv1 = B->v - A->v, dv2 = D->v - A->v;
        dux = grad32_aff((s64)du1 * dy2 - (s64)du2 * dy1, rq, sh4);
        duy = grad32_aff((s64)du2 * dx1 - (s64)du1 * dx2, rq, sh4);
        dvx = grad32_aff((s64)dv1 * dy2 - (s64)dv2 * dy1, rq, sh4);
        dvy = grad32_aff((s64)dv2 * dx1 - (s64)dv1 * dx2, rq, sh4);
    } else {
        u64 a = (u64)(-st->area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
        if (an < (1u << 29)) return;
        u32 recip = rcp61f((u32)(an << 2));
        s64 ay = (s64)D->sy - y0, by = (s64)B->sy - y0, ax = (s64)B->sx - x0, bx = (s64)D->sx - x0;
        if (!nodepthw) {
            s64 diz1 = (s64)(B->iz << 4) - iz0, diz2 = (s64)(D->iz << 4) - iz0;
            dizx = gradq(diz1 * ay - diz2 * by, recip, k, 0, 1);
            dizy = gradq(diz2 * ax - diz1 * bx, recip, k, 0, 1);
        }
        s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u;
        s64 dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
        dux = gradq(du1 * ay - du2 * by, recip, k, 4, 1);
        duy = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
        dvx = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1);
        dvy = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
    }
    int lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
    const u8* lp8 = T->lev[lev];
    if (!lp8) return;
    const u16* lp16 = (const u16*)lp8;
    int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
    const int tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
    const int shX = 32 - lw, shY = 32 - lh;
    const int rshY = 32 - lh - lw;
    const u32 maskY = (u32)((1 << lh) - 1) << lw;
    const u32 duu = (u32)dux << 12, dvv = (u32)dvx << 12;
    const u32 duy32 = (u32)duy << 12, dvy32 = (u32)dvy << 12;
    const s32 sRB = ((C->sB & 0xFFFF) << 16) | (C->sR & 0xFFFF);
    const s32 sG = C->sG;
    int texMode = 0;
    if (tiled) texMode = (lw == 8 && lh == 8) ? 3 : ((lw == 9 && lh == 9) ? 4 : 5);
    else if (lw == 7 && lh == 7) texMode = 1;
    else if (lw == 6 && lh == 6) texMode = 6;
    else if (lw >= 1 && lh >= 1) texMode = 2;
    s32 ymid = (b_->sy + 0x7FFF) >> 16;
    s32 slAC = (c_->sy != a_->sy) ? ratio16(c_->sx - a_->sx, c_->sy - a_->sy) : 0;
    s32 slAB = (ys < ymid && b_->sy != a_->sy) ? ratio16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    s32 slBC = (ye > ymid && c_->sy != b_->sy) ? ratio16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    s64 yc0 = ((s64)ys << 16) + 0x8000;
    s32 xa = a_->sx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    s32 xb = (ys < ymid) ? (a_->sx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                         : (b_->sx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    int inBot = (ys >= ymid), pix = 0, lastY = -1;
    u32 izRow = 0, uRow = 0, vRow = 0;
    C->st.trisDrawn++;
    for (int y = ys; y < ye; ++y) {
        if (!inBot && y >= ymid) {
            s64 ycb = ((s64)y << 16) + 0x8000;
            xb = b_->sx + (s32)(((ycb - b_->sy) * slBC) >> 16);
            inBot = 1;
        }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += inBot ? slBC : slAB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        if (lastY < 0) {
            s64 dyp = (((s64)y << 16) + 0x8000) - y0;
            s64 dx0 = (s64)0x8000 - x0;
            if (!nodepthw) izRow = (u32)iz0 + (u32)((dx0 * dizx) >> 16) + (u32)((dyp * dizy) >> 16);
            uRow = ((u32)A->u << 16) + (u32)((dx0 * dux) >> 4) + (u32)((dyp * duy) >> 4);
            vRow = ((u32)A->v << 16) + (u32)((dx0 * dvx) >> 4) + (u32)((dyp * dvy) >> 4);
        } else {
            int dy = y - lastY;
            if (!nodepthw) izRow += (u32)dizy * (u32)dy;
            uRow += duy32 * (u32)dy;
            vRow += dvy32 * (u32)dy;
        }
        lastY = y;
        u32 uu = uRow + duu * (u32)xi0;
        u32 vv = vRow + dvv * (u32)xi0;
        const int rowOff = y * sw + xi0;
        u16* fp = C->fb16 + rowOff;
        u16* zp = C->zb + rowOff;
        int rem = xi1 - xi0;
        if (!nodepthw) {
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
            u16* fpEnd = fp + rem;
            pix += rem;
            for (; fp < fpEnd; ++fp, ++zp) {
                int zq = iz4 >> 14;
                if (zq > *zp) {
                    u32 p;
                    if (texMode == 3) p = *(const u16*)(lp8 + tile4x4_off256(uu, vv));
                    else if (texMode == 4) p = *(const u16*)(lp8 + tile4x4_off512(uu, vv));
                    else if (texMode == 1) p = *(const u16*)(lp8 + lin128_off(uu, vv));
                    else if (texMode == 6) p = *(const u16*)(lp8 + lin64_off(uu, vv));
                    else if (texMode == 2) p = lp16[((vv >> rshY) & maskY) | (uu >> shX)];
                    else if (texMode == 5) p = lp16[tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)];
                    else p = lp16[0];
                    int r5 = smulbb((s32)(p >> 11), sRB) >> 8;
                    int g6 = ((s32)((p >> 5) & 63u) * sG) >> 8;
                    int b5 = smulbt((s32)(p & 31u), sRB) >> 8;
                    *fp = (u16)((r5 << 11) | (g6 << 5) | b5);
                    *zp = (u16)zq;
                }
                iz4 += dizx; uu += duu; vv += dvv;
            }
        } else {
            /* Skybox (nodepthw): trim occluded edges then dispatch to 0-spill ARMv6 ASM spanSceneSky*! */
            const u16* zbr = C->zb + y * sw;
            int sx0 = xi0, sx1 = xi1;
            while (sx0 < sx1 && zbr[sx0] != 0) ++sx0;
            if (sx0 >= sx1) continue;
            while (sx1 > sx0 && zbr[sx1 - 1] != 0) --sx1;
            const int slen = sx1 - sx0;
            u16* sfp = C->fb16 + y * sw + sx0;
            const u16* szp = zbr + sx0;
            u32 suu = uRow + duu * (u32)sx0, svv = vRow + dvv * (u32)sx0;
            pix += slen;
            if (texMode == 3 || texMode == 4 || texMode == 1) {
                SceneSpanRun sr;
                sr.lp8 = lp8; sr.dizx = 0; sr.duu = duu; sr.dvv = dvv;
                sr.iz4 = 0; sr.uu = suu; sr.vv = svv; sr.allVis = 0;
                if (texMode == 3)      spanSceneSky256(sfp, szp, slen, &sr);
                else if (texMode == 4) spanSceneSky512(sfp, szp, slen, &sr);
                else                   spanSceneSkyLin128(sfp, szp, slen, &sr);
            } else if (texMode == 6) {
                for (u16* fpEnd = sfp + slen; sfp < fpEnd; ++sfp, ++szp) { if (*szp == 0) *sfp = *(const u16*)(lp8 + lin64_off(suu, svv)); suu += duu; svv += dvv; }
            } else if (texMode == 2) {
                for (u16* fpEnd = sfp + slen; sfp < fpEnd; ++sfp, ++szp) { if (*szp == 0) *sfp = lp16[((svv >> rshY) & maskY) | (suu >> shX)]; suu += duu; svv += dvv; }
            } else if (texMode == 5) {
                for (u16* fpEnd = sfp + slen; sfp < fpEnd; ++sfp, ++szp) { if (*szp == 0) *sfp = lp16[tile4x4_idx((int)(suu >> shX), (int)(svv >> shY), lw)]; suu += duu; svv += dvv; }
            } else {
                u16 c0 = lp16[0];
                for (u16* fpEnd = sfp + slen; sfp < fpEnd; ++sfp, ++szp) { if (*szp == 0) *sfp = c0; }
            }
        }
    }
    C->st.pixels += pix;
}

/* Cold vertical mip derivative helper -> eliminates register pressure inside perspFlatZLoop16 & perspSceneLoop16! */
static BL4_NOINLINE u32 computePerspMyQ10(s64 r0x, s64 r1x, s64 r2x, s32 gy0, s32 gy1, s32 gy2,
                                          s32 us, s32 vs, int tlw, int tlh) {
    s32 u1s, v1s;
    uvdiv((s32)((r1x + gy1) >> GF), (s32)((r2x + gy2) >> GF), (s32)((r0x + gy0) >> GF) >> 4, &u1s, &v1s);
    u32 au = (u32)(u1s > us ? u1s - us : us - u1s), av = (u32)(v1s > vs ? v1s - vs : vs - v1s);
    if (au > 0x00FFFFFFu) au = 0x00FFFFFFu;
    if (av > 0x00FFFFFFu) av = 0x00FFFFFFu;
    u32 tyu = (tlw >= 6) ? (au << (tlw - 6)) : (au >> (6 - tlw));
    u32 tyv = (tlh >= 6) ? (av << (tlh - 6)) : (av >> (6 - tlh));
    return (tyu > tyv) ? (tyu + (tyv >> 2) + (tyv >> 3)) : (tyv + (tyu >> 2) + (tyu >> 3));
}

/* Split skybox (nodepthw) perspective 16-bit rasterizer using 0-spill ARMv6 ASM spanSceneSky* (collapses 1,526 ins / 423 sp!) */
static BL4_NOINLINE void rasterScenePerspSky16(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const s32 ys = st->ys, ye = st->ye, izMin = st->izMin, izMax = st->izMax;
    const BL4STex* T = st->T;
    const int sw = st->sw;
    u64 a = (u64)(-st->area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u << 29)) return;
    s64 x0 = A->sx, y0 = A->sy, x1 = B->sx, y1 = B->sy, x2 = D->sx, y2 = D->sy;
    s64 ay = y2 - y0, by = y1 - y0, ax = x1 - x0, bx = x2 - x0;
    u32 recip = rcp61((u32)(an << 2));
    s32 p0[3] = { A->iz << 4, (s32)(((s64)A->u * A->iz) >> 16), (s32)(((s64)A->v * A->iz) >> 16) };
    s32 p1[3] = { B->iz << 4, (s32)(((s64)B->u * B->iz) >> 16), (s32)(((s64)B->v * B->iz) >> 16) };
    s32 p2[3] = { D->iz << 4, (s32)(((s64)D->u * D->iz) >> 16), (s32)(((s64)D->v * D->iz) >> 16) };
    s32 gx8[3], gy8[3];
    for (int c = 0; c < 3; ++c) {
        s64 d1 = (s64)p1[c] - p0[c], d2 = (s64)p2[c] - p0[c];
        gx8[c] = gradq(d1 * ay - d2 * by, recip, k, GF, 1);
        gy8[c] = gradq(d2 * ax - d1 * bx, recip, k, GF, 1);
    }
    int fixedLev = -1;
    const int fastSpan = (C->sceneAffine == 1);
    if (fastSpan ? ((ye - ys) <= 64 && izMax < izMin * 3) : ((ye - ys) <= 28 && izMax < (izMin << 1))) {
        s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u, dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
        s32 dux = gradq(du1 * ay - du2 * by, recip, k, 4, 1), duy = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
        s32 dvx = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1), dvy = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
        fixedLev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
    }
    const s32 ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope16(c_->sx - a_->sx, c_->sy - a_->sy);
    const s32 slAB = (ys < ymid) ? edgeSlope16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    const s64 yc0 = ((s64)ys << 16) + 0x8000;
    s32 xa = a_->sx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    s32 xbBot = (ye > ymid && ys <= ymid) ? (b_->sx + (s32)((((((s64)ymid << 16) + 0x8000) - b_->sy) * slBC) >> 16)) : 0;
    s32 xb = (ys < ymid) ? (a_->sx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                         : (b_->sx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    s32 slB = (ys < ymid) ? slAB : slBC;
    const s64 dyp0 = yc0 - y0, dx0 = (s64)0x8000 - x0;
    s64 r0 = ((s64)p0[0] << GF) + ((dx0 * gx8[0]) >> 16) + ((dyp0 * gy8[0]) >> 16);
    s64 r1 = ((s64)p0[1] << GF) + ((dx0 * gx8[1]) >> 16) + ((dyp0 * gy8[1]) >> 16);
    s64 r2 = ((s64)p0[2] << GF) + ((dx0 * gx8[2]) >> 16) + ((dyp0 * gy8[2]) >> 16);
    const s32 gx0 = gx8[0], gx1 = gx8[1], gx2 = gx8[2];
    const s32 gy0 = gy8[0], gy1 = gy8[1], gy2 = gy8[2];
    const s64 absGx0 = gx0 < 0 ? -(s64)gx0 : (s64)gx0;
    const int hDiv = fastSpan ? 32 : 64;
    C->st.trisDrawn++;
    u32 myQ10 = 0; int pix = 0, lodNext = 0;
    SceneSpanRun sr;
    sr.dizx = 0; sr.iz4 = 0; sr.allVis = 0;
    for (int y = ys; y < ye; ++y, r0 += gy0, r1 += gy1, r2 += gy2) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        const u16* zbr = C->zb + y * sw;
        while (xi0 < xi1 && zbr[xi0] != 0) ++xi0;
        if (xi0 >= xi1) continue;
        while (xi1 > xi0 && zbr[xi1 - 1] != 0) --xi1;
        const int len = xi1 - xi0;
        s64 r0x = r0 + (s64)gx0 * xi0, r1x = r1 + (s64)gx1 * xi0, r2x = r2 + (s64)gx2 * xi0;
        s32 izs = (s32)(r0x >> GF), us = 0, vs = 0; int haveStart = 0;
        u16* fbr16 = C->fb16 + y * sw;
        int sN = 16;
        if (izs > 0) {
            s64 lim = (s64)izs << GF;
            if (absGx0 * len * hDiv < lim) sN = len;
            else if (absGx0 * 128 * hDiv < lim) sN = 128;
            else if (absGx0 * 64 * hDiv < lim) sN = 64;
            else if (absGx0 * 32 * (fastSpan ? 10 : 24) < lim) sN = 32;
        }
        if (sN > 320) sN = 320;
        int x = xi0;
        while (x < xi1) {
            int n = xi1 - x; if (n > sN) n = sN;
            s64 r0e = r0x + (s64)gx0 * n;
            s32 ize = (s32)(r0e >> GF);
            if (sN < len) {
                int vis = 0;
                for (int i = 0; i < n; ++i) { if (zbr[x + i] == 0) { vis = 1; break; } }
                if (!vis) { x += n; r0x = r0e; r1x += (s64)gx1 * n; r2x += (s64)gx2 * n; izs = ize; haveStart = 0; continue; }
            }
            s64 r1e = r1x + (s64)gx1 * n, r2e = r2x + (s64)gx2 * n;
            s32 ue, ve;
            if (!haveStart) uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
            uvdiv((s32)(r1e >> GF), (s32)(r2e >> GF), ize >> 4, &ue, &ve);
            s64 du40 = rcpSpan40(ue - us, n), dv40 = rcpSpan40(ve - vs, n);
            s32 du = (s32)(du40 >> 24), dv = (s32)(dv40 >> 24);
            int lev = fixedLev;
            if (lev < 0) {
                if (y >= lodNext) {
                    myQ10 = computePerspMyQ10(r0x, r1x, r2x, gy0, gy1, gy2, us, vs, T->lw, T->lh);
                    lodNext = y + 8;
                }
                lev = fastSpanMipClz(du, dv, myQ10, T->lw, T->lh, T->nlev, C->lodBias);
            }
            const u8* lp8 = T->lev[lev];
            if (!lp8) { x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0; continue; }
            int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
            const int tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
            u16* fp = fbr16 + x;
            const u16* zp = zbr + x;
            sr.lp8 = lp8; sr.duu = (u32)(du40 >> 8); sr.dvv = (u32)(dv40 >> 8);
            sr.uu = (u32)us << 16; sr.vv = (u32)vs << 16;
            x += n; pix += n;
            if (tiled && lw == 8 && lh == 8)       spanSceneSky256(fp, zp, n, &sr);
            else if (tiled && lw == 9 && lh == 9)  spanSceneSky512(fp, zp, n, &sr);
            else if (!tiled && lw == 7 && lh == 7) spanSceneSkyLin128(fp, zp, n, &sr);
            else {
                const u16* lp16 = (const u16*)lp8;
                u32 uu = sr.uu, vv = sr.vv, duu = sr.duu, dvv = sr.dvv;
                u16* fpEnd = fp + n;
                if (tiled) { const int shX = 32 - lw, shY = 32 - lh; for (; fp < fpEnd; ++fp, ++zp) { if (*zp == 0) *fp = lp16[tile4x4_idx((int)(uu >> shX), (int)(vv >> shY), lw)]; uu += duu; vv += dvv; } }
                else if (lw >= 1 && lh >= 1) { const int shX = 32 - lw, rshY = 32 - lh - lw; const u32 maskY = (u32)((1 << lh) - 1) << lw; for (; fp < fpEnd; ++fp, ++zp) { if (*zp == 0) *fp = lp16[((vv >> rshY) & maskY) | (uu >> shX)]; uu += duu; vv += dvv; } }
                else { u16 c0 = lp16[0]; for (; fp < fpEnd; ++fp, ++zp) { if (*zp == 0) *fp = c0; } }
            }
            r0x = r0e; r1x = r1e; r2x = r2e; us = ue; vs = ve; izs = ize; haveStart = 1;
        }
    }
    C->st.pixels += pix;
}

struct ScenePerspLoopCtx {
    s32 ys, ye, ymid, sw;
    s32 xa, xb, xbBot, slAC, slB, slBC;
    s64 r0, r1, r2;
    s32 gx0, gx1, gx2, gy0, gy1, gy2;
    const BL4STex* T;
    int fixedLev, fastSpan;
};

/* Dedicated ultra-lean single-span perspective loop for flat-Z floor & parallel-wall triangles
 * (97.5% of L1 Persp pixels, 81.8% of L4 Persp pixels -> ZERO inner while-loop, ZERO sN/vis scan, ZERO rcpSpan!) */
/* Setup opaque scene mip level + return integer spanMode (v0.45.0: direct BL dispatch -> ZERO indirect BLX mispredicts!) */
static BL4_NOINLINE int setupSceneSpanMode(const BL4STex* T, int lev, SceneSpanRun* sr) {
    const u8* lp8 = T->lev[lev];
    sr->lp8 = lp8;
    if (!lp8) return -1;
    int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
    const int tiled = (lw >= 2 && lh >= 2) && !((T->flags & 16) && lw <= 7 && lh <= 7);
    sr->maskY = (u32)((1 << lh) - 1) << lw; sr->lw = (s16)lw;
    sr->texMode = (s16)(tiled ? 5 : ((lw >= 1 && lh >= 1) ? 2 : 0));
    sr->shX = (u8)(32 - lw); sr->shY = (u8)(32 - lh); sr->rshY = (u8)(32 - lh - lw);
    if (tiled) {
        if (lw == 9 && lh == 9)   return 1;
        if (lw == 8 && lh == 8)   return 2;
        if (lw == 10 && lh == 10) return 7;
        return 0;
    }
    if (lw == 7 && lh == 7) return 3;
    if (lw == 6 && lh == 6) return 4;
    if (lw == 5 && lh == 5) return 5;
    if (lw == 4 && lh == 4) return 6;
    return 0;
}

static inline void dispatchSceneSpan(u16* fp, u16* zp, int n, const SceneSpanRun* sr, int sm) {
    if (__builtin_expect(sm == 1, 1))      spanSceneZ512(fp, zp, n, sr);
    else if (sm == 2)                      spanSceneZ256(fp, zp, n, sr);
    else if (sm == 3)                      spanSceneZLin128(fp, zp, n, sr);
    else if (sm == 4)                      spanSceneZLin64(fp, zp, n, sr);
    else if (sm == 5)                      spanSceneZLin32(fp, zp, n, sr);
    else if (sm == 6)                      spanSceneZLin16(fp, zp, n, sr);
    else if (sm == 7)                      spanSceneZ1024(fp, zp, n, sr);
    else                                   spanSceneGen(fp, zp, n, sr);
}

static inline void spanStepUV(s32 duv, s32 dvv, int n, u32* outDuu, u32* outDvv, s32* outDu, s32* outDv) {
    if (__builtin_expect((n & (n - 1)) == 0, 1)) {
        if (n == 16)  { *outDuu = (u32)duv << 12; *outDvv = (u32)dvv << 12; *outDu = duv >> 4; *outDv = dvv >> 4; return; }
        if (n == 32)  { *outDuu = (u32)duv << 11; *outDvv = (u32)dvv << 11; *outDu = duv >> 5; *outDv = dvv >> 5; return; }
        if (n == 64)  { *outDuu = (u32)duv << 10; *outDvv = (u32)dvv << 10; *outDu = duv >> 6; *outDv = dvv >> 6; return; }
        if (n == 128) { *outDuu = (u32)duv << 9;  *outDvv = (u32)dvv << 9;  *outDu = duv >> 7; *outDv = dvv >> 7; return; }
        if (n == 8)   { *outDuu = (u32)duv << 13; *outDvv = (u32)dvv << 13; *outDu = duv >> 3; *outDv = dvv >> 3; return; }
    }
    const s64 r = (s64)(s32)g_spanRcp[n];
    const s64 du40 = (s64)duv * r, dv40 = (s64)dvv * r;
    *outDuu = (u32)(du40 >> 8); *outDvv = (u32)(dv40 >> 8);
    *outDu = (s32)(du40 >> 24); *outDv = (s32)(dv40 >> 24);
}

static BL4_NOINLINE void perspFlatZLoop16(BL4Ctx* C, const ScenePerspLoopCtx* s) {
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid;
    const int sw = s->sw, fixedLev = s->fixedLev;
    const BL4STex* const T = s->T;
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot;
    const s32 gx0 = s->gx0, gx1 = s->gx1, gx2 = s->gx2;
    const s32 gy0 = s->gy0, gy1 = s->gy1, gy2 = s->gy2;
    const s32 diz = gx0 >> GF;
    s32 xa = s->xa, xb = s->xb, slB = s->slB;
    s64 r0 = s->r0, r1 = s->r1, r2 = s->r2;
    C->st.trisDrawn++;
    u32 myQ10 = 0; int pix = 0, lodNext = 0;
    SceneSpanRun sr;
    sr.dizx = diz; sr.allVis = 0;
    int fixedSm = -1, curSm = -1, prevLev = -1;
    if (fixedLev >= 0) {
        fixedSm = setupSceneSpanMode(T, fixedLev, &sr);
        if (fixedSm < 0) return;
    }
    if (gx0 == 0) {
        /* Dedicated constant-Z horizontal floor loop (v0.47.0: 0 gx0 multiplies, 2-ins Z-trim, single rcp61f/row!) */
        for (int y = ys; y < ye; ++y, r0 += gy0, r1 += gy1, r2 += gy2) {
            if (y == ymid) { xb = xbBot; slB = slBC; }
            s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
            xa += slAC; xb += slB;
            int xi0 = xl >> 16, xi1 = xr >> 16;
            if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
            if (xi0 >= xi1) continue;
            const s32 izs = (s32)(r0 >> GF);
            const int zq = (izs + 256) >> 14;
            u16* zbr = C->zb + y * sw;
            while (xi0 < xi1 && zq <= zbr[xi0]) ++xi0;
            if (xi0 >= xi1) continue;
            while (xi1 > xi0 && zq <= zbr[xi1 - 1]) --xi1;
            const int n = xi1 - xi0;
            const s64 r1x = r1 + (s64)gx1 * xi0, r2x = r2 + (s64)gx2 * xi0;
            s32 iz4 = izs >> 4;
            if (iz4 < 1) iz4 = 1;
            int lz = clz32((u32)iz4);
            s32 rq = (s32)rcp61f((u32)iz4 << lz);
            int shU = 45 - lz, shD = 21 + GF - lz;
            const s32 us = (s32)(((s64)(s32)(r1x >> GF) * rq) >> shU);
            const s32 vs = (s32)(((s64)(s32)(r2x >> GF) * rq) >> shU);
            const s64 du40 = ((s64)gx1 * rq) >> shD;
            const s64 dv40 = ((s64)gx2 * rq) >> shD;
            int sm = fixedSm;
            if (sm < 0) {
                if (y >= lodNext) {
                    myQ10 = computePerspMyQ10(r0, r1x, r2x, gy0, gy1, gy2, us, vs, T->lw, T->lh);
                    lodNext = y + 8;
                }
                const int lev = fastSpanMipClz((s32)(du40 >> 24), (s32)(dv40 >> 24), myQ10, T->lw, T->lh, T->nlev, C->lodBias);
                if (lev != prevLev) { prevLev = lev; curSm = setupSceneSpanMode(T, lev, &sr); }
                sm = curSm;
                if (sm < 0) continue;
            }
            u16* fp = C->fb16 + y * sw + xi0;
            u16* zp = zbr + xi0;
            pix += n;
            sr.duu = (u32)(du40 >> 8); sr.dvv = (u32)(dv40 >> 8);
            sr.iz4 = izs; sr.uu = (u32)us << 16; sr.vv = (u32)vs << 16;
            if (__builtin_expect(izs >= 16384, 1)) dispatchSceneSpan(fp, zp, n, &sr, sm);
            else                                  spanSceneGen(fp, zp, n, &sr);
        }
        C->st.pixels += pix;
        return;
    }
    const s32 dizCeil = (gx0 + ((1 << GF) - 1)) >> GF;
    for (int y = ys; y < ye; ++y, r0 += gy0, r1 += gy1, r2 += gy2) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        u16* zbr = C->zb + y * sw;
        s64 r0x = r0 + (s64)gx0 * xi0;
        s32 izs = (s32)(r0x >> GF);
        {
            s32 zB = izs + 256;
            if ((zB >> 14) <= zbr[xi0]) {
                do { ++xi0; zB += dizCeil; } while (xi0 < xi1 && (zB >> 14) <= zbr[xi0]);
                if (xi0 >= xi1) continue;
                r0x = r0 + (s64)gx0 * xi0;
                izs = (s32)(r0x >> GF);
            }
        }
        {
            s32 zBR = (s32)((r0 + (s64)gx0 * (xi1 - 1)) >> GF) + 256;
            if ((zBR >> 14) <= zbr[xi1 - 1]) {
                do { --xi1; zBR -= diz; } while (xi1 > xi0 && (zBR >> 14) <= zbr[xi1 - 1]);
                if (xi0 >= xi1) continue;
            }
        }
        const int n = xi1 - xi0;
        s64 r1x = r1 + (s64)gx1 * xi0, r2x = r2 + (s64)gx2 * xi0;
        s32 us, vs, ue, ve;
        s32 ize = (s32)((r0x + (s64)gx0 * n) >> GF);
        uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
        uvdiv((s32)((r1x + (s64)gx1 * n) >> GF), (s32)((r2x + (s64)gx2 * n) >> GF), ize >> 4, &ue, &ve);
        u32 duu, dvv; s32 du, dv;
        spanStepUV(ue - us, ve - vs, n, &duu, &dvv, &du, &dv);
        int sm = fixedSm;
        if (sm < 0) {
            if (y >= lodNext) {
                myQ10 = computePerspMyQ10(r0x, r1x, r2x, gy0, gy1, gy2, us, vs, T->lw, T->lh);
                lodNext = y + 8;
            }
            const int lev = fastSpanMipClz(du, dv, myQ10, T->lw, T->lh, T->nlev, C->lodBias);
            if (lev != prevLev) { prevLev = lev; curSm = setupSceneSpanMode(T, lev, &sr); }
            sm = curSm;
            if (sm < 0) continue;
        }
        u16* fp = C->fb16 + y * sw + xi0;
        u16* zp = zbr + xi0;
        pix += n;
        sr.duu = duu; sr.dvv = dvv;
        sr.iz4 = izs; sr.uu = (u32)us << 16; sr.vv = (u32)vs << 16;
        const int safeZ = (izs >= 16384 && (izs + diz * (n - 1)) >= 16384);
        if (__builtin_expect(safeZ, 1)) dispatchSceneSpan(fp, zp, n, &sr, sm);
        else                            spanSceneGen(fp, zp, n, &sr);
    }
    C->st.pixels += pix;
}

static BL4_NOINLINE void perspSceneLoop16(BL4Ctx* C, const ScenePerspLoopCtx* s) {
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid;
    const int sw = s->sw, fixedLev = s->fixedLev, fastSpan = s->fastSpan;
    const BL4STex* const T = s->T;
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot;
    const s32 gx0 = s->gx0, gx1 = s->gx1, gx2 = s->gx2;
    const s32 gy0 = s->gy0, gy1 = s->gy1, gy2 = s->gy2;
    const s32 diz = gx0 >> GF; /* 1/z is strictly linear in X: hoisted once/tri (kills per-subspan rcpSpan!) */
    const s32 dizCeil = (gx0 + ((1 << GF) - 1)) >> GF;
    const s64 absGx0 = gx0 < 0 ? -(s64)gx0 : (s64)gx0;
    const int hDiv = fastSpan ? 32 : 64;
    const s64 gxH = absGx0 * hDiv;
    const s64 gxH128 = gxH << 7, gxH64 = gxH << 6;
    const s64 gxH32 = absGx0 * (fastSpan ? 320 : 768);
    const s64 gxH16 = absGx0 * 320;
    s32 xa = s->xa, xb = s->xb, slB = s->slB;
    s64 r0 = s->r0, r1 = s->r1, r2 = s->r2;
    C->st.trisDrawn++;
    u32 myQ10 = 0; int pix = 0, lodNext = 0;
    SceneSpanRun sr;
    sr.dizx = diz; sr.allVis = 0;
    int fixedSm = -1, curSm = -1, prevLev = -1;
    if (fixedLev >= 0) {
        fixedSm = setupSceneSpanMode(T, fixedLev, &sr);
        if (fixedSm < 0) return;
    }
    for (int y = ys; y < ye; ++y, r0 += gy0, r1 += gy1, r2 += gy2) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        u16* zbr = C->zb + y * sw;
        s64 r0x = r0 + (s64)gx0 * xi0;
        s32 izs = (s32)(r0x >> GF);
        /* Conservative Left Z-trim: 3-insn fast exit when edge is visible; skips 100%-occluded lines with 0 uvdiv! */
        {
            s32 zB = izs + 256;
            if ((zB >> 14) <= zbr[xi0]) {
                do {
                    ++xi0;
                    zB += dizCeil;
                } while (xi0 < xi1 && (zB >> 14) <= zbr[xi0]);
                if (xi0 >= xi1) continue;
                r0x = r0 + (s64)gx0 * xi0;
                izs = (s32)(r0x >> GF);
            }
        }
        /* Conservative Right Z-trim: shrinks occluded right wing without touching uvdiv */
        {
            s32 izEnd = (s32)((r0 + (s64)gx0 * (xi1 - 1)) >> GF);
            s32 zBR = izEnd + 256;
            if ((zBR >> 14) <= zbr[xi1 - 1]) {
                do {
                    --xi1;
                    zBR -= diz;
                } while (xi1 > xi0 && (zBR >> 14) <= zbr[xi1 - 1]);
                if (xi0 >= xi1) continue;
            }
        }
        const int len = xi1 - xi0;
        s64 r1x = r1 + (s64)gx1 * xi0, r2x = r2 + (s64)gx2 * xi0;
        s32 us = 0, vs = 0; int haveStart = 0;
        u16* fbr16 = C->fb16 + y * sw;
        int sN = 16;
        if (izs > 0) {
            const s64 lim = (s64)izs << GF;
            if (gxH * len < lim) sN = len;
            else if (gxH128 < lim) sN = 128;
            else if (gxH64 < lim) sN = 64;
            else if (gxH32 < lim) sN = 32;
            else if (!fastSpan && gxH16 > lim) sN = 8;
        }
        if (sN > 320) sN = 320;
        int x = xi0;
        while (x < xi1) {
            int n = xi1 - x; if (n > sN) n = sN;
            s64 r0e = r0x + (s64)gx0 * n;
            s32 ize = (s32)(r0e >> GF);
            if (sN < len && (izs >> 14) <= zbr[x]) {
                int vis = 0;
                s32 zz = izs + diz;
                for (int i = 1; i < n; ++i, zz += diz) {
                    if ((zz >> 14) > zbr[x + i]) { vis = 1; break; }
                }
                if (!vis) { x += n; r0x = r0e; r1x += (s64)gx1 * n; r2x += (s64)gx2 * n; izs = ize; haveStart = 0; continue; }
            }
            s64 r1e = r1x + (s64)gx1 * n, r2e = r2x + (s64)gx2 * n;
            s32 ue, ve;
            if (!haveStart) uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
            uvdiv((s32)(r1e >> GF), (s32)(r2e >> GF), ize >> 4, &ue, &ve);
            u32 duu, dvv; s32 du, dv;
            spanStepUV(ue - us, ve - vs, n, &duu, &dvv, &du, &dv);
            int sm = fixedSm;
            if (sm < 0) {
                if (y >= lodNext) {
                    myQ10 = computePerspMyQ10(r0x, r1x, r2x, gy0, gy1, gy2, us, vs, T->lw, T->lh);
                    lodNext = y + 8;
                }
                const int lev = fastSpanMipClz(du, dv, myQ10, T->lw, T->lh, T->nlev, C->lodBias);
                if (lev != prevLev) { prevLev = lev; curSm = setupSceneSpanMode(T, lev, &sr); }
                sm = curSm;
                if (sm < 0) { x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0; continue; }
            }
            u16* fp = fbr16 + x;
            u16* zp = zbr + x;
            x += n; pix += n;
            sr.duu = duu; sr.dvv = dvv;
            sr.iz4 = izs; sr.uu = (u32)us << 16; sr.vv = (u32)vs << 16;
            const int safeZ = (izs >= 16384 && (izs + diz * (n - 1)) >= 16384);
            if (__builtin_expect(safeZ, 1)) dispatchSceneSpan(fp, zp, n, &sr, sm);
            else                            spanSceneGen(fp, zp, n, &sr);
            r0x = r0e; r1x = r1e; r2x = r2e; us = ue; vs = ve; izs = ize; haveStart = 1;
        }
    }
    C->st.pixels += pix;
}

/* Ultra-lean opaque RGB565 perspective setup (v0.43.0): Phase 1/2 live-range split + 0 BL ratio16! */
static BL4_NOINLINE void rasterScenePersp16(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const s32 ys = st->ys, ye = st->ye, izMin = st->izMin, izMax = st->izMax;
    const BL4STex* T = st->T;
    const int fastSpan = (C->sceneAffine == 1);
    ScenePerspLoopCtx pc;
    pc.ys = ys; pc.ye = ye; pc.sw = st->sw; pc.T = T; pc.fastSpan = fastSpan;
    {
        /* Phase 1: Gradients, fixedLev & row starts directly into pc -> frees ALL grad regs before Phase 2! */
        u64 a = (u64)(-st->area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
        if (an < (1u << 29)) return;
        s64 x0 = A->sx, y0 = A->sy;
        s64 ay = (s64)D->sy - y0, by = (s64)B->sy - y0, ax = (s64)B->sx - x0, bx = (s64)D->sx - x0;
        u32 recip = rcp61((u32)(an << 2));
        s32 p0[3] = { A->iz << 4, (s32)(((s64)A->u * A->iz) >> 16), (s32)(((s64)A->v * A->iz) >> 16) };
        s32 p1[3] = { B->iz << 4, (s32)(((s64)B->u * B->iz) >> 16), (s32)(((s64)B->v * B->iz) >> 16) };
        s32 p2[3] = { D->iz << 4, (s32)(((s64)D->u * D->iz) >> 16), (s32)(((s64)D->v * D->iz) >> 16) };
        s32 gx8[3], gy8[3];
        for (int c = 0; c < 3; ++c) {
            s64 d1 = (s64)p1[c] - p0[c], d2 = (s64)p2[c] - p0[c];
            gx8[c] = gradq(d1 * ay - d2 * by, recip, k, GF, 1);
            gy8[c] = gradq(d2 * ax - d1 * bx, recip, k, GF, 1);
        }
        int fixedLev = -1;
        if (fastSpan ? ((ye - ys) <= 64 && izMax < izMin * 3) : ((ye - ys) <= 28 && izMax < (izMin << 1))) {
            s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u, dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
            s32 dux = gradq(du1 * ay - du2 * by, recip, k, 4, 1), duy = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
            s32 dvx = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1), dvy = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
            fixedLev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
        }
        const s64 yc0 = ((s64)ys << 16) + 0x8000;
        const s64 dyp0 = yc0 - y0, dx0 = (s64)0x8000 - x0;
        pc.r0 = ((s64)p0[0] << GF) + ((dx0 * gx8[0]) >> 16) + ((dyp0 * gy8[0]) >> 16);
        pc.r1 = ((s64)p0[1] << GF) + ((dx0 * gx8[1]) >> 16) + ((dyp0 * gy8[1]) >> 16);
        pc.r2 = ((s64)p0[2] << GF) + ((dx0 * gx8[2]) >> 16) + ((dyp0 * gy8[2]) >> 16);
        pc.gx0 = gx8[0]; pc.gx1 = gx8[1]; pc.gx2 = gx8[2];
        pc.gy0 = gy8[0]; pc.gy1 = gy8[1]; pc.gy2 = gy8[2];
        pc.fixedLev = fixedLev;
    }
    /* Phase 2: Edge slopes via 0-ratio16 edgeSlope16 with ALL gradient regs freed! */
    const s32 ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope16(c_->sx - a_->sx, c_->sy - a_->sy);
    const s32 slAB = (ys < ymid) ? edgeSlope16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    const s64 yc0 = ((s64)ys << 16) + 0x8000;
    const s32 asx = a_->sx + 0x7FFF, bsx = b_->sx + 0x7FFF;
    pc.ymid = ymid;
    pc.xa = asx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    pc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)((((((s64)ymid << 16) + 0x8000) - b_->sy) * slBC) >> 16)) : 0;
    pc.xb = (ys < ymid) ? (asx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                        : (bsx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    pc.slAC = slAC; pc.slB = (ys < ymid) ? slAB : slBC; pc.slBC = slBC;
    s32 minX = A->sx < B->sx ? A->sx : B->sx; if (D->sx < minX) minX = D->sx;
    s32 maxX = A->sx > B->sx ? A->sx : B->sx; if (D->sx > maxX) maxX = D->sx;
    int triW = ((maxX - minX) >> 16) + 2;
    if (triW > st->sw) triW = st->sw;
    s64 absGx0 = pc.gx0 < 0 ? -(s64)pc.gx0 : (s64)pc.gx0;
    int hDiv = (C->sceneAffine >= 1) ? 32 : 64;
    if (izMin > 0 && absGx0 * triW * hDiv < ((s64)(izMin << 4) << GF)) {
        perspFlatZLoop16(C, &pc);
    } else {
        perspSceneLoop16(C, &pc);
    }
}

/* Dedicated NOIPA low-spill RGB565 alpha-blended scene span helper (eliminates 731 spills in rasterSceneAlpha16!) */
struct AlphaSpanRun {
    const u32* lp;
    s32 diz;
    u32 duu, dvv;
    s32 iz4;
    u32 uu, vv;
    u32 maskY;
    int shX, rshY;
    u32 sR, sG, sB, sA;
};

/* 0-spill, 0-load-use-stall ARMv6 ASM pre-packed RGB565 alpha spans (v0.45.0: +occluded-run 2-px 32-bit Z-skip + PK64/PK32!) */
#if BL4_ARMV6
#define BL4_DEF_SPAN_ALPHA_PK(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) { \
    register u16* r_fp __asm__("r0") = fp; \
    register const u16* r_zp __asm__("r1") = zp; \
    register int  r_n  __asm__("r2") = n; \
    register const AlphaSpanRun* r_sr __asm__("r3") = sr; \
    __asm__ __volatile__( \
        "cmp    r2, #0\n\t" \
        "ble    9f\n\t" \
        "ldmia  r3, {r3, r4, r5, r6, r7, r8, r9}\n\t" \
        "mov    r10, #0x07C00000\n\t" \
        "orr    r10, r10, #0x00200000\n\t" \
        "orr    r10, r10, #0x0000F800\n\t" \
        "orr    r10, r10, #0x0000001F\n\t" \
        "0:\n\t" \
        "ldrh   r11, [r1], #2\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r11, lr\n\t" \
        "bge    3f\n\t" \
        OFF_ASM \
        "ldr    r11, [r3, r11]\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "movs   r12, r11, lsr #27\n\t" \
        "beq    2f\n\t" \
        "bic    r11, r11, #0xF8000000\n\t" \
        "cmp    r12, #31\n\t" \
        "beq    1f\n\t" \
        "ldrh   lr,  [r0]\n\t" \
        "mul    r11, r11, r12\n\t" \
        "rsb    r12, r12, #32\n\t" \
        "orr    lr,  lr,  lr, lsl #16\n\t" \
        "and    lr,  lr,  r10\n\t" \
        "mla    r11, lr,  r12, r11\n\t" \
        "add    r11, r11, #0x02000000\n\t" \
        "add    r11, r11, #0x8000\n\t" \
        "add    r11, r11, #0x10\n\t" \
        "and    r11, r10, r11, lsr #5\n\t" \
        "1:\n\t" \
        "orr    r11, r11, r11, lsr #16\n\t" \
        "strh   r11, [r0]\n\t" \
        "2:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    0b\n\t" \
        "b      9f\n\t" \
        "3:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "beq    9f\n\t" \
        "tst    r1,  #2\n\t" \
        "bne    0b\n\t" \
        "31:\n\t" \
        "cmp    r2,  #2\n\t" \
        "blt    0b\n\t" \
        "ldr    r11, [r1]\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "uxth   r12, r11\n\t" \
        "cmp    r12, lr\n\t" \
        "blt    0b\n\t" \
        "add    r12, r7,  r4\n\t" \
        "mov    lr,  r12, asr #14\n\t" \
        "lsr    r11, r11, #16\n\t" \
        "cmp    r11, lr\n\t" \
        "blt    32f\n\t" \
        "add    r0,  r0,  #4\n\t" \
        "add    r1,  r1,  #4\n\t" \
        "add    r7,  r12, r4\n\t" \
        "add    r8,  r8,  r5, lsl #1\n\t" \
        "add    r9,  r9,  r6, lsl #1\n\t" \
        "subs   r2,  r2,  #2\n\t" \
        "bne    31b\n\t" \
        "b      9f\n\t" \
        "32:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r1,  r1,  #2\n\t" \
        "mov    r7,  r12\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "sub    r2,  r2,  #1\n\t" \
        "b      0b\n\t" \
        "9:\n\t" \
        : "+r"(r_fp), "+r"(r_zp), "+r"(r_n), "+r"(r_sr) \
        : \
        : "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}
/* Whole-triangle 0-spill, 0-load-use-stall ARMv6 ASM pre-packed RGB565 alpha rasterizer (v0.45.0: +occluded-run 2-px Z-skip + PK64/32!) */
#define BL4_DEF_TRI_ALPHA_PK_ARM(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fb16, const u16* zb, SceneAffLoopCtx* s) { \
    register u32 r0_v __asm__("r0") = (u32)fb16; \
    register u32 r1_v __asm__("r1") = (u32)zb; \
    register u32 r2_v __asm__("r2") = (u32)s; \
    __asm__ __volatile__( \
        "sub    sp,  sp,  #16\n\t" \
        "ldmia  r2!, {r3, r4, r5, r6}\n\t" \
        "str    r2,  [sp, #8]\n\t" \
        "mov    r10, #0x07C00000\n\t" \
        "orr    r10, r10, #0x00200000\n\t" \
        "orr    r10, r10, #0x0000F800\n\t" \
        "orr    r10, r10, #0x0000001F\n\t" \
        "str    r10, [sp, #12]\n\t" \
        "ldmia  r2,  {r7, r8, r9, r12}\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    90f\n\t" \
        "mul    lr,  r7,  r12\n\t" \
        "add    r0,  r0,  lr, lsl #1\n\t" \
        "add    r1,  r1,  lr, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "1:\n\t" \
        "add    lr,  r2,  #16\n\t" \
        "ldmia  lr,  {r0, r1, r8, r10, r11}\n\t" \
        "cmp    r7,  r9\n\t" \
        "moveq  r1,  r8\n\t" \
        "ldreq  r11, [r2, #36]\n\t" \
        "streq  r11, [r2, #32]\n\t" \
        "cmp    r0,  r1\n\t" \
        "movle  r8,  r0\n\t" \
        "movle  r9,  r1\n\t" \
        "movgt  r8,  r1\n\t" \
        "movgt  r9,  r0\n\t" \
        "add    r0,  r0,  r10\n\t" \
        "add    r1,  r1,  r11\n\t" \
        "stmia  lr,  {r0, r1}\n\t" \
        "movs   r8,  r8,  asr #16\n\t" \
        "movlt  r8,  #0\n\t" \
        "mov    r9,  r9,  asr #16\n\t" \
        "cmp    r9,  r12\n\t" \
        "movgt  r9,  r12\n\t" \
        "subs   r12, r9,  r8\n\t" \
        "ble    70f\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r8, lsl #1\n\t" \
        "add    r1,  r1,  r8, lsl #1\n\t" \
        "add    lr,  r2,  #52\n\t" \
        "ldmia  lr,  {r7, r9, r10}\n\t" \
        "mov    r2,  r12\n\t" \
        "mla    r7,  r4,  r8,  r7\n\t" \
        "mla    r12, r5,  r8,  r9\n\t" \
        "mla    r9,  r6,  r8,  r10\n\t" \
        "mov    r8,  r12\n\t" \
        "ldr    r10, [sp, #12]\n\t" \
        "10:\n\t" \
        "ldrh   r11, [r1], #2\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "add    r7,  r7,  r4\n\t" \
        "cmp    r11, lr\n\t" \
        "bge    13f\n\t" \
        OFF_ASM \
        "ldr    r11, [r3, r11]\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "movs   r12, r11, lsr #27\n\t" \
        "beq    12f\n\t" \
        "bic    r11, r11, #0xF8000000\n\t" \
        "cmp    r12, #31\n\t" \
        "beq    11f\n\t" \
        "ldrh   lr,  [r0]\n\t" \
        "mul    r11, r11, r12\n\t" \
        "rsb    r12, r12, #32\n\t" \
        "orr    lr,  lr,  lr, lsl #16\n\t" \
        "and    lr,  lr,  r10\n\t" \
        "mla    r11, lr,  r12, r11\n\t" \
        "add    r11, r11, #0x02000000\n\t" \
        "add    r11, r11, #0x8000\n\t" \
        "add    r11, r11, #0x10\n\t" \
        "and    r11, r10, r11, lsr #5\n\t" \
        "11:\n\t" \
        "orr    r11, r11, r11, lsr #16\n\t" \
        "strh   r11, [r0]\n\t" \
        "12:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "bne    10b\n\t" \
        "b      70f\n\t" \
        "13:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "subs   r2,  r2,  #1\n\t" \
        "beq    70f\n\t" \
        "tst    r1,  #2\n\t" \
        "bne    10b\n\t" \
        "14:\n\t" \
        "cmp    r2,  #2\n\t" \
        "blt    10b\n\t" \
        "ldr    r11, [r1]\n\t" \
        "mov    lr,  r7,  asr #14\n\t" \
        "uxth   r12, r11\n\t" \
        "cmp    r12, lr\n\t" \
        "blt    10b\n\t" \
        "add    r12, r7,  r4\n\t" \
        "mov    lr,  r12, asr #14\n\t" \
        "lsr    r11, r11, #16\n\t" \
        "cmp    r11, lr\n\t" \
        "blt    15f\n\t" \
        "add    r0,  r0,  #4\n\t" \
        "add    r1,  r1,  #4\n\t" \
        "add    r7,  r12, r4\n\t" \
        "add    r8,  r8,  r5, lsl #1\n\t" \
        "add    r9,  r9,  r6, lsl #1\n\t" \
        "subs   r2,  r2,  #2\n\t" \
        "bne    14b\n\t" \
        "b      70f\n\t" \
        "15:\n\t" \
        "add    r0,  r0,  #2\n\t" \
        "add    r1,  r1,  #2\n\t" \
        "mov    r7,  r12\n\t" \
        "add    r8,  r8,  r5\n\t" \
        "add    r9,  r9,  r6\n\t" \
        "sub    r2,  r2,  #1\n\t" \
        "b      10b\n\t" \
        "70:\n\t" \
        "ldr    r2,  [sp, #8]\n\t" \
        "ldmia  r2,  {r7, r8, r9, r12}\n\t" \
        "add    r7,  r7,  #1\n\t" \
        "cmp    r7,  r8\n\t" \
        "bge    90f\n\t" \
        "str    r7,  [r2]\n\t" \
        "ldmia  sp,  {r0, r1}\n\t" \
        "add    r0,  r0,  r12, lsl #1\n\t" \
        "add    r1,  r1,  r12, lsl #1\n\t" \
        "stmia  sp,  {r0, r1}\n\t" \
        "add    lr,  r2,  #40\n\t" \
        "ldmia  lr,  {r0, r1, r8, r10, r11}\n\t" \
        "ldr    lr,  [r2, #60]\n\t" \
        "add    r0,  r10, r0\n\t" \
        "add    r1,  r11, r1\n\t" \
        "add    r8,  lr,  r8\n\t" \
        "add    lr,  r2,  #52\n\t" \
        "stmia  lr,  {r0, r1, r8}\n\t" \
        "b      1b\n\t" \
        "90:\n\t" \
        "add    sp,  sp,  #16\n\t" \
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v) \
        : \
        : "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory" \
    ); \
}
#else
#define BL4_DEF_SPAN_ALPHA_PK(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) { \
    const u8* const lp = (const u8*)sr->lp; \
    const s32 diz = sr->diz; \
    const u32 duu = sr->duu, dvv = sr->dvv; \
    s32 iz4 = sr->iz4; \
    u32 uu = sr->uu, vv = sr->vv; \
    for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) { \
        if ((iz4 >> 14) > *zp) { \
            u32 t = *(const u32*)(lp + OFF_FN(uu, vv)); \
            u32 a5 = t >> 27; \
            if (a5) { \
                u32 s32v = t & 0x07E0F81Fu; \
                if (a5 == 31u) *fp = (u16)(s32v | (s32v >> 16)); \
                else { \
                    u32 d565 = *fp; \
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu; \
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu; \
                    *fp = (u16)(m | (m >> 16)); \
                } \
            } \
        } \
        iz4 += diz; uu += duu; vv += dvv; \
    } \
}
#define BL4_DEF_TRI_ALPHA_PK_ARM(FN, OFF_FN, OFF_ASM) \
static BL4_NOIPA void FN(u16* fb16, const u16* zb, SceneAffLoopCtx* s) { \
    const u8* const lp = s->lp8; \
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid; \
    const int sw = s->sw; \
    const s32 dizx = s->dizx, dizy = s->dizy; \
    const u32 duu = s->duu, dvv = s->dvv, duy32 = s->duy32, dvy32 = s->dvy32; \
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot; \
    s32 xa = s->xa, xb = s->xb, slB = s->slB; \
    u32 izRow = s->izRow, uRow = s->uRow, vRow = s->vRow; \
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) { \
        if (y == ymid) { xb = xbBot; slB = slBC; } \
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa; \
        xa += slAC; xb += slB; \
        int xi0 = xl >> 16, xi1 = xr >> 16; \
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw; \
        if (xi0 < xi1) { \
            const int rowOff = y * sw + xi0; \
            u16* fp = fb16 + rowOff; \
            const u16* zp = zb + rowOff; \
            s32 iz4 = (s32)(izRow + (u32)dizx * (u32)xi0); \
            u32 uu = uRow + duu * (u32)xi0; \
            u32 vv = vRow + dvv * (u32)xi0; \
            for (u16* fpEnd = fp + (xi1 - xi0); fp < fpEnd; ++fp, ++zp) { \
                if ((iz4 >> 14) > *zp) { \
                    u32 t = *(const u32*)(lp + OFF_FN(uu, vv)); \
                    u32 a5 = t >> 27; \
                    if (a5) { \
                        u32 s32v = t & 0x07E0F81Fu; \
                        if (a5 == 31u) *fp = (u16)(s32v | (s32v >> 16)); \
                        else { \
                            u32 d565 = *fp; \
                            u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu; \
                            u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu; \
                            *fp = (u16)(m | (m >> 16)); \
                        } \
                    } \
                } \
                iz4 += dizx; uu += duu; vv += dvv; \
            } \
        } \
    } \
}
#endif
BL4_DEF_SPAN_ALPHA_PK(spanSceneAlpha16PK128, lin128_off_4b,     BL4_OFFLIN128_4B_ASM)
BL4_DEF_SPAN_ALPHA_PK(spanSceneAlpha16PK64,  lin64_off_4b,      BL4_OFFLIN64_4B_ASM)
BL4_DEF_SPAN_ALPHA_PK(spanSceneAlpha16PK32,  lin32_off_4b,      BL4_OFFLIN32_4B_ASM)
BL4_DEF_SPAN_ALPHA_PK(spanSceneAlpha16PK256, tile4x4_off256_4b, BL4_OFF256_4B_ASM)
BL4_DEF_SPAN_ALPHA_PK(spanSceneAlpha16PK512, tile4x4_off512_4b, BL4_OFF512_4B_ASM)
BL4_DEF_TRI_ALPHA_PK_ARM(triSceneAlphaPK128_ARM, lin128_off_4b,     BL4_OFFLIN128_4B_ASM)
BL4_DEF_TRI_ALPHA_PK_ARM(triSceneAlphaPK64_ARM,  lin64_off_4b,      BL4_OFFLIN64_4B_ASM)
BL4_DEF_TRI_ALPHA_PK_ARM(triSceneAlphaPK32_ARM,  lin32_off_4b,      BL4_OFFLIN32_4B_ASM)
BL4_DEF_TRI_ALPHA_PK_ARM(triSceneAlphaPK256_ARM, tile4x4_off256_4b, BL4_OFF256_4B_ASM)
BL4_DEF_TRI_ALPHA_PK_ARM(triSceneAlphaPK512_ARM, tile4x4_off512_4b, BL4_OFF512_4B_ASM)

static BL4_NOIPA void spanSceneAlpha16PKGen(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) {
    const u32* const lp = sr->lp;
    const s32 diz = sr->diz;
    const u32 duu = sr->duu, dvv = sr->dvv, maskY = sr->maskY;
    const int shX = sr->shX, rshY = sr->rshY;
    s32 iz4 = sr->iz4;
    u32 uu = sr->uu, vv = sr->vv;
    for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
        if ((iz4 >> 14) > *zp) {
            u32 t = lp[((vv >> rshY) & maskY) | (uu >> shX)];
            u32 a5 = t >> 27;
            if (a5) {
                u32 s32v = t & 0x07E0F81Fu;
                if (a5 == 31u) *fp = (u16)(s32v | (s32v >> 16));
                else {
                    u32 d565 = *fp;
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                    *fp = (u16)(m | (m >> 16));
                }
            }
        }
        iz4 += diz; uu += duu; vv += dvv;
    }
}

/* Lean 1-copy RGB565 alpha-blended scene span kernels (fallback for non-packed / sMod textures) */
template<int POW>
static BL4_NOIPA void spanSceneAlpha16K(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) {
    const u32* const lp = sr->lp;
    const s32 diz = sr->diz;
    const u32 duu = sr->duu, dvv = sr->dvv;
    s32 iz4 = sr->iz4;
    u32 uu = sr->uu, vv = sr->vv;
    const int shX = 32 - POW;
    const int rshY = 32 - 2 * POW;
    const u32 maskY = ((1u << POW) - 1u) << POW;
    for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
        if ((iz4 >> 14) > *zp) {
            u32 t = lp[((vv >> rshY) & maskY) | (uu >> shX)];
            if (t >= 0x08000000u) {
                u32 a5 = t >> 27;
                u32 s565 = ((t >> 8) & 0xF800u) | ((t >> 5) & 0x07E0u) | ((t >> 3) & 0x001Fu);
                if (a5 == 31u) *fp = (u16)s565;
                else {
                    u32 d565 = *fp;
                    u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                    *fp = (u16)(m | (m >> 16));
                }
            }
        }
        iz4 += diz; uu += duu; vv += dvv;
    }
}

static BL4_NOIPA void spanSceneAlpha16(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) {
    const u32* const lp = sr->lp;
    const s32 diz = sr->diz;
    const u32 duu = sr->duu, dvv = sr->dvv, maskY = sr->maskY;
    const int shX = sr->shX, rshY = sr->rshY;
    s32 iz4 = sr->iz4;
    u32 uu = sr->uu, vv = sr->vv;
    for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
        if ((iz4 >> 14) > *zp) {
            u32 t = lp[((vv >> rshY) & maskY) | (uu >> shX)];
            if (t >= 0x08000000u) {
                u32 a5 = t >> 27;
                u32 s565 = ((t >> 8) & 0xF800u) | ((t >> 5) & 0x07E0u) | ((t >> 3) & 0x001Fu);
                if (a5 == 31u) *fp = (u16)s565;
                else {
                    u32 d565 = *fp;
                    u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                    u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                    u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                    *fp = (u16)(m | (m >> 16));
                }
            }
        }
        iz4 += diz; uu += duu; vv += dvv;
    }
}

/* Fast 16-bit RGB565 span for colour/alpha-modulated scene sprites (Harbour smoke, Market lanterns, Rooftops glows).
 * Eliminates 32-bit rasterSceneSlow fallback on all C->sMod alpha objects -> 4x-6x faster scAl! */
static BL4_NOIPA void spanSceneAlphaMod16(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) {
    const u32* const lp = sr->lp;
    const s32 diz = sr->diz;
    const u32 duu = sr->duu, dvv = sr->dvv, maskY = sr->maskY;
    const int shX = sr->shX, rshY = sr->rshY;
    const u32 sR = sr->sR, sG = sr->sG, sB = sr->sB, sA = sr->sA;
    s32 iz4 = sr->iz4;
    u32 uu = sr->uu, vv = sr->vv;
    if (sR >= 252u && sG >= 252u && sB >= 252u) {
        for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
            if ((iz4 >> 14) > *zp) {
                u32 t = lp[((vv >> rshY) & maskY) | (uu >> shX)];
                u32 a5 = ((t >> 24) * sA) >> 11;
                if (a5) {
                    u32 s565 = ((t >> 8) & 0xF800u) | ((t >> 5) & 0x07E0u) | ((t >> 3) & 0x001Fu);
                    if (a5 >= 31u) {
                        *fp = (u16)s565;
                    } else {
                        u32 d565 = *fp;
                        u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                        u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                        u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                        *fp = (u16)(m | (m >> 16));
                    }
                }
            }
            iz4 += diz; uu += duu; vv += dvv;
        }
    } else {
        for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
            if ((iz4 >> 14) > *zp) {
                u32 t = lp[((vv >> rshY) & maskY) | (uu >> shX)];
                u32 a5 = ((t >> 24) * sA) >> 11;
                if (a5) {
                    u32 rr = (((t >> 16) & 255u) * sR) >> 8;
                    u32 gg = (((t >> 8)  & 255u) * sG) >> 8;
                    u32 bb = ((t & 255u) * sB) >> 8;
                    u32 s565 = ((rr & 0xF8u) << 8) | ((gg & 0xFCu) << 3) | (bb >> 3);
                    if (a5 >= 31u) {
                        *fp = (u16)s565;
                    } else {
                        u32 d565 = *fp;
                        u32 s32v = (s565 | (s565 << 16)) & 0x07E0F81Fu;
                        u32 d32v = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                        u32 m = ((s32v * a5 + d32v * (32u - a5) + 0x02008010u) >> 5) & 0x07E0F81Fu;
                        *fp = (u16)(m | (m >> 16));
                    }
                }
            }
            iz4 += diz; uu += duu; vv += dvv;
        }
    }
}

typedef void (*AlphaSpanFn)(u16*, const u16*, int, const AlphaSpanRun*);

static BL4_NOIPA void spanSceneAlpha16One(u16* fp, const u16* zp, int n, const AlphaSpanRun* sr) {
    const u32 t = sr->lp[0];
    const int mode = sr->shX; /* 0=raw, 1=PK, 2=sMod */
    const u32 a5 = (mode == 2) ? (((t >> 24) * sr->sA) >> 11) : (t >> 27);
    if (!a5) return;
    u32 sp32, s565;
    if (mode == 1) {
        sp32 = t & 0x07E0F81Fu;
        s565 = (sp32 | (sp32 >> 16)) & 0xFFFFu;
    } else if (mode == 2) {
        u32 rr = (((t >> 16) & 255u) * sr->sR) >> 8;
        u32 gg = (((t >> 8)  & 255u) * sr->sG) >> 8;
        u32 bb = ((t & 255u) * sr->sB) >> 8;
        s565 = ((rr & 0xF8u) << 8) | ((gg & 0xFCu) << 3) | (bb >> 3);
        sp32 = (s565 | (s565 << 16)) & 0x07E0F81Fu;
    } else {
        s565 = ((t >> 8) & 0xF800u) | ((t >> 5) & 0x07E0u) | ((t >> 3) & 0x001Fu);
        sp32 = (s565 | (s565 << 16)) & 0x07E0F81Fu;
    }
    const u32 ia5 = 32u - a5;
    const s32 diz = sr->diz;
    s32 iz4 = sr->iz4;
    for (u16* fpEnd = fp + n; fp < fpEnd; ++fp, ++zp) {
        if ((iz4 >> 14) > *zp) {
            if (a5 >= 31u) *fp = (u16)s565;
            else {
                u32 d565 = *fp;
                u32 d32 = (d565 | (d565 << 16)) & 0x07E0F81Fu;
                u32 m = ((sp32 * a5 + d32 * ia5 + 0x02008010u) >> 5) & 0x07E0F81Fu;
                *fp = (u16)(m | (m >> 16));
            }
        }
        iz4 += diz;
    }
}

/* Setup alpha mip level + return integer spanMode (direct BL dispatch -> ZERO indirect BLX mispredicts!) */
static BL4_NOINLINE int setupAlphaSpanMode(const BL4Ctx* C, const BL4STex* T, int lev, AlphaSpanRun* asr) {
    const u32* lp = (const u32*)T->lev[lev];
    asr->lp = lp;
    if (!lp) return -1;
    int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
    const int isPK = (T->flags & 32) ? 1 : 0;
    const int pkTiled = (T->flags & 64) ? 1 : 0;
    if (lw < 1 || lh < 1) {
        asr->shX = C->sMod ? 2 : (isPK ? 1 : 0);
        return 10;
    }
    asr->maskY = (u32)((1 << lh) - 1) << lw;
    asr->shX = 32 - lw;
    asr->rshY = 32 - lh - lw;
    if (C->sMod) return 0;
    if (isPK) {
        if (pkTiled && lw == 9 && lh == 9) return 1;
        if (pkTiled && lw == 8 && lh == 8) return 2;
        if (lw == 7 && lh == 7) return 3;
        if (lw == 6 && lh == 6) return 4;
        if (lw == 5 && lh == 5) return 5;
        return 6;
    }
    if (lw == 7 && lh == 7) return 7;
    if (lw == 8 && lh == 8) return 8;
    if (lw == 9 && lh == 9) return 9;
    return 11;
}

static inline void dispatchAlphaSpan(u16* fp, const u16* zp, int n, const AlphaSpanRun* asr, int sm) {
    if (__builtin_expect(sm == 1, 1))      spanSceneAlpha16PK512(fp, zp, n, asr);
    else if (sm == 2)                      spanSceneAlpha16PK256(fp, zp, n, asr);
    else if (sm == 3)                      spanSceneAlpha16PK128(fp, zp, n, asr);
    else if (sm == 4)                      spanSceneAlpha16PK64(fp, zp, n, asr);
    else if (sm == 5)                      spanSceneAlpha16PK32(fp, zp, n, asr);
    else if (sm == 6)                      spanSceneAlpha16PKGen(fp, zp, n, asr);
    else if (sm == 0)                      spanSceneAlphaMod16(fp, zp, n, asr);
    else if (sm == 7)                      spanSceneAlpha16K<7>(fp, zp, n, asr);
    else if (sm == 8)                      spanSceneAlpha16K<8>(fp, zp, n, asr);
    else if (sm == 9)                      spanSceneAlpha16K<9>(fp, zp, n, asr);
    else if (sm == 10)                     spanSceneAlpha16One(fp, zp, n, asr);
    else                                   spanSceneAlpha16(fp, zp, n, asr);
}

static BL4_NOINLINE void rasterSceneAlphaAff16Cold(BL4Ctx* C, const SceneAffLoopCtx* lc, const BL4STex* T, int lev) {
    AlphaSpanRun asr;
    asr.diz = lc->dizx; asr.duu = lc->duu; asr.dvv = lc->dvv;
    asr.sR = (u32)C->sR; asr.sG = (u32)C->sG; asr.sB = (u32)C->sB; asr.sA = (u32)C->sA;
    int sm = setupAlphaSpanMode(C, T, lev, &asr);
    if (sm < 0) return;
    const s32 ys = lc->ys, ye = lc->ye, ymid = lc->ymid;
    const int sw = lc->sw;
    const s32 dizx = lc->dizx, dizy = lc->dizy;
    const u32 duu = lc->duu, dvv = lc->dvv, duy32 = lc->duy32, dvy32 = lc->dvy32;
    const s32 slAC = lc->slAC, slBC = lc->slBC, xbBot = lc->xbBot;
    s32 xa = lc->xa, xb = lc->xb, slB = lc->slB;
    u32 izRow = lc->izRow, uRow = lc->uRow, vRow = lc->vRow;
    int pix = 0;
    C->st.trisDrawn++;
    for (int y = ys; y < ye; ++y, izRow += (u32)dizy, uRow += duy32, vRow += dvy32) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        const int rowOff = y * sw + xi0;
        const int len = xi1 - xi0;
        pix += len;
        asr.iz4 = (s32)(izRow + (u32)dizx * (u32)xi0);
        asr.uu = uRow + duu * (u32)xi0;
        asr.vv = vRow + dvv * (u32)xi0;
        dispatchAlphaSpan(C->fb16 + rowOff, C->zb + rowOff, len, &asr, sm);
    }
    C->st.pixels += pix;
}

/* Split lean 16-bit alpha-blended scene rasterizer (v0.45.0: Phase 1/2 split + PK64/32 whole-tri ASM + cold tail!) */
static BL4_NOINLINE void rasterSceneAlphaAff16(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const s32 ys = st->ys, ye = st->ye;
    const BL4STex* T = st->T;
    const int sw = st->sw;
    SceneAffLoopCtx lc;
    lc.ys = ys; lc.ye = ye; lc.sw = sw;
    int lev;
    {
        s32 dizx, dizy, dux, duy, dvx, dvy;
        const s32 X0q = A->sx >> 12, Y0q = A->sy >> 12;
        const s32 dx1 = (B->sx >> 12) - X0q, dx2 = (D->sx >> 12) - X0q;
        const s32 dy1 = (B->sy >> 12) - Y0q, dy2 = (D->sy >> 12) - Y0q;
        const s32 diz1r = B->iz - A->iz, diz2r = D->iz - A->iz;
        const s32 du1 = B->u - A->u, du2 = D->u - A->u;
        const s32 dv1 = B->v - A->v, dv2 = D->v - A->v;
        if ((u32)(dx1 + 2048) < 4096u && (u32)(dx2 + 2048) < 4096u &&
            (u32)(dy1 + 2048) < 4096u && (u32)(dy2 + 2048) < 4096u &&
            (u32)(diz1r + 262144) < 524288u && (u32)(diz2r + 262144) < 524288u &&
            (u32)(du1 + 262144) < 524288u && (u32)(du2 + 262144) < 524288u &&
            (u32)(dv1 + 262144) < 524288u && (u32)(dv2 + 262144) < 524288u) {
            s32 ar = smulbb(dx1, dy2) - smulbb(dx2, dy1);
            if (ar >= 0) return;
            const u32 ua = (u32)(-ar);
            const int lz = clz32(ua);
            const u32 rq = rcp61f(ua << lz);
            const int sh0 = 53 - lz;
            dizx = grad32_pos(diz2r * dy1 - diz1r * dy2, rq, sh0);
            dizy = grad32_pos(diz1r * dx2 - diz2r * dx1, rq, sh0);
            dux  = grad32_pos(du2 * dy1 - du1 * dy2, rq, sh0);
            duy  = grad32_pos(du1 * dx2 - du2 * dx1, rq, sh0);
            dvx  = grad32_pos(dv2 * dy1 - dv1 * dy2, rq, sh0);
            dvy  = grad32_pos(dv1 * dx2 - dv2 * dx1, rq, sh0);
        } else {
            s32 g6[6];
            if (!computeSceneAffGrads64(A, B, D, st->area, g6)) return;
            dizx = g6[0]; dizy = g6[1]; dux = g6[2]; duy = g6[3]; dvx = g6[4]; dvy = g6[5];
        }
        lev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
        const u8* lp8 = T->lev[lev];
        if (!lp8) return;
        int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0;
        const s32 dx4 = 8 - X0q, dy4 = (ys << 4) + 8 - Y0q;
        lc.lp8 = lp8; lc.lw = lw; lc.lh = lh; lc.texMode = 0;
        lc.dizx = dizx; lc.dizy = dizy;
        lc.duu = (u32)dux << 12; lc.dvv = (u32)dvx << 12;
        lc.duy32 = (u32)duy << 12; lc.dvy32 = (u32)dvy << 12;
        lc.izRow = (u32)(A->iz << 4) + (u32)(((s64)dx4 * dizx) >> 4) + (u32)(((s64)dy4 * dizy) >> 4);
        lc.uRow  = ((u32)A->u << 16) + ((((u32)dx4 * (u32)dux) + ((u32)dy4 * (u32)duy)) << 8);
        lc.vRow  = ((u32)A->v << 16) + ((((u32)dx4 * (u32)dvx) + ((u32)dy4 * (u32)dvy)) << 8);
    }
    const s32 ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope4((c_->sx - a_->sx) >> 12, (c_->sy - a_->sy) >> 12);
    const s32 slAB = (ys < ymid) ? edgeSlope4((b_->sx - a_->sx) >> 12, (b_->sy - a_->sy) >> 12) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope4((c_->sx - b_->sx) >> 12, (c_->sy - b_->sy) >> 12) : 0;
    const s32 dyTopA4 = (ys << 4) + 8 - (a_->sy >> 12);
    const s32 asx = a_->sx + 0x7FFF, bsx = b_->sx + 0x7FFF;
    lc.ymid = ymid;
    lc.xa = asx + (s32)(((s64)dyTopA4 * slAC) >> 4);
    lc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)(((s64)((ymid << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4)) : 0;
    lc.xb = (ys < ymid) ? (asx + (s32)(((s64)dyTopA4 * slAB) >> 4))
                        : (bsx + (s32)(((s64)((ys << 4) + 8 - (b_->sy >> 12)) * slBC) >> 4));
    lc.slAC = slAC; lc.slB = (ys < ymid) ? slAB : slBC; lc.slBC = slBC;

    const int isPK = (T->flags & 32) ? 1 : 0;
    const int pkTiled = (T->flags & 64) ? 1 : 0;
    const int lw = lc.lw, lh = lc.lh;
    if (!C->sMod && isPK && lw == lh && ((lw >= 5 && lw <= 7) || (pkTiled && (lw == 8 || lw == 9)))) {
        C->st.trisDrawn++;
        C->st.pixels += (int)((-st->area) >> 33);
        if (lw == 7)      triSceneAlphaPK128_ARM(C->fb16, C->zb, &lc);
        else if (lw == 8) triSceneAlphaPK256_ARM(C->fb16, C->zb, &lc);
        else if (lw == 9) triSceneAlphaPK512_ARM(C->fb16, C->zb, &lc);
        else if (lw == 6) triSceneAlphaPK64_ARM(C->fb16, C->zb, &lc);
        else              triSceneAlphaPK32_ARM(C->fb16, C->zb, &lc);
        return;
    }
    rasterSceneAlphaAff16Cold(C, &lc, T, lev);
}

/* Split lean perspective alpha scanline loop (v0.45.0: hoisted diz, subspan vis-skip preserved, cached direct-BL spanMode, PK64/32!) */
static BL4_NOINLINE void perspAlphaLoop16(BL4Ctx* C, const ScenePerspLoopCtx* s) {
    const s32 ys = s->ys, ye = s->ye, ymid = s->ymid;
    const int sw = s->sw, fixedLev = s->fixedLev;
    const BL4STex* const T = s->T;
    const s32 slAC = s->slAC, slBC = s->slBC, xbBot = s->xbBot;
    const s32 gx0 = s->gx0, gx1 = s->gx1, gx2 = s->gx2;
    const s32 gy0 = s->gy0, gy1 = s->gy1, gy2 = s->gy2;
    const s32 diz = gx0 >> GF;
    const s32 dizCeil = (gx0 + ((1 << GF) - 1)) >> GF;
    const s64 absGx0 = gx0 < 0 ? -(s64)gx0 : (s64)gx0;
    const s64 gxH16 = absGx0 << 4;
    const s64 gxH64 = gxH16 << 6;
    s32 xa = s->xa, xb = s->xb, slB = s->slB;
    s64 r0 = s->r0, r1 = s->r1, r2 = s->r2;
    C->st.trisDrawn++;
    u32 myQ10 = 0; int pix = 0, lodNext = 0;
    AlphaSpanRun asr;
    asr.diz = diz;
    asr.sR = (u32)C->sR; asr.sG = (u32)C->sG; asr.sB = (u32)C->sB; asr.sA = (u32)C->sA;
    int fixedSm = -1, curSm = -1, prevLev = -1;
    if (fixedLev >= 0) {
        fixedSm = setupAlphaSpanMode(C, T, fixedLev, &asr);
        if (fixedSm < 0) return;
    }
    for (int y = ys; y < ye; ++y, r0 += gy0, r1 += gy1, r2 += gy2) {
        if (y == ymid) { xb = xbBot; slB = slBC; }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += slB;
        int xi0 = xl >> 16, xi1 = xr >> 16;
        if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw;
        if (xi0 >= xi1) continue;
        const u16* zbr = C->zb + y * sw;
        s64 r0x = r0 + (s64)gx0 * xi0;
        s32 izs = (s32)(r0x >> GF);
        {
            s32 zB = izs + 256;
            if ((zB >> 14) <= zbr[xi0]) {
                do { ++xi0; zB += dizCeil; } while (xi0 < xi1 && (zB >> 14) <= zbr[xi0]);
                if (xi0 >= xi1) continue;
                r0x = r0 + (s64)gx0 * xi0;
                izs = (s32)(r0x >> GF);
            }
        }
        {
            s32 zBR = (s32)((r0 + (s64)gx0 * (xi1 - 1)) >> GF) + 256;
            if ((zBR >> 14) <= zbr[xi1 - 1]) {
                do { --xi1; zBR -= diz; } while (xi1 > xi0 && (zBR >> 14) <= zbr[xi1 - 1]);
                if (xi0 >= xi1) continue;
            }
        }
        const int len = xi1 - xi0;
        s64 r1x = r1 + (s64)gx1 * xi0, r2x = r2 + (s64)gx2 * xi0;
        s32 us = 0, vs = 0; int haveStart = 0;
        u16* fbr16 = C->fb16 + y * sw;
        int sN = 16;
        if (izs > 0) {
            const s64 lim = (s64)izs << GF;
            if (gxH16 * len < lim) sN = (len <= 32) ? len : 32; /* cap at 32 so occluded fighter middle skips! */
            else if (gxH64 < lim) sN = 32;
        }
        int x = xi0;
        while (x < xi1) {
            int n = xi1 - x; if (n > sN) n = sN;
            s64 r0e = r0x + (s64)gx0 * n;
            s32 ize = (s32)(r0e >> GF);
            if (sN < len && (izs >> 14) <= zbr[x]) {
                int vis = 0;
                s32 zz = izs + diz;
                for (int i = 1; i < n; ++i, zz += diz) {
                    if ((zz >> 14) > zbr[x + i]) { vis = 1; break; }
                }
                if (!vis) { x += n; r0x = r0e; r1x += (s64)gx1 * n; r2x += (s64)gx2 * n; izs = ize; haveStart = 0; continue; }
            }
            s64 r1e = r1x + (s64)gx1 * n, r2e = r2x + (s64)gx2 * n;
            s32 ue, ve;
            if (!haveStart) uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
            uvdiv((s32)(r1e >> GF), (s32)(r2e >> GF), ize >> 4, &ue, &ve);
            u32 duu, dvv; s32 du, dv;
            spanStepUV(ue - us, ve - vs, n, &duu, &dvv, &du, &dv);
            int sm = fixedSm;
            if (sm < 0) {
                if (y >= lodNext) {
                    myQ10 = computePerspMyQ10(r0x, r1x, r2x, gy0, gy1, gy2, us, vs, T->lw, T->lh);
                    lodNext = y + 8;
                }
                const int lev = fastSpanMipClz(du, dv, myQ10, T->lw, T->lh, T->nlev, C->lodBias);
                if (lev != prevLev) { prevLev = lev; curSm = setupAlphaSpanMode(C, T, lev, &asr); }
                sm = curSm;
                if (sm < 0) { x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0; continue; }
            }
            u16* fp = fbr16 + x;
            const u16* zp = zbr + x;
            x += n; pix += n;
            asr.duu = duu; asr.dvv = dvv;
            asr.iz4 = izs; asr.uu = (u32)us << 16; asr.vv = (u32)vs << 16;
            dispatchAlphaSpan(fp, zp, n, &asr, sm);
            r0x = r0e; r1x = r1e; r2x = r2e; us = ue; vs = ve; izs = ize; haveStart = 1;
        }
    }
    C->st.pixels += pix;
}

/* Split lean perspective alpha setup (v0.45.0): slashes 5,156B/396-spill monolith -> hoisted diz + fixedLev + direct-BL spanMode! */
static BL4_NOINLINE void rasterSceneAlphaPersp16(BL4Ctx* C, const SceneTri* st) {
    const TV *A = st->A, *B = st->B, *D = st->D;
    const TV *a_ = st->a_, *b_ = st->b_, *c_ = st->c_;
    const s32 ys = st->ys, ye = st->ye, izMin = st->izMin, izMax = st->izMax;
    const BL4STex* T = st->T;
    const int fastSpan = (C->sceneAffine == 1);
    ScenePerspLoopCtx pc;
    pc.ys = ys; pc.ye = ye; pc.sw = st->sw; pc.T = T; pc.fastSpan = fastSpan;
    {
        u64 a = (u64)(-st->area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
        if (an < (1u << 29)) return;
        s64 x0 = A->sx, y0 = A->sy;
        s64 ay = (s64)D->sy - y0, by = (s64)B->sy - y0, ax = (s64)B->sx - x0, bx = (s64)D->sx - x0;
        u32 recip = rcp61((u32)(an << 2));
        s32 p0[3] = { A->iz << 4, (s32)(((s64)A->u * A->iz) >> 16), (s32)(((s64)A->v * A->iz) >> 16) };
        s32 p1[3] = { B->iz << 4, (s32)(((s64)B->u * B->iz) >> 16), (s32)(((s64)B->v * B->iz) >> 16) };
        s32 p2[3] = { D->iz << 4, (s32)(((s64)D->u * D->iz) >> 16), (s32)(((s64)D->v * D->iz) >> 16) };
        s32 gx8[3], gy8[3];
        for (int c = 0; c < 3; ++c) {
            s64 d1 = (s64)p1[c] - p0[c], d2 = (s64)p2[c] - p0[c];
            gx8[c] = gradq(d1 * ay - d2 * by, recip, k, GF, 1);
            gy8[c] = gradq(d2 * ax - d1 * bx, recip, k, GF, 1);
        }
        int fixedLev = -1;
        if ((ye - ys) <= 32 && izMax < (izMin << 1)) {
            s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u, dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
            s32 dux = gradq(du1 * ay - du2 * by, recip, k, 4, 1), duy = gradq(du2 * ax - du1 * bx, recip, k, 4, 1);
            s32 dvx = gradq(dv1 * ay - dv2 * by, recip, k, 4, 1), dvy = gradq(dv2 * ax - dv1 * bx, recip, k, 4, 1);
            fixedLev = fastMipClz(dux, duy, dvx, dvy, T->lw, T->lh, T->nlev, C->lodBias);
        }
        const s64 yc0 = ((s64)ys << 16) + 0x8000;
        const s64 dyp0 = yc0 - y0, dx0 = (s64)0x8000 - x0;
        pc.r0 = ((s64)p0[0] << GF) + ((dx0 * gx8[0]) >> 16) + ((dyp0 * gy8[0]) >> 16);
        pc.r1 = ((s64)p0[1] << GF) + ((dx0 * gx8[1]) >> 16) + ((dyp0 * gy8[1]) >> 16);
        pc.r2 = ((s64)p0[2] << GF) + ((dx0 * gx8[2]) >> 16) + ((dyp0 * gy8[2]) >> 16);
        pc.gx0 = gx8[0]; pc.gx1 = gx8[1]; pc.gx2 = gx8[2];
        pc.gy0 = gy8[0]; pc.gy1 = gy8[1]; pc.gy2 = gy8[2];
        pc.fixedLev = fixedLev;
    }
    const s32 ymid = (b_->sy + 0x7FFF) >> 16;
    const s32 slAC = edgeSlope16(c_->sx - a_->sx, c_->sy - a_->sy);
    const s32 slAB = (ys < ymid) ? edgeSlope16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    const s32 slBC = (ye > ymid) ? edgeSlope16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    const s64 yc0 = ((s64)ys << 16) + 0x8000;
    const s32 asx = a_->sx + 0x7FFF, bsx = b_->sx + 0x7FFF;
    pc.ymid = ymid;
    pc.xa = asx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    pc.xbBot = (ye > ymid && ys <= ymid) ? (bsx + (s32)((((((s64)ymid << 16) + 0x8000) - b_->sy) * slBC) >> 16)) : 0;
    pc.xb = (ys < ymid) ? (asx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                        : (bsx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    pc.slAC = slAC; pc.slB = (ys < ymid) ? slAB : slBC; pc.slBC = slBC;
    perspAlphaLoop16(C, &pc);
}

static BL4_NOINLINE void rasterSceneSlow(BL4Ctx* C, const TV* A, const TV* B, const TV* D,
                                         const TV* a_, const TV* b_, const TV* c_,
                                         s32 ys, s32 ye, s64 area, s32 minx, s32 maxx, s32 miny, s32 maxy,
                                         s32 izMin, s32 izMax, const BL4STex* T,
                                         int blend, int nodepthw, int bil, int is565, int use16, int sw);

/* Out-of-line lean scene dispatcher + tiny forced-inline 2D backface/offscreen pre-reject (ZERO code bloat in callers!) */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) void rasterScene(BL4Ctx* C, const TV* A, const TV* B, const TV* D, const BL4STex* T, int flags, int sw, int sh, int cullBack) __asm__("bl4_raster_scene_slow");
#endif
static BL4_NOIPA void rasterScene(BL4Ctx* C, const TV* A, const TV* B, const TV* D, const BL4STex* T, int flags, int sw, int sh, int cullBack) {
    s64 area = ((s64)B->sx-A->sx)*((s64)D->sy-A->sy) - ((s64)D->sx-A->sx)*((s64)B->sy-A->sy);
    if (area == 0) return;
    if (area > 0) {
        if (cullBack) return;
        const TV* t = B; B = D; D = t; area = -area;
    }
    s32 minx = A->sx, maxx = A->sx, miny = A->sy, maxy = A->sy;
    if (B->sx < minx) minx = B->sx; else if (B->sx > maxx) maxx = B->sx;
    if (D->sx < minx) minx = D->sx; else if (D->sx > maxx) maxx = D->sx;
    if (B->sy < miny) miny = B->sy; else if (B->sy > maxy) maxy = B->sy;
    if (D->sy < miny) miny = D->sy; else if (D->sy > maxy) maxy = D->sy;
    if (maxx < 0 || minx > (sw << 16) || maxy < 0 || miny > (sh << 16)) return;
    const TV *a_ = A, *b_ = B, *c_ = D, *tmp;
    if (b_->sy < a_->sy) { tmp=a_; a_=b_; b_=tmp; }
    if (c_->sy < b_->sy) { tmp=b_; b_=c_; c_=tmp; }
    if (b_->sy < a_->sy) { tmp=a_; a_=b_; b_=tmp; }
    s32 ys = (a_->sy + 0x7FFF) >> 16, ye = (c_->sy + 0x7FFF) >> 16;
    if (ys < 0) ys = 0; if (ye > sh) ye = sh;
    if (ys >= ye) return;
    int X0 = (minx + 0x7FFF) >> 16, X1 = (maxx - 0x8000) >> 16;
    if (X1 < X0) return;

    const int is565 = (T->flags & 2) ? 1 : 0;
    const int nodepthw = flags & 2;
    const int blend = (flags & 1) && !(is565 && nodepthw && !C->sMod);
    s32 izMin = A->iz < B->iz ? A->iz : B->iz; if (D->iz < izMin) izMin = D->iz;
    s32 izMax = A->iz > B->iz ? A->iz : B->iz; if (D->iz > izMax) izMax = D->iz;
    /* Closeup-only 8x8 Hi-Z occlusion reject (ONLY active when fighters cover >=48% of screen!) */
    if (g_hizValid == ((sw << 16) | sh)) {
        const int tilesX = g_hizTilesX, tilesY = g_hizTilesY;
        int tx0 = X0 >> 3, tx1 = X1 >> 3, ty0 = ys >> 3, ty1 = (ye - 1) >> 3;
        if (tx0 < 0) tx0 = 0; if (tx1 >= tilesX) tx1 = tilesX - 1;
        if (ty0 < 0) ty0 = 0; if (ty1 >= tilesY) ty1 = tilesY - 1;
        const int zTriMax = nodepthw ? 0 : ((izMax >> 10) + 2);
        int occ = 1;
        for (int ty = ty0; ty <= ty1 && occ; ++ty) {
            const u16* mnRow = g_tileMinZ + ty * tilesX;
            for (int tx = tx0; tx <= tx1; ++tx) {
                if (nodepthw ? (mnRow[tx] == 0) : ((int)mnRow[tx] < zTriMax)) { occ = 0; break; }
            }
        }
        if (occ) return;
    }
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int use16 = (C->fb16 != 0);

    if (use16 && !bil) {
        if (is565 && !blend) {
            /* 3-tier perspective threshold: L1-L2 (sceneAffine=1: zDiv=5, pxLim=40), L3-L4 (sceneAffine=2: zDiv=12, pxLim=20 -> crisp >31-35 dB!), L5-L8 (0: zDiv=16, pxLim=16) */
            const int sa = C->sceneAffine;
            const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
            const s32 pxLim = (sa == 1) ? (40 << 16) : ((sa == 2) ? (20 << 16) : (16 << 16));
            const int useAff = (((s64)(izMax - izMin) * zDiv < (s64)izMax) ||
                                ((maxx - minx) <= pxLim && (maxy - miny) <= pxLim));
            if (useAff && (!C->sMod || !nodepthw)) {
                SceneTri st = { A, B, D, a_, b_, c_, ys, ye, area, izMin, izMax, T, nodepthw, sw, 0 };
                if (!nodepthw && !C->sMod) rasterSceneAff16(C, &st);
                else rasterSceneAff16Special(C, &st);
                return;
            }
            if (!C->sMod) {
                SceneTri st = { A, B, D, a_, b_, c_, ys, ye, area, izMin, izMax, T, nodepthw, sw, 0 };
                if (nodepthw) rasterScenePerspSky16(C, &st);
                else          rasterScenePersp16(C, &st);
                return;
            }
        }
        if (!is565 && blend && !nodepthw) {
            SceneTri st = { A, B, D, a_, b_, c_, ys, ye, area, izMin, izMax, T, 0, sw, 0 };
            const int zDiv = C->sceneAffine ? 4 : 16;
            if ((s64)(izMax - izMin) * zDiv < (s64)izMax) rasterSceneAlphaAff16(C, &st);
            else                                          rasterSceneAlphaPersp16(C, &st);
            return;
        }
    }
    rasterSceneSlow(C, A, B, D, a_, b_, c_, ys, ye, area, minx, maxx, miny, maxy, izMin, izMax, T, blend, nodepthw, bil, is565, use16, sw);
}

/* Tiny 10-insn inline 2D SMULBB backface + screen-bbox pre-check -> kills ~50% dead rasterScene() calls with ZERO L1I bloat! */
static BL4_FORCEINLINE void submitSceneTri(BL4Ctx* C, const TV* A, const TV* B, const TV* D,
                                           const BL4STex* T, int flags, int sw, int sh, int cullBack) {
    if (cullBack) {
        s32 dx1 = (B->sx - A->sx) >> 12, dy1 = (B->sy - A->sy) >> 12;
        s32 dx2 = (D->sx - A->sx) >> 12, dy2 = (D->sy - A->sy) >> 12;
        if ((u32)(dx1 + 16384) < 32768u && (u32)(dx2 + 16384) < 32768u &&
            (u32)(dy1 + 16384) < 32768u && (u32)(dy2 + 16384) < 32768u) {
            if (smulbb(dx1, dy2) - smulbb(dx2, dy1) >= 0) return;
        }
    }
    if ((A->sx < 0 && B->sx < 0 && D->sx < 0) ||
        (A->sy < 0 && B->sy < 0 && D->sy < 0) ||
        (A->sx > (sw << 16) && B->sx > (sw << 16) && D->sx > (sw << 16)) ||
        (A->sy > (sh << 16) && B->sy > (sh << 16) && D->sy > (sh << 16))) return;
    rasterScene(C, A, B, D, T, flags, sw, sh, cullBack);
}

/* Cold 32-bit / bilinear / sMod scene fallback split out of rasterScene() -> shrinks hot L1-L4 dispatcher by 13.2 KB! */
static BL4_NOINLINE void rasterSceneSlow(BL4Ctx* C, const TV* A, const TV* B, const TV* D,
                                         const TV* a_, const TV* b_, const TV* c_,
                                         s32 ys, s32 ye, s64 area, s32 minx, s32 maxx, s32 miny, s32 maxy,
                                         s32 izMin, s32 izMax, const BL4STex* T,
                                         int blend, int nodepthw, int bil, int is565, int use16, int sw) {
    u64 a = (u64)(-area); int k = bitlen64(a) - 30; u64 an = k >= 0 ? (a >> k) : (a << (-k));
    if (an < (1u<<29)) return;
    int opqPlain = (!blend && !nodepthw && !C->sMod);

    if (is565 && opqPlain) {
        const int zDiv = C->sceneAffine ? 6 : 16;
        const s32 pxLim = C->sceneAffine ? (32 << 16) : (16 << 16);
        if (((s64)(izMax - izMin) * zDiv < (s64)izMax) || ((maxx - minx) <= pxLim && (maxy - miny) <= pxLim)) {
            u32 recipF = rcp61f((u32)(an << 2));
            rasterSceneAffine(C, A, B, D, a_, b_, c_, ys, ye, recipF, k, T, bil, sw);
            return;
        }
    }

    u32 recip = rcp61((u32)(an << 2));
    s64 x0 = A->sx, y0 = A->sy, x1 = B->sx, y1 = B->sy, x2 = D->sx, y2 = D->sy;
    s64 ay = y2-y0, by = y1-y0, ax = x1-x0, bx = x2-x0;
    s32 p0[3] = { A->iz<<4, (s32)(((s64)A->u * A->iz) >> 16), (s32)(((s64)A->v * A->iz) >> 16) };
    s32 p1[3] = { B->iz<<4, (s32)(((s64)B->u * B->iz) >> 16), (s32)(((s64)B->v * B->iz) >> 16) };
    s32 p2[3] = { D->iz<<4, (s32)(((s64)D->u * D->iz) >> 16), (s32)(((s64)D->v * D->iz) >> 16) };
    s32 gx8[3], gy8[3];
    for (int c = 0; c < 3; ++c) { s64 d1 = (s64)p1[c]-p0[c], d2 = (s64)p2[c]-p0[c];
        gx8[c] = gradq(d1*ay - d2*by, recip, k, GF, 1); gy8[c] = gradq(d2*ax - d1*bx, recip, k, GF, 1); }
    s32 slAC = (c_->sy != a_->sy) ? ratio16(c_->sx - a_->sx, c_->sy - a_->sy) : 0;
    s32 slAB = (b_->sy != a_->sy) ? ratio16(b_->sx - a_->sx, b_->sy - a_->sy) : 0;
    s32 slBC = (c_->sy != b_->sy) ? ratio16(c_->sx - b_->sx, c_->sy - b_->sy) : 0;
    /* Hoist mip level once per triangle for medium perspective triangles (saves myy uvdiv + per-span ilog2q4!) */
    int fixedLev = -1;
    if ((ye - ys) <= 24 && izMax < (izMin << 1)) {
        s64 du1 = (s64)B->u - A->u, du2 = (s64)D->u - A->u, dv1 = (s64)B->v - A->v, dv2 = (s64)D->v - A->v;
        s32 dux = gradq(du1*ay - du2*by, recip, k, 4, 1), duy = gradq(du2*ax - du1*bx, recip, k, 4, 1);
        s32 dvx = gradq(dv1*ay - dv2*by, recip, k, 4, 1), dvy = gradq(dv2*ax - dv1*bx, recip, k, 4, 1);
        s64 tux = ((s64)dux * T->w) >> 16, tvx = ((s64)dvx * T->h) >> 16;
        s64 tuy = ((s64)duy * T->w) >> 16, tvy = ((s64)dvy * T->h) >> 16;
        s64 mx = tux*tux + tvx*tvx, my = tuy*tuy + tvy*tvy; s64 m = mx > my ? mx : my;
        int l = (ilog2q4((u64)m) / 2) - 64 + C->lodBias;
        fixedLev = (l + 8) >> 4;
        if (l + 8 < 0 || fixedLev < 0) fixedLev = 0;
        if (fixedLev >= T->nlev) fixedLev = T->nlev - 1;
    }
    C->st.trisDrawn++;
    s64 myy = 0; int pix = 0, lodNext = 0, lastY = -1; s64 r0 = 0, r1 = 0, r2 = 0;
    s32 ymid = (b_->sy + 0x7FFF) >> 16;
    s64 yc0 = ((s64)ys << 16) + 0x8000;
    s32 xa = a_->sx + (s32)(((yc0 - a_->sy) * slAC) >> 16);
    s32 xb = (ys < ymid) ? (a_->sx + (s32)(((yc0 - a_->sy) * slAB) >> 16))
                         : (b_->sx + (s32)(((yc0 - b_->sy) * slBC) >> 16));
    int inBot = (ys >= ymid);
    for (int y = ys; y < ye; ++y) {
        if (!inBot && y >= ymid) {
            s64 ycb = ((s64)y << 16) + 0x8000;
            xb = b_->sx + (s32)(((ycb - b_->sy) * slBC) >> 16);
            inBot = 1;
        }
        s32 xl = xa < xb ? xa : xb, xr = xa < xb ? xb : xa;
        xa += slAC; xb += inBot ? slBC : slAB;
        int xi0 = (xl + 0x7FFF) >> 16, xi1 = (xr + 0x7FFF) >> 16; if (xi0 < 0) xi0 = 0; if (xi1 > sw) xi1 = sw; if (xi0 >= xi1) continue;
        if (lastY < 0) { s64 dyp = (((s64)y << 16) + 0x8000) - y0; r0 = ((s64)p0[0] << GF) + ((dyp * gy8[0]) >> 16); r1 = ((s64)p0[1] << GF) + ((dyp * gy8[1]) >> 16); r2 = ((s64)p0[2] << GF) + ((dyp * gy8[2]) >> 16); }
        else { int dy = y - lastY; r0 += (s64)gy8[0] * dy; r1 += (s64)gy8[1] * dy; r2 += (s64)gy8[2] * dy; }   /* rows step by exactly gy (integer) */
        lastY = y;
        s64 dxp = (((s64)xi0 << 16) + 0x8000) - x0;
        s64 r0x = r0 + ((dxp * gx8[0]) >> 16), r1x = r1 + ((dxp * gx8[1]) >> 16), r2x = r2 + ((dxp * gx8[2]) >> 16);
        s32 izs = (s32)(r0x >> GF), us = 0, vs = 0; int haveStart = 0;
        u32* fbr = use16 ? 0 : (C->fb + y * sw);
        u16* fbr16 = use16 ? (C->fb16 + y * sw) : 0;
        u16* zbr = C->zb + y * sw; int x = xi0;
        /* adaptive span length: perspective changes slowly -> 16/32 px spans */
        int sN = 16; if (izs > 0) { s64 dz = gx8[0] < 0 ? -(s64)gx8[0] : (s64)gx8[0], lim = ((s64)izs << GF);
            if (dz * 32 * 24 < lim) sN = 32; else if (dz * 16 * 20 > lim) sN = 8; }
        while (x < xi1) {
            int n = xi1 - x; if (n > sN) n = sN; s32 ue, ve;
            s64 r0e = r0x + (s64)gx8[0] * n, r1e = r1x + (s64)gx8[1] * n, r2e = r2x + (s64)gx8[2] * n;
            s32 ize = (s32)(r0e >> GF);
            s32 diz = rcpSpan(ize - izs, n);
            int vis = 0, allVis = 1;
            if (nodepthw) {
                for (int i = 0; i < n; ++i) { if (zbr[x+i] == 0) { vis = 1; break; } }
                allVis = 0;
            } else {
                s32 zz = izs;
                for (int i = 0; i < n; ++i) {
                    if ((zz >> 14) > zbr[x+i]) vis = 1; else allVis = 0;
                    if (vis && !allVis) break;
                    zz += diz;
                }
            }
            if (!vis) { x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0; continue; }          /* span completely hidden: no uv / LOD work at all */
            if (!haveStart) uvdiv((s32)(r1x >> GF), (s32)(r2x >> GF), izs >> 4, &us, &vs);
            uvdiv((s32)(r1e >> GF), (s32)(r2e >> GF), ize >> 4, &ue, &ve);
            s32 du = rcpSpan(ue - us, n), dv = rcpSpan(ve - vs, n);
            int lev = fixedLev;
            if (lev < 0) {
                if (y >= lodNext) {                /* vertical texel derivative for the LOD: recomputed every 8th scanline */
                    s32 u1s, v1s; uvdiv((s32)((r1x + gy8[1]) >> GF), (s32)((r2x + gy8[2]) >> GF), (s32)((r0x + gy8[0]) >> GF) >> 4, &u1s, &v1s);
                    s64 tuy = ((s64)(u1s - us) * T->w) >> 12, tvy = ((s64)(v1s - vs) * T->h) >> 12; myy = tuy*tuy + tvy*tvy; lodNext = y + 8;
                }
                s64 tux = ((s64)du * T->w) >> 12, tvx = ((s64)dv * T->h) >> 12; s64 mxx = tux*tux + tvx*tvx; s64 m = mxx > myy ? mxx : myy;
                int l = (ilog2q4((u64)m) / 2) - 64 + C->lodBias; lev = (l + 8) >> 4; if (l + 8 < 0 || lev < 0) lev = 0; if (lev >= T->nlev) lev = T->nlev - 1;
            }
            int lw = T->lw - lev, lh = T->lh - lev; if (lw < 0) lw = 0; if (lh < 0) lh = 0; int wm = (1 << lw) - 1, hm = (1 << lh) - 1;
            const u8* levPtr = T->lev[lev];
            if (!levPtr) { x += n; r0x = r0e; r1x = r1e; r2x = r2e; izs = ize; haveStart = 0; continue; }
            s32 iz4 = izs, u = us, v = vs;
            const int isTiled565 = (is565 && lw >= 2 && lh >= 2 && !((T->flags & 16) && lw <= 7 && lh <= 7));
            if (is565 && opqPlain && lw >= 2 && lh >= 2 && !isTiled565) {
                const u16* lp16 = (const u16*)levPtr;
                const int shX = 32 - lw, shY = 32 - lh;
                const u32 duu = (u32)(rcpSpan40(ue - us, n) >> 8), dvv = (u32)(rcpSpan40(ve - vs, n) >> 8);
                if (!bil) {
                    u32 uu = (u32)u << 16, vv = (u32)v << 16;
                    for (int i = 0; i < n; ++i, ++x) {
                        int zq = iz4 >> 14;
                        if (allVis || zq > zbr[x]) {
                            u16 c16 = lp16[((int)(vv >> shY) << lw) + (int)(uu >> shX)];
                            if (use16) fbr16[x] = c16; else fbr[x] = rgb565_to_888(c16);
                            zbr[x] = (u16)zq; ++pix;
                        }
                        iz4 += diz; uu += duu; vv += dvv;
                    }
                } else {
                    const int fshX = 27 - lw, fshY = 27 - lh;
                    u32 uu = ((u32)u << 16) - (1u << (31 - lw)) + (1u << (26 - lw));
                    u32 vv = ((u32)v << 16) - (1u << (31 - lh)) + (1u << (26 - lh));
                    for (int i = 0; i < n; ++i, ++x) {
                        int zq = iz4 >> 14;
                        if (allVis || zq > zbr[x]) {
                            int x0_ = (int)(uu >> shX), y0_ = (int)(vv >> shY);
                            int x1_ = (x0_ + 1) & wm, y1_ = (y0_ + 1) & hm;
                            u32 fx5 = (uu >> fshX) & 31u, fy5 = (vv >> fshY) & 31u;
                            const u16* r0p = lp16 + (y0_ << lw);
                            const u16* r1p = lp16 + (y1_ << lw);
                            if (use16) fbr16[x] = bilerp565_to_565(r0p[x0_], r0p[x1_], r1p[x0_], r1p[x1_], fx5, fy5);
                            else fbr[x] = bilerp565_to_888(r0p[x0_], r0p[x1_], r1p[x0_], r1p[x1_], fx5, fy5);
                            zbr[x] = (u16)zq; ++pix;
                        }
                        iz4 += diz; uu += duu; vv += dvv;
                    }
                }
            } else if (is565 && opqPlain && isTiled565) {
                const u16* lp16 = (const u16*)levPtr;
                const int shX = 32 - lw, shY = 32 - lh;
                const u32 duu = (u32)(rcpSpan40(ue - us, n) >> 8), dvv = (u32)(rcpSpan40(ve - vs, n) >> 8);
                if (!bil) {
                    /* FAST PATH A: 4x4 tiled RGB565 opaque nearest with 32-bit unsigned wrap UV + allVis + native fb16 direct copy! */
                    u32 uu = (u32)u << 16, vv = (u32)v << 16;
                    if (use16) {
                        if (allVis) {
                            for (int i = 0; i < n; ++i, ++x) {
                                int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                fbr16[x] = lp16[tile4x4_idx(tx, ty, lw)];
                                zbr[x] = (u16)(iz4 >> 14);
                                iz4 += diz; uu += duu; vv += dvv;
                            }
                            pix += n;
                        } else {
                            for (int i = 0; i < n; ++i, ++x) {
                                int zq = iz4 >> 14;
                                if (zq > zbr[x]) {
                                    int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                    fbr16[x] = lp16[tile4x4_idx(tx, ty, lw)];
                                    zbr[x] = (u16)zq; ++pix;
                                }
                                iz4 += diz; uu += duu; vv += dvv;
                            }
                        }
                    } else if (allVis) {
                        for (int i = 0; i < n; ++i, ++x) {
                            int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                            fbr[x] = rgb565_to_888(lp16[tile4x4_idx(tx, ty, lw)]);
                            zbr[x] = (u16)(iz4 >> 14);
                            iz4 += diz; uu += duu; vv += dvv;
                        }
                        pix += n;
                    } else {
                        for (int i = 0; i < n; ++i, ++x) {
                            int zq = iz4 >> 14;
                            if (zq > zbr[x]) {
                                int tx = (int)(uu >> shX), ty = (int)(vv >> shY);
                                fbr[x] = rgb565_to_888(lp16[tile4x4_idx(tx, ty, lw)]);
                                zbr[x] = (u16)zq; ++pix;
                            }
                            iz4 += diz; uu += duu; vv += dvv;
                        }
                    }
                } else {
                    /* FAST PATH B: 4x4 tiled RGB565 opaque bilinear */
                    const int fshX = 27 - lw, fshY = 27 - lh;
                    u32 uu = ((u32)u << 16) - (1u << (31 - lw)) + (1u << (26 - lw));
                    u32 vv = ((u32)v << 16) - (1u << (31 - lh)) + (1u << (26 - lh));
                    if (allVis) {
                        for (int i = 0; i < n; ++i, ++x) {
                            int x0_ = (int)(uu >> shX), y0_ = (int)(vv >> shY);
                            u32 fx5 = (uu >> fshX) & 31u, fy5 = (vv >> fshY) & 31u;
                            u16 c00, c10, c01, c11;
                            if (((x0_ & 3) < 3) & ((y0_ & 3) < 3)) {
                                const u16* tp = lp16 + tile4x4_idx(x0_, y0_, lw);
                                c00 = tp[0]; c10 = tp[1]; c01 = tp[4]; c11 = tp[5];
                            } else {
                                int x1_ = (x0_ + 1) & wm, y1_ = (y0_ + 1) & hm;
                                c00 = lp16[tile4x4_idx(x0_, y0_, lw)];
                                c10 = lp16[tile4x4_idx(x1_, y0_, lw)];
                                c01 = lp16[tile4x4_idx(x0_, y1_, lw)];
                                c11 = lp16[tile4x4_idx(x1_, y1_, lw)];
                            }
                            if (use16) fbr16[x] = bilerp565_to_565(c00, c10, c01, c11, fx5, fy5);
                            else fbr[x] = bilerp565_to_888(c00, c10, c01, c11, fx5, fy5);
                            zbr[x] = (u16)(iz4 >> 14);
                            iz4 += diz; uu += duu; vv += dvv;
                        }
                        pix += n;
                    } else {
                        for (int i = 0; i < n; ++i, ++x) {
                            int zq = iz4 >> 14;
                            if (zq > zbr[x]) {
                                int x0_ = (int)(uu >> shX), y0_ = (int)(vv >> shY);
                                u32 fx5 = (uu >> fshX) & 31u, fy5 = (vv >> fshY) & 31u;
                                u16 c00, c10, c01, c11;
                                if (((x0_ & 3) < 3) & ((y0_ & 3) < 3)) {
                                    const u16* tp = lp16 + tile4x4_idx(x0_, y0_, lw);
                                    c00 = tp[0]; c10 = tp[1]; c01 = tp[4]; c11 = tp[5];
                                } else {
                                    int x1_ = (x0_ + 1) & wm, y1_ = (y0_ + 1) & hm;
                                    c00 = lp16[tile4x4_idx(x0_, y0_, lw)];
                                    c10 = lp16[tile4x4_idx(x1_, y0_, lw)];
                                    c01 = lp16[tile4x4_idx(x0_, y1_, lw)];
                                    c11 = lp16[tile4x4_idx(x1_, y1_, lw)];
                                }
                                if (use16) fbr16[x] = bilerp565_to_565(c00, c10, c01, c11, fx5, fy5);
                                else fbr[x] = bilerp565_to_888(c00, c10, c01, c11, fx5, fy5);
                                zbr[x] = (u16)zq; ++pix;
                            }
                            iz4 += diz; uu += duu; vv += dvv;
                        }
                    }
                }
            } else if (!is565 && opqPlain) {
                const u32* lp = (const u32*)levPtr;
                if (!bil) {
                    int ush = 16 - lw, vsh = 16 - lh;
                    if (allVis) {
                        for (int i = 0; i < n; ++i, ++x) {
                            u32 px = lp[(((v >> vsh) & hm) << lw) + ((u >> ush) & wm)];
                            if (use16) fbr16[x] = rgb888_to_565(px); else fbr[x] = px & 0x00FFFFFFu;
                            zbr[x] = (u16)(iz4 >> 14);
                            iz4 += diz; u += du; v += dv;
                        }
                        pix += n;
                    } else {
                        for (int i = 0; i < n; ++i, ++x) {
                            int zq = iz4 >> 14;
                            if (zq > zbr[x]) {
                                u32 px = lp[(((v >> vsh) & hm) << lw) + ((u >> ush) & wm)];
                                if (use16) fbr16[x] = rgb888_to_565(px); else fbr[x] = px & 0x00FFFFFFu;
                                zbr[x] = (u16)zq; ++pix;
                            }
                            iz4 += diz; u += du; v += dv;
                        }
                    }
                } else {
                    for (int i = 0; i < n; ++i, ++x) {
                        int zq = iz4 >> 14;
                        if (zq > zbr[x]) {
                            int ut = tc8(u, lw) - 128, vt = tc8(v, lh) - 128;
                            int x0_ = (ut >> 8) & wm, x1_ = (x0_ + 1) & wm, y0_ = (vt >> 8) & hm, y1_ = (y0_ + 1) & hm;
                            u32 fx = (u32)(ut & 255), fy = (u32)(vt & 255);
                            u32 t = lerp8(lerp8(lp[(y0_<<lw)+x0_], lp[(y0_<<lw)+x1_], fx), lerp8(lp[(y1_<<lw)+x0_], lp[(y1_<<lw)+x1_], fx), fy);
                            if (use16) fbr16[x] = rgb888_to_565(t); else fbr[x] = t & 0x00FFFFFFu;
                            zbr[x] = (u16)zq; ++pix;
                        }
                        iz4 += diz; u += du; v += dv;
                    }
                }
            } else {
                const u32* lp = (const u32*)levPtr;
                const u16* lp16 = (const u16*)levPtr;
                const int tiled = (is565 && lw >= 2 && lh >= 2 && !((T->flags & 16) && lw <= 7 && lh <= 7));
                const int isPK = (!is565 && (T->flags & 32)) ? 1 : 0;
                const int pkTiled = (isPK && (T->flags & 64) && lw == lh && (lw == 8 || lw == 9)) ? 1 : 0;
                for (int i = 0; i < n; ++i, ++x) {
                    int zq = iz4 >> 14;
                    if (nodepthw ? (zbr[x] == 0) : (zq > zbr[x])) {
                        if (is565 && !blend && !C->sMod && use16) {
                            if (bil) {
                                int ut = tc8(u, lw) - 128, vt = tc8(v, lh) - 128;
                                int x0_ = (ut >> 8) & wm, x1_ = (x0_ + 1) & wm, y0_ = (vt >> 8) & hm, y1_ = (y0_ + 1) & hm;
                                u32 fx5 = (u32)(((ut & 255) + 4) >> 3), fy5 = (u32)(((vt & 255) + 4) >> 3);
                                u16 c00 = tiled ? lp16[tile4x4_idx(x0_, y0_, lw)] : lp16[(y0_<<lw)+x0_];
                                u16 c10 = tiled ? lp16[tile4x4_idx(x1_, y0_, lw)] : lp16[(y0_<<lw)+x1_];
                                u16 c01 = tiled ? lp16[tile4x4_idx(x0_, y1_, lw)] : lp16[(y1_<<lw)+x0_];
                                u16 c11 = tiled ? lp16[tile4x4_idx(x1_, y1_, lw)] : lp16[(y1_<<lw)+x1_];
                                fbr16[x] = bilerp565_to_565(c00, c10, c01, c11, fx5, fy5);
                            } else {
                                int tx = (u >> (16 - lw)) & wm, ty = (v >> (16 - lh)) & hm;
                                fbr16[x] = tiled ? lp16[tile4x4_idx(tx, ty, lw)] : lp16[(ty<<lw)+tx];
                            }
                            if (!nodepthw) zbr[x] = (u16)zq;
                            ++pix;
                            goto skip;
                        }
                        u32 t;
                        if (is565) {
                            if (bil) {
                                int ut = tc8(u, lw) - 128, vt = tc8(v, lh) - 128;
                                int x0_ = (ut >> 8) & wm, x1_ = (x0_ + 1) & wm, y0_ = (vt >> 8) & hm, y1_ = (y0_ + 1) & hm;
                                u32 fx5 = (u32)(((ut & 255) + 4) >> 3), fy5 = (u32)(((vt & 255) + 4) >> 3);
                                u16 c00 = tiled ? lp16[tile4x4_idx(x0_, y0_, lw)] : lp16[(y0_<<lw)+x0_];
                                u16 c10 = tiled ? lp16[tile4x4_idx(x1_, y0_, lw)] : lp16[(y0_<<lw)+x1_];
                                u16 c01 = tiled ? lp16[tile4x4_idx(x0_, y1_, lw)] : lp16[(y1_<<lw)+x0_];
                                u16 c11 = tiled ? lp16[tile4x4_idx(x1_, y1_, lw)] : lp16[(y1_<<lw)+x1_];
                                t = 0xFF000000u | bilerp565_to_888(c00, c10, c01, c11, fx5, fy5);
                            } else {
                                int tx = (u >> (16 - lw)) & wm, ty = (v >> (16 - lh)) & hm;
                                t = 0xFF000000u | rgb565_to_888(tiled ? lp16[tile4x4_idx(tx, ty, lw)] : lp16[(ty<<lw)+tx]);
                            }
                        } else if (bil) {
                            int ut = tc8(u, lw) - 128, vt = tc8(v, lh) - 128; int x0_ = (ut >> 8) & wm, x1_ = (x0_ + 1) & wm, y0_ = (vt >> 8) & hm, y1_ = (y0_ + 1) & hm; u32 fx = ut & 255, fy = vt & 255;
                            if (isPK) {
                                u32 c00 = unpackAlphaPK(pkTiled ? lp[tile4x4_idx(x0_, y0_, lw)] : lp[(y0_<<lw)+x0_]);
                                u32 c10 = unpackAlphaPK(pkTiled ? lp[tile4x4_idx(x1_, y0_, lw)] : lp[(y0_<<lw)+x1_]);
                                u32 c01 = unpackAlphaPK(pkTiled ? lp[tile4x4_idx(x0_, y1_, lw)] : lp[(y1_<<lw)+x0_]);
                                u32 c11 = unpackAlphaPK(pkTiled ? lp[tile4x4_idx(x1_, y1_, lw)] : lp[(y1_<<lw)+x1_]);
                                t = lerp8(lerp8(c00, c10, fx), lerp8(c01, c11, fx), fy);
                            } else {
                                t = lerp8(lerp8(lp[(y0_<<lw)+x0_], lp[(y0_<<lw)+x1_], fx), lerp8(lp[(y1_<<lw)+x0_], lp[(y1_<<lw)+x1_], fx), fy);
                            }
                        } else {
                            int tx = (u >> (16 - lw)) & wm, ty = (v >> (16 - lh)) & hm;
                            u32 raw = pkTiled ? lp[tile4x4_idx(tx, ty, lw)] : lp[(ty << lw) + tx];
                            t = isPK ? unpackAlphaPK(raw) : raw;
                        }
                        int r = (t >> 16) & 255, g = (t >> 8) & 255, b = t & 255;
                        if (C->sMod) { r = (r * C->sR) >> 8; g = (g * C->sG) >> 8; b = (b * C->sB) >> 8; }
                        if (blend) { int al = t >> 24; if (C->sMod) al = (al * C->sA) >> 8; if (al < 8) goto skip;
                            u32 dst = use16 ? rgb565_to_888(fbr16[x]) : fbr[x]; int ia = 255 - al;
                            int t1 = r*al + ((dst>>16)&255)*ia + 128, t2 = g*al + ((dst>>8)&255)*ia + 128, t3 = b*al + (dst&255)*ia + 128;
                            r = (t1 + (t1>>8)) >> 8; g = (t2 + (t2>>8)) >> 8; b = (t3 + (t3>>8)) >> 8; }
                        if (use16) fbr16[x] = rgb_to_565(r, g, b); else fbr[x] = ((u32)r << 16) | ((u32)g << 8) | (u32)b;
                        if (!blend && !nodepthw) zbr[x] = (u16)zq; ++pix;
                    }
                    skip: iz4 += diz; u += du; v += dv;
                }
            }
            r0x = r0e; r1x = r1e; r2x = r2e; us = ue; vs = ve; izs = ize; haveStart = 1;
        }
    }
    C->st.pixels += pix;
}

struct FrustPlane { s32 n[3]; s64 d; s32 nxy14, nz14, d32; int fast; };
static inline int sphereInFrust(const s32 camM[12], const M34Q15* camMQ, const s32 bs[4], s32 fx, s32 fy, s32 kfx, s32 kfy) {
    s64 cc[3];
    if ((u32)(bs[0] + (1 << 29)) < (1u << 30) && (u32)(bs[1] + (1 << 29)) < (1u << 30) && (u32)(bs[2] + (1 << 29)) < (1u << 30)) {
        s32 c32[3];
        xformScene32(camMQ, bs[0], bs[1], bs[2], c32);
        cc[0] = c32[0]; cc[1] = c32[1]; cc[2] = c32[2];
        s64 rr = (s64)bs[3] + 64; /* +0.001 cm conservative guard guarantees 0 false culls! */
        if (cc[2] + rr < NEAR16) return 0;
        s64 rx = (rr * kfx) >> 16, ry = (rr * kfy) >> 16;
        s64 fzx = (fx * cc[2]) >> 16, fzy = (fy * cc[2]) >> 16;
        if (cc[0] - fzx > rx || -cc[0] - fzx > rx || cc[1] - fzy > ry || -cc[1] - fzy > ry) return 0;
        return 1;
    }
    for (int r = 0; r < 3; ++r) cc[r] = (((s64)camM[r*4]*bs[0] + (s64)camM[r*4+1]*bs[1] + (s64)camM[r*4+2]*bs[2]) >> 16) + camM[r*4+3];
    s64 rr = bs[3];
    if (cc[2] + rr < NEAR16) return 0;
    s64 rx = (rr * kfx) >> 16, ry = (rr * kfy) >> 16;
    s64 fzx = (fx * cc[2]) >> 16, fzy = (fy * cc[2]) >> 16;
    if (cc[0] - fzx > rx || -cc[0] - fzx > rx || cc[1] - fzy > ry || -cc[1] - fzy > ry) return 0;
    return 1;
}
static inline int aabbInFrust(const FrustPlane pl[5], const s32 bmin[3], const s32 bmax[3]) {
    const int fastBox = ((u32)(bmin[0] + (1 << 29)) < (1u << 30) && (u32)(bmax[0] + (1 << 29)) < (1u << 30) &&
                         (u32)(bmin[1] + (1 << 29)) < (1u << 30) && (u32)(bmax[1] + (1 << 29)) < (1u << 30) &&
                         (u32)(bmin[2] + (1 << 29)) < (1u << 30) && (u32)(bmax[2] + (1 << 29)) < (1u << 30));
    for (int i = 0; i < 5; ++i) {
        const s32 px = pl[i].n[0] >= 0 ? bmax[0] : bmin[0];
        const s32 py = pl[i].n[1] >= 0 ? bmax[1] : bmin[1];
        const s32 pz = pl[i].n[2] >= 0 ? bmax[2] : bmin[2];
        if (fastBox && pl[i].fast) {
            const s32 dot2 = smlawb(smlawt(smulwb(px >> 2, pl[i].nxy14), py >> 2, pl[i].nxy14), pz >> 2, pl[i].nz14);
            if ((dot2 << 2) + (pl[i].d32 >> 2) < -20000) return 0; /* exact worst-case Q14 bound = 18448 (1.13 cm) -> 0 false culls! */
        } else {
            s64 dist = (((s64)pl[i].n[0] * px + (s64)pl[i].n[1] * py + (s64)pl[i].n[2] * pz) >> 16) + pl[i].d;
            if (dist < 0) return 0;
        }
    }
    return 1;
}
static inline void ensureSceneVtx(const BL4Cam* cam, int vi, int scScale) {
    TV* t = &g_tv[vi];
    if (!t->iz) {
        finishVtx(cam, g_tvCam[vi], t);
        if (scScale >= 1) {
            t->sx = ((t->sx + 0x800) >> 1) & ~0xFFF;
            if (scScale >= 2) t->sy = ((t->sy + 0x800) >> 1) & ~0xFFF;
        }
    }
}
static inline void xformStaticVtx(const BL4Ctx* C, const BL4Cam* /*cam*/, const M34Q15* camMQ, const s32* MM,
                                  int fastXform, s32 fx, s32 fy, s32 duv, int /*scScale*/, const s32* p, int vi) {
    TV* t = &g_tv[vi]; s32* tc = g_tvCam[vi];
    if (fastXform) {
        xformScene32(camMQ, p[0], p[1], p[2], tc);
    } else {
        tc[0] = (s32)(((s64)MM[0]*p[0] + (s64)MM[1]*p[1] + (s64)MM[2]*p[2]) >> 16) + MM[3];
        tc[1] = (s32)(((s64)MM[4]*p[0] + (s64)MM[5]*p[1] + (s64)MM[6]*p[2]) >> 16) + MM[7];
        tc[2] = (s32)(((s64)MM[8]*p[0] + (s64)MM[9]*p[1] + (s64)MM[10]*p[2]) >> 16) + MM[11];
    }
    t->u = p[3] + duv; t->v = p[4]; t->iz = 0; t->oc = outcodeCamEx(C, fx, fy, tc);
}

struct SceneDrawCtx {
    BL4Ctx* C;
    const BL4Scene* S;
    const BL4Cam* cam;
    const s32* camM;
    const M34Q15* camMQ;
    s32 fx, fy;
    int sw, sh, scScale;
};

static inline s32 camZ32(const s32 camM[12], const M34Q15* camMQ, s32 x, s32 y, s32 z) {
    if ((u32)(x + (1 << 29)) < (1u << 30) && (u32)(y + (1 << 29)) < (1u << 30) && (u32)(z + (1 << 29)) < (1u << 30)) {
        return (smlawb(smlawt(smulwb(x >> 1, camMQ->rp[3]), y >> 1, camMQ->rp[3]), z >> 1, camMQ->rp[4]) << 2) + camMQ->t[2];
    }
    return (s32)(((s64)camM[8] * x + (s64)camM[9] * y + (s64)camM[10] * z) >> 16) + camM[11];
}

/* Smart Enclosing-Shell Sort Bucket (v0.47.0, 32-bit M34Q15 -> 0 s64 multiplies, cuts -25K..-27K px Temple & -10K px Tournament!):
 *   1) Enclosing backdrop/walls wrapping around camera (minZ < 50cm && maxZ > 350cm): sort by maxZ (draws AFTER foreground!)
 *   2) Normal chunks/objects: exact centerCamZ = (minZ + maxZ) / 2 [0..1023] (preserves *zp==0 fast path on Market Day floor!). */
static BL4_NOINLINE int aabbSmartSortBucket(const s32 camM[12], const M34Q15* camMQ,
                                            const s32 bmin[3], const s32 bmax[3]) {
    const s32 xMin = (camM[8] >= 0) ? bmin[0] : bmax[0], xMax = (camM[8] >= 0) ? bmax[0] : bmin[0];
    const s32 yMin = (camM[9] >= 0) ? bmin[1] : bmax[1], yMax = (camM[9] >= 0) ? bmax[1] : bmin[1];
    const s32 zMin = (camM[10] >= 0) ? bmin[2] : bmax[2], zMax = (camM[10] >= 0) ? bmax[2] : bmin[2];
    const s32 minZ = camZ32(camM, camMQ, xMin, yMin, zMin);
    const s32 maxZ = camZ32(camM, camMQ, xMax, yMax, zMax);
    const s32 d = (minZ < (50 << 16) && maxZ > (350 << 16))
                ? maxZ
                : ((minZ >> 1) + (maxZ >> 1));
    int ubk = (d >> 21) + 512;
    if (ubk < 0) ubk = 0; else if (ubk > 1023) ubk = 1023;
    return ubk;
}

#if BL4_ARMV6
/* 0-spill ARMv6ZK lazy scene vertex projection (v0.46.0: 48 ins / 192B vs 67 ins / 268B, called 2,790x/fr!) */
static BL4_NOIPA __attribute__((used)) BL4_HOT void finishChunkVtxFast(const BL4Cam* cam, int vi) __asm__("bl4_finish_chunk_vtx");
static BL4_NOIPA __attribute__((used)) BL4_HOT void finishChunkVtxFast(const BL4Cam* cam, int vi) {
    register u32 r0_v __asm__("r0") = (u32)cam;
    register u32 r1_v __asm__("r1") = (u32)vi;
    register u32 r2_v __asm__("r2") = (u32)&g_asmTabs;
    __asm__ __volatile__(
        "ldr    r3,  [r2, #20]\n\t"             /* g_tvCam */
        "ldr    r4,  [r2, #16]\n\t"             /* g_tv */
        "ldr    r2,  [r2, #0]\n\t"              /* g_rcpTabF */
        "add    r12, r1,  r1,  lsl #1\n\t"
        "add    r3,  r3,  r12, lsl #2\n\t"      /* &g_tvCam[vi][0] */
        "add    r4,  r4,  r1,  lsl #5\n\t"      /* t = &g_tv[vi] */
        "ldmia  r3,  {r1, r5, r6}\n\t"          /* r1=cx, r5=cy, r6=cz */
        "clz    r7,  r6\n\t"                    /* lz */
        "mov    r3,  r6,  lsl r7\n\t"           /* zn = cz << lz */
        "mov    r6,  r3,  lsr #23\n\t"
        "sub    r6,  r6,  #256\n\t"
        "ldr    r6,  [r2, r6, lsl #2]\n\t"      /* r */
        "umull  r12, lr,  r3,  r6\n\t"
        "rsbs   r12, r12, #0\n\t"
        "rsc    lr,  lr,  #0x40000000\n\t"
        "mov    r3,  r12, lsr #31\n\t"
        "orr    r3,  r3,  lr,  lsl #1\n\t"
        "umull  r12, lr,  r6,  r3\n\t"
        "mov    r6,  r12, lsr #30\n\t"
        "orr    r6,  r6,  lr,  lsl #2\n\t"      /* rq */
        "rsb    r7,  r7,  #15\n\t"
        "mov    r6,  r6,  lsr r7\n\t"           /* iz */
        "cmp    r6,  #1088\n\t"
        "movlt  r6,  #1088\n\t"
        "add    r7,  r0,  #48\n\t"
        "ldmia  r7,  {r0, r2, r3}\n\t"          /* r0=foc, r2=cam->cx, r3=cam->cy */
        "add    r7,  r1,  #0x10000000\n\t"
        "cmp    r7,  #0x20000000\n\t"
        "bhs    1f\n\t"
        "add    r7,  r5,  #0x10000000\n\t"
        "cmp    r7,  #0x20000000\n\t"
        "bhs    1f\n\t"
        "lsl    r1,  r1,  #2\n\t"
        "smmul  r1,  r1,  r6\n\t"
        "mla    r1,  r1,  r0,  r2\n\t"          /* sx */
        "lsl    r5,  r5,  #2\n\t"
        "smmul  r5,  r5,  r6\n\t"
        "mul    r7,  r5,  r0\n\t"
        "sub    r5,  r3,  r7\n\t"               /* sy */
        "b      2f\n\t"
        "1:\n\t"
        "smull  r12, lr,  r1,  r6\n\t"
        "mov    r7,  r12, lsr #30\n\t"
        "orr    r7,  r7,  lr,  lsl #2\n\t"
        "mla    r1,  r7,  r0,  r2\n\t"
        "smull  r12, lr,  r5,  r6\n\t"
        "mov    r7,  r12, lsr #30\n\t"
        "orr    r7,  r7,  lr,  lsl #2\n\t"
        "mul    r7,  r0,  r7\n\t"
        "sub    r5,  r3,  r7\n\t"
        "2:\n\t"
        "add    r1,  r1,  #0x800\n\t"
        "bic    r1,  r1,  #0xF00\n\t"
        "bic    r1,  r1,  #0xFF\n\t"
        "add    r5,  r5,  #0x800\n\t"
        "bic    r5,  r5,  #0xF00\n\t"
        "bic    r5,  r5,  #0xFF\n\t"
        "stmia  r4,  {r1, r5, r6}\n\t"          /* t->sx, t->sy, t->iz */
        : "+r"(r0_v), "+r"(r1_v), "+r"(r2_v)
        :
        : "r3", "r4", "r5", "r6", "r7", "r12", "lr", "cc", "memory"
    );
}
#else
static BL4_NOINLINE BL4_HOT void finishChunkVtxFast(const BL4Cam* cam, int vi) {
    finishVtx(cam, g_tvCam[vi], &g_tv[vi]);
}
#endif

/* Shared inline opaque-affine bypass: routes affine-eligible RGB565 scene tris straight to rasterSceneFastAff16 (skips 454-ins rasterScene!) */
static inline int trySceneFastAff16(BL4Ctx* C, TV* a, TV* b, TV* c, const BL4STex* T,
                                    s32 sw16, s32 sh16, int cb, int zDiv, u32 pxLimH, u32 pxLimF) {
    s32 dx1 = (b->sx - a->sx) >> 12, dy1 = (b->sy - a->sy) >> 12;
    s32 dx2 = (c->sx - a->sx) >> 12, dy2 = (c->sy - a->sy) >> 12;
    if ((u32)(dx1 + 8192) < 16384u && (u32)(dx2 + 8192) < 16384u &&
        (u32)(dy1 + 8192) < 16384u && (u32)(dy2 + 8192) < 16384u) {
        s32 ar = smulbb(dx1, dy2) - smulbb(dx2, dy1);
        if (ar == 0) return 1;
        if (ar > 0) {
            if (cb) return 1;
            TV* t = b; b = c; c = t; ar = -ar;
        }
        if ((a->sx < 0 && b->sx < 0 && c->sx < 0) ||
            (a->sy < 0 && b->sy < 0 && c->sy < 0) ||
            (a->sx > sw16 && b->sx > sw16 && c->sx > sw16) ||
            (a->sy > sh16 && b->sy > sh16 && c->sy > sh16)) return 1;
        s32 izMin = a->iz < b->iz ? a->iz : b->iz; if (c->iz < izMin) izMin = c->iz;
        s32 izMax = a->iz > b->iz ? a->iz : b->iz; if (c->iz > izMax) izMax = c->iz;
        if ((izMax < 0x07FFFFFF && (u32)(izMax - izMin) * (u32)zDiv < (u32)izMax) ||
            ((u32)(dx1 + (s32)pxLimH) <= pxLimF && (u32)(dx2 + (s32)pxLimH) <= pxLimF &&
             (u32)(dy1 + (s32)pxLimH) <= pxLimF && (u32)(dy2 + (s32)pxLimH) <= pxLimF)) {
            rasterSceneFastAff16(C, a, b, c, T, ar);
            return 1;
        }
    }
    return 0;
}

/* Split cold clip path out of drawSceneChunkFast (v0.42.0: also routes clipped opaque wall/floor fans directly to rasterSceneFastAff16!) */
#if BL4_ARMV6
static BL4_NOIPA __attribute__((used)) void clipSubmitSceneTriFast(BL4Ctx* C, int i0, int i1, int i2,
                                                const BL4STex* T, int flags, int sw, int sh, int cb) __asm__("bl4_clip_scene_fast");
#endif
static BL4_NOIPA void clipSubmitSceneTriFast(BL4Ctx* C, int i0, int i1, int i2,
                                                const BL4STex* T, int flags, int sw, int sh, int cb) {
    TV poly[10];
    int n = clipTriIdx(C, i0, i1, i2, 0, poly, 0);
    if (n < 3) return;
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int fastOpq = (C->fb16 != 0 && !bil && (T->flags & 2) && !(flags & 3) && !C->sMod);
    if (fastOpq) {
        const s32 sw16 = sw << 16, sh16 = sh << 16;
        const int sa = C->sceneAffine;
        const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
        const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
        const u32 pxLimF = pxLimH << 1;
        for (int i = 1; i + 1 < n; ++i) {
            if (!trySceneFastAff16(C, &poly[0], &poly[i], &poly[i+1], T, sw16, sh16, cb, zDiv, pxLimH, pxLimF))
                submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
        }
        return;
    }
    for (int i = 1; i + 1 < n; ++i) submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
}

#if BL4_ARMV6
/* 0-spill ARMv6ZK chunk vertex transform + inline fast NEAR16 outcode (v0.44.0):
 * Holds ALL 5 packed M34Q15 words in r7..r11 ONCE per chunk + handles BOTH cz>=NEAR16 AND cz<NEAR16 (|cz|<2^28)
 * inline -> kills ~971 BL outcodeCamExSlow calls & ~3,884 64-bit muls/frame on Market + shrinks .text.hot by -256B! */
struct XformChunkCtx {
    const u16* cidx;                /* +0  */
    s32        nIdx;                /* +4  */
    u16*       vStamp;              /* +8  */
    const s32* ovtx;                /* +12 */
    TV*        tvBase;              /* +16 */
    s32*       tcBase;              /* +20 */
    s32        p0, p1, p2, p3, p4;  /* +24, +28, +32, +36, +40 */
    s32        t0, t1, t2;          /* +44, +48, +52 */
    s32        fxy3;                /* +56: lo16 = fx>>3, hi16 = fy>>3 */
    s32        gxy3;                /* +60: lo16 = gx>>3, hi16 = gy>>3 */
    u32        st;                  /* +64 */
    s32        hadSlow;             /* +68 */
};

static BL4_NOIPA BL4_HOT void xformChunkVertsFast_ARM(XformChunkCtx* ctx) {
    register u32 r0_v __asm__("r0") = (u32)ctx;
    __asm__ __volatile__(
        "sub    sp,  sp,  #16\n\t"
        "ldmia  r0,  {r1, r2, r3}\n\t"
        "ldr    r4,  [r0, #64]\n\t"
        "add    lr,  r0,  #24\n\t"
        "ldmia  lr,  {r7, r8, r9, r10, r11}\n\t"
        "add    lr,  sp,  #8\n\t"
        "stmia  lr,  {r3, r4}\n\t"
        "cmp    r2,  #0\n\t"
        "ble    9f\n\t"
        "1:\n\t"
        "ldrh   r5,  [r1], #2\n\t"
        "subs   r2,  r2,  #1\n\t"
        "add    r6,  r3,  r5, lsl #1\n\t"
        "ldrh   r12, [r6]\n\t"
        "cmp    r12, r4\n\t"
        "bne    2f\n\t"
        "cmp    r2,  #0\n\t"
        "bne    1b\n\t"
        "b      9f\n\t"
        "2:\n\t"
        "strh   r4,  [r6]\n\t"
        "stmia  sp,  {r1, r2}\n\t"
        "add    r1,  r0,  #12\n\t"
        "ldmia  r1,  {r2, r3, r4}\n\t"
        "add    r1,  r5,  r5, lsl #2\n\t"
        "add    r1,  r2,  r1, lsl #2\n\t"
        "ldmia  r1,  {r2, r6, r12, lr}\n\t"
        "add    r3,  r3,  r5, lsl #5\n\t"
        "str    lr,  [r3, #12]\n\t"
        "ldr    lr,  [r1, #16]\n\t"
        "asr    r2,  r2,  #1\n\t"
        "asr    r6,  r6,  #1\n\t"
        "asr    r12, r12, #1\n\t"
        "str    lr,  [r3, #16]\n\t"
        "mov    lr,  #0\n\t"
        "str    lr,  [r3, #8]\n\t"
        "add    r5,  r5,  r5, lsl #1\n\t"
        "add    r4,  r4,  r5, lsl #2\n\t"
        "smulwb r1,  r2,  r7\n\t"
        "smlawt r1,  r6,  r7,  r1\n\t"
        "smlawb r1,  r12, r8,  r1\n\t"
        "ldr    lr,  [r0, #44]\n\t"
        "add    r1,  lr,  r1,  lsl #2\n\t"
        "smulwt r5,  r2,  r8\n\t"
        "smlawb r5,  r6,  r9,  r5\n\t"
        "smlawt r5,  r12, r9,  r5\n\t"
        "ldr    lr,  [r0, #48]\n\t"
        "add    r5,  lr,  r5,  lsl #2\n\t"
        "smulwb lr,  r2,  r10\n\t"
        "smlawt lr,  r6,  r10, lr\n\t"
        "smlawb lr,  r12, r11, lr\n\t"
        "ldr    r6,  [r0, #52]\n\t"
        "add    r6,  r6,  lr,  lsl #2\n\t"
        "stmia  r4,  {r1, r5, r6}\n\t"
        "cmp    r6,  #0x00140000\n\t"
        "blt    5f\n\t"
        "cmp    r6,  #0x10000000\n\t"
        "bge    6f\n\t"
        "ldr    r2,  [r0, #56]\n\t"
        "smulwb r4,  r6,  r2\n\t"
        "smulwt r12, r6,  r2\n\t"
        "lsl    r4,  r4,  #3\n\t"
        "lsl    r12, r12, #3\n\t"
        "cmp    r1,  r4\n\t"
        "bgt    3f\n\t"
        "rsb    lr,  r4,  #0\n\t"
        "cmp    r1,  lr\n\t"
        "blt    3f\n\t"
        "cmp    r5,  r12\n\t"
        "bgt    3f\n\t"
        "rsb    lr,  r12, #0\n\t"
        "cmp    r5,  lr\n\t"
        "blt    3f\n\t"
        "mov    r2,  #0\n\t"
        "b      4f\n\t"
        "3:\n\t"
        "ldr    lr,  [r0, #60]\n\t"
        "mov    r2,  #0\n\t"
        "smulwb lr,  r6,  lr\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r1,  r4\n\t"
        "ble    31f\n\t"
        "orr    r2,  r2,  #32\n\t"
        "cmp    r1,  lr\n\t"
        "orrgt  r2,  r2,  #2\n\t"
        "b      32f\n\t"
        "31:\n\t"
        "rsb    r4,  r4,  #0\n\t"
        "cmp    r1,  r4\n\t"
        "bge    32f\n\t"
        "orr    r2,  r2,  #64\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r1,  lr\n\t"
        "orrlt  r2,  r2,  #4\n\t"
        "32:\n\t"
        "ldr    lr,  [r0, #60]\n\t"
        "smulwt lr,  r6,  lr\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r5,  r12\n\t"
        "ble    33f\n\t"
        "orr    r2,  r2,  #128\n\t"
        "cmp    r5,  lr\n\t"
        "orrgt  r2,  r2,  #8\n\t"
        "b      4f\n\t"
        "33:\n\t"
        "rsb    r12, r12, #0\n\t"
        "cmp    r5,  r12\n\t"
        "bge    4f\n\t"
        "orr    r2,  r2,  #256\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r5,  lr\n\t"
        "orrlt  r2,  r2,  #16\n\t"
        "b      4f\n\t"
        "5:\n\t"
        "cmn    r6,  #0x10000000\n\t"
        "blt    6f\n\t"
        "ldr    r4,  [r0, #60]\n\t"
        "mov    r2,  #1\n\t"
        "smulwb r12, r6,  r4\n\t"
        "smulwt lr,  r6,  r4\n\t"
        "lsl    r12, r12, #3\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r1,  r12\n\t"
        "orrgt  r2,  r2,  #2\n\t"
        "rsb    r12, r12, #0\n\t"
        "cmp    r1,  r12\n\t"
        "orrlt  r2,  r2,  #4\n\t"
        "cmp    r5,  lr\n\t"
        "orrgt  r2,  r2,  #8\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r5,  lr\n\t"
        "orrlt  r2,  r2,  #16\n\t"
        "b      4f\n\t"
        "6:\n\t"
        "mvn    r2,  #0\n\t"
        "mov    r4,  #1\n\t"
        "str    r4,  [r0, #68]\n\t"
        "4:\n\t"
        "strh   r2,  [r3, #26]\n\t"
        "ldmia  sp,  {r1, r2, r3, r4}\n\t"
        "cmp    r2,  #0\n\t"
        "bne    1b\n\t"
        "9:\n\t"
        "add    sp,  sp,  #16\n\t"
        : "+r"(r0_v)
        :
        : "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#endif

/* Dedicated chunk vertex transform + outcode wrapper (v0.44.0: hot ARMv6ZK kernel + fast inline cz<NEAR16 outcode!) */
static BL4_NOINLINE void xformChunkVertsFast(const BL4Ctx* C, const M34Q15* camMQ, s32 fx, s32 fy,
                                             const s32* ovtx, const u16* cidx, int nIdx, u16 st) {
    const int fastOC = ((u32)C->gx < (4u << 16) && (u32)C->gy < (4u << 16) &&
                        (u32)fx < (4u << 16) && (u32)fy < (4u << 16));
#if BL4_ARMV6
    if (__builtin_expect(fastOC && nIdx > 0, 1)) {
        XformChunkCtx xc = {
            cidx, nIdx, g_vStamp, ovtx, g_tv, &g_tvCam[0][0],
            camMQ->rp[0], camMQ->rp[1], camMQ->rp[2], camMQ->rp[3], camMQ->rp[4],
            camMQ->t[0], camMQ->t[1], camMQ->t[2],
            ((fy >> 3) << 16) | ((fx >> 3) & 0xFFFF),
            ((C->gy >> 3) << 16) | ((C->gx >> 3) & 0xFFFF),
            (u32)st, 0
        };
        xformChunkVertsFast_ARM(&xc);
        if (__builtin_expect(xc.hadSlow, 0)) {
            for (int k = 0; k < nIdx; ++k) {
                int vi = cidx[k];
                if (g_tv[vi].oc == -1) g_tv[vi].oc = outcodeCamExSlow(C, fx, fy, g_tvCam[vi]);
            }
        }
        return;
    }
#endif
    const s32 p0 = camMQ->rp[0], p1 = camMQ->rp[1], p2 = camMQ->rp[2], p3 = camMQ->rp[3], p4 = camMQ->rp[4];
    const s32 t0 = camMQ->t[0], t1 = camMQ->t[1], t2 = camMQ->t[2];
    const s32 fx3 = fx >> 3, fy3 = fy >> 3;
    const s32 gx3 = C->gx >> 3, gy3 = C->gy >> 3;
    u16* const vStamp = g_vStamp;
    for (int k = 0; k < nIdx; ++k) {
        int vi = cidx[k];
        if (vStamp[vi] == st) continue;
        vStamp[vi] = st;
        const s32* p = ovtx + vi * 5;
        const s32 x1 = p[0] >> 1, y1 = p[1] >> 1, z1 = p[2] >> 1;
        const s32 cx = (smlawb(smlawt(smulwb(x1, p0), y1, p0), z1, p1) << 2) + t0;
        const s32 cy = (smlawt(smlawb(smulwt(x1, p1), y1, p2), z1, p2) << 2) + t1;
        const s32 cz = (smlawb(smlawt(smulwb(x1, p3), y1, p3), z1, p4) << 2) + t2;
        s32* tc = g_tvCam[vi];
        tc[0] = cx; tc[1] = cy; tc[2] = cz;
        TV* tv = &g_tv[vi];
        tv->u = p[3]; tv->v = p[4]; tv->iz = 0;
        if (fastOC && (u32)(cz + (1 << 28)) < (1u << 29)) {
            if (cz >= NEAR16) {
                const s32 sx = smulwb(cz, fx3) << 3;
                const s32 sy = smulwb(cz, fy3) << 3;
                if (cx >= -sx && cx <= sx && cy >= -sy && cy <= sy) { tv->oc = 0; continue; }
                const s32 gx = smulwb(cz, gx3) << 3;
                const s32 gy = smulwb(cz, gy3) << 3;
                int oc = 0;
                if (cx > sx) oc |= (cx > gx) ? (2 | 32) : 32;
                else if (cx < -sx) oc |= (cx < -gx) ? (4 | 64) : 64;
                if (cy > sy) oc |= (cy > gy) ? (8 | 128) : 128;
                else if (cy < -sy) oc |= (cy < -gy) ? (16 | 256) : 256;
                tv->oc = (s16)oc;
            } else {
                const s32 gx = smulwb(cz, gx3) << 3;
                const s32 gy = smulwb(cz, gy3) << 3;
                int oc = 1;
                if (cx > gx) oc |= 2;
                if (cx < -gx) oc |= 4;
                if (cy > gy) oc |= 8;
                if (cy < -gy) oc |= 16;
                tv->oc = (s16)oc;
            }
        } else {
            tv->oc = outcodeCamExSlow(C, fx, fy, tc);
        }
    }
}

#if BL4_ARMV6
/* 0-spill ARMv6ZK linear vertex transform + inline fast NEAR16 outcode (v0.45.0, cold .text = 0B in .text.hot!):
 * Handles static/rigid-anim stride-20 o->vtx AND skZero split stride-12 pos + stride-20 uv (kills 192-259 spills across 3 loops!). */
struct XformLinCtx {
    const s32* pos;                 /* +0  */
    const s32* uv;                  /* +4  */
    TV*        tv;                  /* +8  */
    s32*       tc;                  /* +12 */
    s32        nv;                  /* +16 */
    s32        posStep;             /* +20 (20 for o->vtx, 12 for g_skZeroPos) */
    s32        duv;                 /* +24 */
    s32        p0, p1, p2, p3, p4;  /* +28, +32, +36, +40, +44 */
    s32        t0, t1, t2;          /* +48, +52, +56 */
    s32        fxy3;                /* +60 */
    s32        gxy3;                /* +64 */
    s32        hadSlow;             /* +68 */
};

static BL4_NOIPA void xformLinearVertsFast_ARM(XformLinCtx* ctx) {
    register u32 r0_v __asm__("r0") = (u32)ctx;
    __asm__ __volatile__(
        "sub    sp,  sp,  #24\n\t"
        "ldmia  r0,  {r1, r2, r3, r4, r5}\n\t"
        "cmp    r5,  #0\n\t"
        "ble    9f\n\t"
        "stmia  sp,  {r1, r2, r3, r4, r5}\n\t"
        "add    lr,  r0,  #28\n\t"
        "ldmia  lr,  {r7, r8, r9, r10, r11}\n\t"
        "1:\n\t"
        "ldmia  sp,  {r1, r2, r3, r4}\n\t"
        "ldmia  r1,  {r5, r6, r12}\n\t"
        "ldr    lr,  [r0, #20]\n\t"
        "add    r1,  r1,  lr\n\t"
        "str    r1,  [sp, #0]\n\t"
        "ldmia  r2,  {r1, lr}\n\t"
        "add    r2,  r2,  #20\n\t"
        "str    r2,  [sp, #4]\n\t"
        "ldr    r2,  [r0, #24]\n\t"
        "add    r1,  r1,  r2\n\t"
        "str    r1,  [r3, #12]\n\t"
        "str    lr,  [r3, #16]\n\t"
        "mov    lr,  #0\n\t"
        "str    lr,  [r3, #8]\n\t"
        "asr    r2,  r5,  #1\n\t"
        "asr    r6,  r6,  #1\n\t"
        "asr    r12, r12, #1\n\t"
        "smulwb r1,  r2,  r7\n\t"
        "smlawt r1,  r6,  r7,  r1\n\t"
        "smlawb r1,  r12, r8,  r1\n\t"
        "ldr    lr,  [r0, #48]\n\t"
        "add    r1,  lr,  r1,  lsl #2\n\t"
        "smulwt r5,  r2,  r8\n\t"
        "smlawb r5,  r6,  r9,  r5\n\t"
        "smlawt r5,  r12, r9,  r5\n\t"
        "ldr    lr,  [r0, #52]\n\t"
        "add    r5,  lr,  r5,  lsl #2\n\t"
        "smulwb lr,  r2,  r10\n\t"
        "smlawt lr,  r6,  r10, lr\n\t"
        "smlawb lr,  r12, r11, lr\n\t"
        "ldr    r6,  [r0, #56]\n\t"
        "add    r6,  r6,  lr,  lsl #2\n\t"
        "stmia  r4!, {r1, r5, r6}\n\t"
        "str    r4,  [sp, #12]\n\t"
        "cmp    r6,  #0x00140000\n\t"
        "blt    5f\n\t"
        "cmp    r6,  #0x10000000\n\t"
        "bge    6f\n\t"
        "ldr    r2,  [r0, #60]\n\t"
        "smulwb r4,  r6,  r2\n\t"
        "smulwt r12, r6,  r2\n\t"
        "lsl    r4,  r4,  #3\n\t"
        "lsl    r12, r12, #3\n\t"
        "cmp    r1,  r4\n\t"
        "bgt    3f\n\t"
        "rsb    lr,  r4,  #0\n\t"
        "cmp    r1,  lr\n\t"
        "blt    3f\n\t"
        "cmp    r5,  r12\n\t"
        "bgt    3f\n\t"
        "rsb    lr,  r12, #0\n\t"
        "cmp    r5,  lr\n\t"
        "blt    3f\n\t"
        "mov    r2,  #0\n\t"
        "b      4f\n\t"
        "3:\n\t"
        "ldr    lr,  [r0, #64]\n\t"
        "mov    r2,  #0\n\t"
        "smulwb lr,  r6,  lr\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r1,  r4\n\t"
        "ble    31f\n\t"
        "orr    r2,  r2,  #32\n\t"
        "cmp    r1,  lr\n\t"
        "orrgt  r2,  r2,  #2\n\t"
        "b      32f\n\t"
        "31:\n\t"
        "rsb    r4,  r4,  #0\n\t"
        "cmp    r1,  r4\n\t"
        "bge    32f\n\t"
        "orr    r2,  r2,  #64\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r1,  lr\n\t"
        "orrlt  r2,  r2,  #4\n\t"
        "32:\n\t"
        "ldr    lr,  [r0, #64]\n\t"
        "smulwt lr,  r6,  lr\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r5,  r12\n\t"
        "ble    33f\n\t"
        "orr    r2,  r2,  #128\n\t"
        "cmp    r5,  lr\n\t"
        "orrgt  r2,  r2,  #8\n\t"
        "b      4f\n\t"
        "33:\n\t"
        "rsb    r12, r12, #0\n\t"
        "cmp    r5,  r12\n\t"
        "bge    4f\n\t"
        "orr    r2,  r2,  #256\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r5,  lr\n\t"
        "orrlt  r2,  r2,  #16\n\t"
        "b      4f\n\t"
        "5:\n\t"
        "cmn    r6,  #0x10000000\n\t"
        "blt    6f\n\t"
        "ldr    r4,  [r0, #64]\n\t"
        "mov    r2,  #1\n\t"
        "smulwb r12, r6,  r4\n\t"
        "smulwt lr,  r6,  r4\n\t"
        "lsl    r12, r12, #3\n\t"
        "lsl    lr,  lr,  #3\n\t"
        "cmp    r1,  r12\n\t"
        "orrgt  r2,  r2,  #2\n\t"
        "rsb    r12, r12, #0\n\t"
        "cmp    r1,  r12\n\t"
        "orrlt  r2,  r2,  #4\n\t"
        "cmp    r5,  lr\n\t"
        "orrgt  r2,  r2,  #8\n\t"
        "rsb    lr,  lr,  #0\n\t"
        "cmp    r5,  lr\n\t"
        "orrlt  r2,  r2,  #16\n\t"
        "b      4f\n\t"
        "6:\n\t"
        "mvn    r2,  #0\n\t"
        "mov    r4,  #1\n\t"
        "str    r4,  [r0, #68]\n\t"
        "4:\n\t"
        "strh   r2,  [r3, #26]\n\t"
        "add    r3,  r3,  #32\n\t"
        "str    r3,  [sp, #8]\n\t"
        "ldr    r1,  [sp, #16]\n\t"
        "subs   r1,  r1,  #1\n\t"
        "str    r1,  [sp, #16]\n\t"
        "bne    1b\n\t"
        "9:\n\t"
        "add    sp,  sp,  #24\n\t"
        : "+r"(r0_v)
        :
        : "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}
#endif

static BL4_NOINLINE void xformLinearVertsFast(const BL4Ctx* C, const M34Q15* mQ, s32 fx, s32 fy,
                                              const s32* pos, const s32* uv, int posStepBytes, int nv, s32 duv) {
    const int fastOC = ((u32)C->gx < (4u << 16) && (u32)C->gy < (4u << 16) &&
                        (u32)fx < (4u << 16) && (u32)fy < (4u << 16));
#if BL4_ARMV6
    if (__builtin_expect(fastOC && nv > 0, 1)) {
        XformLinCtx xl = {
            pos, uv, g_tv, &g_tvCam[0][0], nv, posStepBytes, duv,
            mQ->rp[0], mQ->rp[1], mQ->rp[2], mQ->rp[3], mQ->rp[4],
            mQ->t[0], mQ->t[1], mQ->t[2],
            ((fy >> 3) << 16) | ((fx >> 3) & 0xFFFF),
            ((C->gy >> 3) << 16) | ((C->gx >> 3) & 0xFFFF),
            0
        };
        xformLinearVertsFast_ARM(&xl);
        if (__builtin_expect(xl.hadSlow, 0)) {
            for (int vi = 0; vi < nv; ++vi) {
                if (g_tv[vi].oc == -1) g_tv[vi].oc = outcodeCamExSlow(C, fx, fy, g_tvCam[vi]);
            }
        }
        return;
    }
#endif
    const s32 p0 = mQ->rp[0], p1 = mQ->rp[1], p2 = mQ->rp[2], p3 = mQ->rp[3], p4 = mQ->rp[4];
    const s32 t0 = mQ->t[0], t1 = mQ->t[1], t2 = mQ->t[2];
    const s32 fx3 = fx >> 3, fy3 = fy >> 3, gx3 = C->gx >> 3, gy3 = C->gy >> 3;
    const int pStep = posStepBytes >> 2;
    const s32* pp = pos;
    const s32* up = uv;
    for (int vi = 0; vi < nv; ++vi, pp += pStep, up += 5) {
        const s32 x1 = pp[0] >> 1, y1 = pp[1] >> 1, z1 = pp[2] >> 1;
        const s32 cx = (smlawb(smlawt(smulwb(x1, p0), y1, p0), z1, p1) << 2) + t0;
        const s32 cy = (smlawt(smlawb(smulwt(x1, p1), y1, p2), z1, p2) << 2) + t1;
        const s32 cz = (smlawb(smlawt(smulwb(x1, p3), y1, p3), z1, p4) << 2) + t2;
        s32* tc = g_tvCam[vi];
        tc[0] = cx; tc[1] = cy; tc[2] = cz;
        TV* tv = &g_tv[vi];
        tv->u = up[0] + duv; tv->v = up[1]; tv->iz = 0;
        if (fastOC && (u32)(cz + (1 << 28)) < (1u << 29)) {
            if (cz >= NEAR16) {
                const s32 sx = smulwb(cz, fx3) << 3;
                const s32 sy = smulwb(cz, fy3) << 3;
                if (cx >= -sx && cx <= sx && cy >= -sy && cy <= sy) { tv->oc = 0; continue; }
                const s32 gx = smulwb(cz, gx3) << 3;
                const s32 gy = smulwb(cz, gy3) << 3;
                int oc = 0;
                if (cx > sx) oc |= (cx > gx) ? (2 | 32) : 32;
                else if (cx < -sx) oc |= (cx < -gx) ? (4 | 64) : 64;
                if (cy > sy) oc |= (cy > gy) ? (8 | 128) : 128;
                else if (cy < -sy) oc |= (cy < -gy) ? (16 | 256) : 256;
                tv->oc = (s16)oc;
            } else {
                const s32 gx = smulwb(cz, gx3) << 3;
                const s32 gy = smulwb(cz, gy3) << 3;
                int oc = 1;
                if (cx > gx) oc |= 2;
                if (cx < -gx) oc |= 4;
                if (cy > gy) oc |= 8;
                if (cy < -gy) oc |= 16;
                tv->oc = (s16)oc;
            }
        } else {
            tv->oc = outcodeCamExSlow(C, fx, fy, tc);
        }
    }
}

static BL4_NOINLINE void drawSceneChunkFallback(BL4Ctx* C, const BL4Cam* cam, const u16* cidx, int nt,
                                                const BL4STex* T, int flags, int sw, int sh, int cb) {
    const u16* ip = cidx;
    for (int ti = 0; ti < nt; ++ti, ip += 3) {
        int i0 = ip[0], i1 = ip[1], i2 = ip[2];
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            if (!a->iz) finishChunkVtxFast(cam, i0);
            if (!b->iz) finishChunkVtxFast(cam, i1);
            if (!c->iz) finishChunkVtxFast(cam, i2);
            submitSceneTri(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        clipSubmitSceneTriFast(C, i0, i1, i2, T, flags, sw, sh, cb);
    }
}

#if BL4_ARMV6
/* 0-spill ARMv6ZK fast opaque scene triangle loop (v0.46.0: replaces 372-ins/89-spill C loop in drawSceneChunkFast + Static/SkZero/Anim!):
 * Keeps ip, ipEnd, g_tv, T, sw16, sh16, zDiv, pxLimH live in r4..r11 across ALL BL calls -> 0 spills on culled/fast tris! */
struct DrawSceneTrisCtx {
    BL4Ctx* C;              /* +0  */
    const BL4Cam* cam;      /* +4  */
    const u16* ip;          /* +8  -> r4 */
    const u16* ipEnd;       /* +12 -> r5 */
    TV* tvBase;             /* +16 -> r6 */
    const BL4STex* T;       /* +20 -> r7 */
    s32 sw16;               /* +24 -> r8 */
    s32 sh16;               /* +28 -> r9 */
    u32 zDiv;               /* +32 -> r10 */
    u32 pxLimH;             /* +36 -> r11 */
    int flags;              /* +40 */
    int sw;                 /* +44 */
    int sh;                 /* +48 */
    int cb;                 /* +52 */
};

static BL4_NOIPA BL4_HOT void drawSceneTrisFast_ARM(const DrawSceneTrisCtx* ctx) {
    register u32 r0_v __asm__("r0") = (u32)ctx;
    __asm__ __volatile__(
        "sub    sp,  sp,  #60\n\t"
        "ldr    r1,  [r0, #0]\n\t"              /* C */
        "ldr    r2,  [r0, #4]\n\t"              /* cam */
        "ldr    r3,  [r0, #40]\n\t"             /* flags */
        "ldr    r12, [r0, #52]\n\t"             /* cb */
        "str    r1,  [sp, #20]\n\t"
        "str    r2,  [sp, #24]\n\t"
        "str    r3,  [sp, #28]\n\t"
        "str    r12, [sp, #32]\n\t"
        "ldr    r1,  [r0, #44]\n\t"             /* sw */
        "ldr    r2,  [r0, #48]\n\t"             /* sh */
        "str    r1,  [sp, #36]\n\t"
        "str    r2,  [sp, #40]\n\t"
        "add    lr,  r0,  #8\n\t"
        "ldmia  lr,  {r4, r5, r6, r7, r8, r9, r10, r11}\n\t"

        "1:\n\t"
        "cmp    r4,  r5\n\t"
        "bhs    99f\n\t"
        "ldrh   r0,  [r4], #2\n\t"
        "ldrh   r1,  [r4], #2\n\t"
        "ldrh   r2,  [r4], #2\n\t"
        "add    r0,  r6,  r0,  lsl #5\n\t"      /* a */
        "add    r1,  r6,  r1,  lsl #5\n\t"      /* b */
        "add    r2,  r6,  r2,  lsl #5\n\t"      /* c */
        "ldrsh  r3,  [r0, #26]\n\t"
        "ldrsh  r12, [r1, #26]\n\t"
        "ldrsh  lr,  [r2, #26]\n\t"
        "orr    r3,  r3,  r12\n\t"
        "orrs   r3,  r3,  lr\n\t"
        "beq    2f\n\t"                         /* all 3 oc == 0 -> NO cull, NO clip! */
        "ldrsh  r12, [r0, #26]\n\t"
        "and    lr,  r12, lr\n\t"
        "ldrsh  r12, [r1, #26]\n\t"
        "tst    lr,  r12\n\t"
        "bne    1b\n\t"                         /* (a->oc & b->oc & c->oc) != 0 -> CULLED! */
        "tst    r3,  #31\n\t"
        "bne    50f\n\t"                        /* needs guard-band clip */

        "2:\n\t"
        "ldr    r3,  [r0, #8]\n\t"
        "ldr    r12, [r1, #8]\n\t"
        "ldr    lr,  [r2, #8]\n\t"
        "cmp    r3,  #0\n\t"
        "cmpne  r12, #0\n\t"
        "cmpne  lr,  #0\n\t"
        "beq    20f\n\t"

        "21:\n\t"
        "add    lr,  sp,  #44\n\t"
        "stmia  lr,  {r0, r1, r2}\n\t"          /* [sp+44..52] = a, b, c */
        "ldr    r3,  [r0, #0]\n\t"
        "ldr    r12, [r1, #0]\n\t"
        "ldr    lr,  [r2, #0]\n\t"
        "sub    r12, r12, r3\n\t"
        "asr    r12, r12, #12\n\t"              /* dx1 */
        "sub    lr,  lr,  r3\n\t"
        "asr    lr,  lr,  #12\n\t"              /* dx2 */
        "ldr    r3,  [r0, #4]\n\t"
        "ldr    r1,  [r1, #4]\n\t"
        "ldr    r2,  [r2, #4]\n\t"
        "sub    r1,  r1,  r3\n\t"
        "asr    r1,  r1,  #12\n\t"              /* dy1 */
        "sub    r2,  r2,  r3\n\t"
        "asr    r2,  r2,  #12\n\t"              /* dy2 */
        "add    r0,  r12, #8192\n\t"
        "add    r3,  lr,  #8192\n\t"
        "orr    r0,  r0,  r3\n\t"
        "add    r3,  r1,  #8192\n\t"
        "orr    r0,  r0,  r3\n\t"
        "add    r3,  r2,  #8192\n\t"
        "orr    r0,  r0,  r3\n\t"
        "cmp    r0,  #16384\n\t"
        "bhs    40f\n\t"
        "smulbb r0,  r12, r2\n\t"
        "smulbb r3,  lr,  r1\n\t"
        "subs   r0,  r0,  r3\n\t"               /* ar */
        "beq    1b\n\t"
        "blt    22f\n\t"
        "ldr    r3,  [sp, #32]\n\t"             /* cb */
        "rsb    r0,  r0,  #0\n\t"               /* ar = -ar (fills ldr r3 slot!) */
        "cmp    r3,  #0\n\t"
        "bne    1b\n\t"
        "str    r0,  [sp, #4]\n\t"
        "ldr    r3,  [sp, #48]\n\t"
        "ldr    r0,  [sp, #52]\n\t"
        "str    r0,  [sp, #48]\n\t"
        "str    r3,  [sp, #52]\n\t"
        "b      23f\n\t"
        "22:\n\t"
        "str    r0,  [sp, #4]\n\t"              /* outgoing arg6: ar */

        "23:\n\t"
        /* Branchless pxOk test while dx1=r12, dx2=lr, dy1=r1, dy2=r2 are live in regs! */
        "add    r0,  r12, r11\n\t"
        "add    r3,  lr,  r11\n\t"
        "cmp    r0,  r11, lsl #1\n\t"
        "cmpls  r3,  r11, lsl #1\n\t"
        "addls  r0,  r1,  r11\n\t"
        "cmpls  r0,  r11, lsl #1\n\t"
        "addls  r3,  r2,  r11\n\t"
        "cmpls  r3,  r11, lsl #1\n\t"
        "movls  r0,  #1\n\t"
        "movhi  r0,  #0\n\t"
        "str    r0,  [sp, #16]\n\t"             /* save pxOk -> eliminates 4 duplicate sx/sy loads! */

        "add    lr,  sp,  #44\n\t"
        "ldmia  lr,  {r1, r2, r3}\n\t"          /* a, b, c */
        "ldr    r0,  [r1, #0]\n\t"              /* a->sx (ONCE!) */
        "ldr    r12, [r2, #0]\n\t"              /* b->sx (ONCE!) */
        "ldr    lr,  [r3, #0]\n\t"              /* c->sx (ONCE!) */
        "cmp    r0,  r8\n\t"
        "cmpgt  r12, r8\n\t"
        "cmpgt  lr,  r8\n\t"
        "bgt    1b\n\t"                         /* all 3 sx > sw16 */
        "and    r0,  r0,  r12\n\t"
        "tst    r0,  lr\n\t"
        "bmi    1b\n\t"                         /* all 3 sx < 0 */
        "ldr    r0,  [r1, #4]\n\t"              /* a->sy (ONCE!) */
        "ldr    r12, [r2, #4]\n\t"              /* b->sy (ONCE!) */
        "ldr    lr,  [r3, #4]\n\t"              /* c->sy (ONCE!) */
        "cmp    r0,  r9\n\t"
        "cmpgt  r12, r9\n\t"
        "cmpgt  lr,  r9\n\t"
        "bgt    1b\n\t"                         /* all 3 sy > sh16 */
        "and    r0,  r0,  r12\n\t"
        "tst    r0,  lr\n\t"
        "bmi    1b\n\t"                         /* all 3 sy < 0 */

        "ldr    r0,  [sp, #16]\n\t"             /* pxOk */
        "str    r7,  [sp, #0]\n\t"              /* arg5: T (fills ldr r0 slot!) */
        "cmp    r0,  #0\n\t"
        "bne    30f\n\t"                        /* small tri -> AFFINE directly, skip izMin/izMax! */
        "ldr    r0,  [r1, #8]\n\t"
        "ldr    lr,  [r2, #8]\n\t"
        "mov    r12, r0\n\t"
        "cmp    lr,  r0\n\t"
        "movlt  r0,  lr\n\t"
        "movgt  r12, lr\n\t"
        "ldr    lr,  [r3, #8]\n\t"
        "cmp    lr,  r0\n\t"
        "movlt  r0,  lr\n\t"
        "cmp    lr,  r12\n\t"
        "movgt  r12, lr\n\t"
        "mvn    lr,  #0xF8000000\n\t"           /* 0x07FFFFFF */
        "cmp    r12, lr\n\t"
        "bge    40f\n\t"
        "sub    r0,  r12, r0\n\t"
        "mul    lr,  r0,  r10\n\t"              /* (izMax - izMin) * zDiv */
        "cmp    lr,  r12\n\t"
        "bhs    40f\n\t"

        "30:\n\t"
        "ldr    r0,  [sp, #20]\n\t"             /* arg1: C (r1,r2,r3 = a,b,c, [sp+0]=T, [sp+4]=ar!) */
        "bl     bl4_scene_fast_aff16\n\t"
        "b      1b\n\t"

        "20:\n\t"
        "add    lr,  sp,  #44\n\t"
        "stmia  lr,  {r0, r1, r2}\n\t"
        "cmp    r3,  #0\n\t"
        "bne    201f\n\t"
        "ldr    r0,  [sp, #24]\n\t"
        "ldr    r1,  [sp, #44]\n\t"
        "sub    r1,  r1,  r6\n\t"
        "lsr    r1,  r1,  #5\n\t"
        "bl     bl4_finish_chunk_vtx\n\t"
        "201:\n\t"
        "ldr    r1,  [sp, #48]\n\t"
        "ldr    r3,  [r1, #8]\n\t"
        "cmp    r3,  #0\n\t"
        "bne    202f\n\t"
        "ldr    r0,  [sp, #24]\n\t"
        "sub    r1,  r1,  r6\n\t"
        "lsr    r1,  r1,  #5\n\t"
        "bl     bl4_finish_chunk_vtx\n\t"
        "202:\n\t"
        "ldr    r1,  [sp, #52]\n\t"
        "ldr    r3,  [r1, #8]\n\t"
        "cmp    r3,  #0\n\t"
        "bne    203f\n\t"
        "ldr    r0,  [sp, #24]\n\t"
        "sub    r1,  r1,  r6\n\t"
        "lsr    r1,  r1,  #5\n\t"
        "bl     bl4_finish_chunk_vtx\n\t"
        "203:\n\t"
        "add    lr,  sp,  #44\n\t"
        "ldmia  lr,  {r0, r1, r2}\n\t"
        "b      21b\n\t"

        "40:\n\t"
        "ldr    r0,  [sp, #28]\n\t"             /* flags */
        "ldr    r1,  [sp, #36]\n\t"             /* sw */
        "ldr    r2,  [sp, #40]\n\t"             /* sh */
        "ldr    r3,  [sp, #32]\n\t"             /* cb */
        "str    r7,  [sp, #0]\n\t"              /* T */
        "add    lr,  sp,  #4\n\t"
        "stmia  lr,  {r0, r1, r2, r3}\n\t"
        "ldr    r0,  [sp, #20]\n\t"             /* C */
        "add    lr,  sp,  #44\n\t"
        "ldmia  lr,  {r1, r2, r3}\n\t"          /* a, b, c */
        "bl     bl4_raster_scene_slow\n\t"
        "b      1b\n\t"

        "50:\n\t"
        "add    lr,  sp,  #44\n\t"
        "stmia  lr,  {r0, r1, r2}\n\t"
        "ldr    r0,  [sp, #28]\n\t"
        "ldr    r1,  [sp, #36]\n\t"
        "ldr    r2,  [sp, #40]\n\t"
        "ldr    r3,  [sp, #32]\n\t"
        "str    r7,  [sp, #0]\n\t"
        "add    lr,  sp,  #4\n\t"
        "stmia  lr,  {r0, r1, r2, r3}\n\t"
        "ldr    r0,  [sp, #20]\n\t"
        "add    lr,  sp,  #44\n\t"
        "ldmia  lr,  {r1, r2, r3}\n\t"
        "sub    r1,  r1,  r6\n\t"
        "lsr    r1,  r1,  #5\n\t"               /* i0 */
        "sub    r2,  r2,  r6\n\t"
        "lsr    r2,  r2,  #5\n\t"               /* i1 */
        "sub    r3,  r3,  r6\n\t"
        "lsr    r3,  r3,  #5\n\t"               /* i2 */
        "bl     bl4_clip_scene_fast\n\t"
        "b      1b\n\t"

        "99:\n\t"
        "add    sp,  sp,  #60\n\t"
        : "+r"(r0_v)
        :
        : "r1", "r2", "r3", "r4", "r5", "r6", "r7", "r8", "r9", "r10", "r11", "r12", "lr", "cc", "memory"
    );
}

static inline void drawSceneTrisFast(BL4Ctx* C, const BL4Cam* cam, const u16* idx, int nt,
                                     const BL4STex* T, int flags, int sw, int sh, int cb) {
    if (nt <= 0) return;
    const int sa = C->sceneAffine;
    const u32 zDiv = (sa == 1) ? 5u : ((sa == 2) ? 12u : 16u);
    const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
    DrawSceneTrisCtx dtc = { C, cam, idx, idx + nt * 3, g_tv, T, sw << 16, sh << 16, zDiv, pxLimH, flags, sw, sh, cb };
    drawSceneTrisFast_ARM(&dtc);
}
#endif

/* 2-pass ultra-lean chunk walker for full-res fastXform chunks (v0.46.0):
 * Pass 1: xformChunkVertsFast_ARM (0-spill, 9x 1-cycle SMULW/SMLAW).
 * Pass 2: drawSceneTrisFast_ARM (0-spill ARMv6ZK, r4..r11 live across ALL BLs!). */
static BL4_NOINLINE void drawSceneChunkFast(const SceneDrawCtx* D, int ci, int* curTvObj) {
    BL4Ctx* C = D->C;
    const BL4Scene* S = D->S;
    const BL4Cam* cam = D->cam;
    const BL4SChunk* ch = &S->chunks[ci];
    const int oi = ch->objIdx;
    const BL4SObj* o = &S->obj[oi];
    C->sMod = 0;
    if (oi != *curTvObj) {
        *curTvObj = oi;
        if (++g_vStampCur == 0) { for (int k = 0; k < 3000; ++k) g_vStamp[k] = 0; g_vStampCur = 1; }
    }
    const u16 st = g_vStampCur;
    const u16* cidx = g_scIdx + ch->idxOff;
    const int nt = ch->nt;
    xformChunkVertsFast(C, D->camMQ, D->fx, D->fy, o->vtx, cidx, nt * 3, st);
    const BL4STex* T = &S->tex[o->tex];
    const int cb = o->cullBack, flags = o->flags;
    const int sw = D->sw, sh = D->sh;
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int fastOpq = (C->fb16 != 0 && !bil && (T->flags & 2) && !(flags & 3));
    C->st.tris += nt;
    if (!fastOpq) {
        drawSceneChunkFallback(C, cam, cidx, nt, T, flags, sw, sh, cb);
        return;
    }
#if BL4_ARMV6
    drawSceneTrisFast(C, cam, cidx, nt, T, flags, sw, sh, cb);
#else
    const s32 sw16 = sw << 16, sh16 = sh << 16;
    const int sa = C->sceneAffine;
    const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
    const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
    const u32 pxLimF = pxLimH << 1;
    const u16* ip = cidx;
    for (int ti = 0; ti < nt; ++ti, ip += 3) {
        int i0 = ip[0], i1 = ip[1], i2 = ip[2];
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            if (!a->iz) finishChunkVtxFast(cam, i0);
            if (!b->iz) finishChunkVtxFast(cam, i1);
            if (!c->iz) finishChunkVtxFast(cam, i2);
            s32 dx1 = (b->sx - a->sx) >> 12, dy1 = (b->sy - a->sy) >> 12;
            s32 dx2 = (c->sx - a->sx) >> 12, dy2 = (c->sy - a->sy) >> 12;
            if ((u32)(dx1 + 8192) < 16384u && (u32)(dx2 + 8192) < 16384u &&
                (u32)(dy1 + 8192) < 16384u && (u32)(dy2 + 8192) < 16384u) {
                s32 ar = smulbb(dx1, dy2) - smulbb(dx2, dy1);
                if (ar == 0) continue;
                if (ar > 0) {
                    if (cb) continue;
                    TV* t = b; b = c; c = t; ar = -ar;
                }
                if ((a->sx < 0 && b->sx < 0 && c->sx < 0) ||
                    (a->sy < 0 && b->sy < 0 && c->sy < 0) ||
                    (a->sx > sw16 && b->sx > sw16 && c->sx > sw16) ||
                    (a->sy > sh16 && b->sy > sh16 && c->sy > sh16)) continue;
                s32 izMin = a->iz < b->iz ? a->iz : b->iz; if (c->iz < izMin) izMin = c->iz;
                s32 izMax = a->iz > b->iz ? a->iz : b->iz; if (c->iz > izMax) izMax = c->iz;
                if ((izMax < 0x07FFFFFF && (u32)(izMax - izMin) * (u32)zDiv < (u32)izMax) ||
                    ((u32)(dx1 + (s32)pxLimH) <= pxLimF && (u32)(dx2 + (s32)pxLimH) <= pxLimF &&
                     (u32)(dy1 + (s32)pxLimH) <= pxLimF && (u32)(dy2 + (s32)pxLimH) <= pxLimF)) {
                    rasterSceneFastAff16(C, a, b, c, T, ar);
                    continue;
                }
            }
            rasterScene(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        clipSubmitSceneTriFast(C, i0, i1, i2, T, flags, sw, sh, cb);
    }
#endif
}

static BL4_NOINLINE void drawSceneChunk(const SceneDrawCtx* D, int ci, int* curTvObj) {
    BL4Ctx* C = D->C;
    const BL4Scene* S = D->S;
    const BL4Cam* cam = D->cam;
    const BL4SChunk* ch = &S->chunks[ci];
    const int oi = ch->objIdx;
    const BL4SObj* o = &S->obj[oi];
    C->sMod = 0;
    if (oi != *curTvObj) {
        *curTvObj = oi;
        if (++g_vStampCur == 0) { for (int k = 0; k < 3000; ++k) g_vStamp[k] = 0; g_vStampCur = 1; }
    }
    const u16 st = g_vStampCur;
    const BL4STex* T = &S->tex[o->tex];
    const u16* cidx = g_scIdx + ch->idxOff;
    const int nt = ch->nt, fxm = o->fastXform, cb = o->cullBack, flags = o->flags;
    const int sw = D->sw, sh = D->sh, scScale = D->scScale;
    const s32 fx = D->fx, fy = D->fy;
    const M34Q15* camMQ = D->camMQ;
    const s32* camM = D->camM;
    C->st.tris += nt;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = cidx[ti*3], i1 = cidx[ti*3+1], i2 = cidx[ti*3+2];
        if (g_vStamp[i0] != st) { g_vStamp[i0] = st; xformStaticVtx(C, cam, camMQ, camM, fxm, fx, fy, 0, scScale, o->vtx + i0*5, i0); }
        if (g_vStamp[i1] != st) { g_vStamp[i1] = st; xformStaticVtx(C, cam, camMQ, camM, fxm, fx, fy, 0, scScale, o->vtx + i1*5, i1); }
        if (g_vStamp[i2] != st) { g_vStamp[i2] = st; xformStaticVtx(C, cam, camMQ, camM, fxm, fx, fy, 0, scScale, o->vtx + i2*5, i2); }
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            ensureSceneVtx(cam, i0, scScale); ensureSceneVtx(cam, i1, scScale); ensureSceneVtx(cam, i2, scScale);
            submitSceneTri(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        TV poly[10]; int n = clipTriIdx(C, i0, i1, i2, 0, poly, 0);
        if (n < 3) continue;
        if (scScale >= 1) {
            for (int i = 0; i < n; ++i) {
                poly[i].sx = ((poly[i].sx + 0x800) >> 1) & ~0xFFF;
                if (scScale >= 2) poly[i].sy = ((poly[i].sy + 0x800) >> 1) & ~0xFFF;
            }
        }
        for (int i = 1; i + 1 < n; ++i) submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
    }
}

/* Tight linear-vertex helper for non-chunked static objects (0 g_vStamp branches per tri, hoisted M34Q15!) */
static BL4_NOINLINE void drawSceneObjStatic(const SceneDrawCtx* D, int oi) {
    BL4Ctx* C = D->C;
    const BL4Scene* S = D->S;
    const BL4Cam* cam = D->cam;
    const BL4SObj* o = &S->obj[oi];
    const BL4STex* T = &S->tex[o->tex];
    const int sw = D->sw, sh = D->sh, scScale = D->scScale;
    const s32 fx = D->fx, fy = D->fy;
    const M34Q15* camMQ = D->camMQ;
    const s32* camM = D->camM;
    if (o->col) {
        int cf = wrapIdx((int)(S->frame256 >> 8), o->nAn);
        const u8* cc4 = o->col + cf * 4;
        if (cc4[0] >= 252 && cc4[1] >= 252 && cc4[2] >= 252 && cc4[3] >= 252) C->sMod = 0;
        else { C->sMod = 1; C->sR = cc4[0] + (cc4[0] >> 7); C->sG = cc4[1] + (cc4[1] >> 7); C->sB = cc4[2] + (cc4[2] >> 7); C->sA = cc4[3] + (cc4[3] >> 7); }
    } else C->sMod = 0;
    if ((o->flags & 1) && C->sMod && C->sA < 8) return;
    s32 duv = 0; if (o->du) { int uf = wrapIdx((int)(S->frame256 >> 8), o->nAn); duv = o->du[uf]; }
    int nv = o->nv; if (nv > 3000) nv = 3000;
    if (o->fastXform) {
        xformLinearVertsFast(C, camMQ, fx, fy, o->vtx, o->vtx + 3, 20, nv, duv);
    } else {
        for (int vi = 0; vi < nv; ++vi) {
            xformStaticVtx(C, cam, camMQ, camM, 0, fx, fy, duv, scScale, o->vtx + vi*5, vi);
        }
    }
    const int nt = o->nt, cb = o->cullBack, flags = o->flags;
    const u16* idx = o->idx;
    const s32 sw16 = sw << 16, sh16 = sh << 16;
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int fastOpq = (scScale == 0 && C->fb16 != 0 && !bil && (T->flags & 2) && !(flags & 3) && !C->sMod);
    C->st.tris += nt;
#if BL4_ARMV6
    if (fastOpq) { drawSceneTrisFast(C, cam, idx, nt, T, flags, sw, sh, cb); return; }
#endif
    const int sa = C->sceneAffine;
    const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
    const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
    const u32 pxLimF = pxLimH << 1;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = idx[ti*3], i1 = idx[ti*3+1], i2 = idx[ti*3+2];
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            ensureSceneVtx(cam, i0, scScale); ensureSceneVtx(cam, i1, scScale); ensureSceneVtx(cam, i2, scScale);
            if (fastOpq) {
                s32 dx1 = (b->sx - a->sx) >> 12, dy1 = (b->sy - a->sy) >> 12;
                s32 dx2 = (c->sx - a->sx) >> 12, dy2 = (c->sy - a->sy) >> 12;
                if ((u32)(dx1 + 8192) < 16384u && (u32)(dx2 + 8192) < 16384u &&
                    (u32)(dy1 + 8192) < 16384u && (u32)(dy2 + 8192) < 16384u) {
                    s32 ar = smulbb(dx1, dy2) - smulbb(dx2, dy1);
                    if (ar == 0) continue;
                    if (ar > 0) { if (cb) continue; TV* t = b; b = c; c = t; ar = -ar; }
                    if ((a->sx < 0 && b->sx < 0 && c->sx < 0) ||
                        (a->sy < 0 && b->sy < 0 && c->sy < 0) ||
                        (a->sx > sw16 && b->sx > sw16 && c->sx > sw16) ||
                        (a->sy > sh16 && b->sy > sh16 && c->sy > sh16)) continue;
                    s32 izMin = a->iz < b->iz ? a->iz : b->iz; if (c->iz < izMin) izMin = c->iz;
                    s32 izMax = a->iz > b->iz ? a->iz : b->iz; if (c->iz > izMax) izMax = c->iz;
                    if ((izMax < 0x07FFFFFF && (u32)(izMax - izMin) * (u32)zDiv < (u32)izMax) ||
                        ((u32)(dx1 + (s32)pxLimH) <= pxLimF && (u32)(dx2 + (s32)pxLimH) <= pxLimF &&
                         (u32)(dy1 + (s32)pxLimH) <= pxLimF && (u32)(dy2 + (s32)pxLimH) <= pxLimF)) {
                        rasterSceneFastAff16(C, a, b, c, T, ar);
                        continue;
                    }
                }
            }
            submitSceneTri(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        TV poly[10]; int n = clipTriIdx(C, i0, i1, i2, 0, poly, 0);
        if (n < 3) continue;
        if (scScale >= 1) {
            for (int i = 0; i < n; ++i) {
                poly[i].sx = ((poly[i].sx + 0x800) >> 1) & ~0xFFF;
                if (scScale >= 2) poly[i].sy = ((poly[i].sy + 0x800) >> 1) & ~0xFFF;
            }
        }
        for (int i = 1; i + 1 < n; ++i) {
            if (fastOpq && trySceneFastAff16(C, &poly[0], &poly[i], &poly[i+1], T, sw16, sh16, cb, zDiv, pxLimH, pxLimF)) continue;
            submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
        }
    }
}

/* Tight linear-vertex helper for cached frame256==0 skinned objects (L1-L5 SceneAnim=OFF, hoisted M34Q15!) */
static BL4_NOINLINE void drawSceneObjSkZero(const SceneDrawCtx* D, int oi) {
    BL4Ctx* C = D->C;
    const BL4Scene* S = D->S;
    const BL4Cam* cam = D->cam;
    const BL4SObj* o = &S->obj[oi];
    const BL4STex* T = &S->tex[o->tex];
    const int sw = D->sw, sh = D->sh, scScale = D->scScale;
    const s32 fx = D->fx, fy = D->fy;
    const M34Q15* camMQ = D->camMQ;
    const s32* camM = D->camM;
    if (o->col) {
        int cf = wrapIdx((int)(S->frame256 >> 8), o->nAn);
        const u8* cc4 = o->col + cf * 4;
        if (cc4[0] >= 252 && cc4[1] >= 252 && cc4[2] >= 252 && cc4[3] >= 252) C->sMod = 0;
        else { C->sMod = 1; C->sR = cc4[0] + (cc4[0] >> 7); C->sG = cc4[1] + (cc4[1] >> 7); C->sB = cc4[2] + (cc4[2] >> 7); C->sA = cc4[3] + (cc4[3] >> 7); }
    } else C->sMod = 0;
    if ((o->flags & 1) && C->sMod && C->sA < 8) return;
    s32 duv = 0; if (o->du) { int uf = wrapIdx((int)(S->frame256 >> 8), o->nAn); duv = o->du[uf]; }
    int nv = o->nv; if (nv > 3000) nv = 3000;
    const s32 (*zp)[3] = g_skZeroPos + g_skZeroOff[oi];
    if (g_skZeroFast[oi]) {
        xformLinearVertsFast(C, camMQ, fx, fy, &zp[0][0], o->vtx + 3, 12, nv, duv);
    } else {
        for (int vi = 0; vi < nv; ++vi) {
            const s32* p = o->vtx + vi*5; const s32* q = zp[vi]; TV* t = &g_tv[vi]; s32* tc = g_tvCam[vi];
            tc[0] = (s32)(((s64)camM[0]*q[0] + (s64)camM[1]*q[1] + (s64)camM[2]*q[2]) >> 16) + camM[3];
            tc[1] = (s32)(((s64)camM[4]*q[0] + (s64)camM[5]*q[1] + (s64)camM[6]*q[2]) >> 16) + camM[7];
            tc[2] = (s32)(((s64)camM[8]*q[0] + (s64)camM[9]*q[1] + (s64)camM[10]*q[2]) >> 16) + camM[11];
            t->u = p[3] + duv; t->v = p[4]; t->iz = 0; t->oc = outcodeCamEx(C, fx, fy, tc);
        }
    }
    const int nt = o->nt, cb = o->cullBack, flags = o->flags;
    const u16* idx = o->idx;
    const s32 sw16 = sw << 16, sh16 = sh << 16;
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int fastOpq = (scScale == 0 && C->fb16 != 0 && !bil && (T->flags & 2) && !(flags & 3) && !C->sMod);
    C->st.tris += nt;
#if BL4_ARMV6
    if (fastOpq) { drawSceneTrisFast(C, cam, idx, nt, T, flags, sw, sh, cb); return; }
#endif
    const int sa = C->sceneAffine;
    const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
    const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
    const u32 pxLimF = pxLimH << 1;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = idx[ti*3], i1 = idx[ti*3+1], i2 = idx[ti*3+2];
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            ensureSceneVtx(cam, i0, scScale); ensureSceneVtx(cam, i1, scScale); ensureSceneVtx(cam, i2, scScale);
            if (fastOpq && trySceneFastAff16(C, a, b, c, T, sw16, sh16, cb, zDiv, pxLimH, pxLimF)) continue;
            submitSceneTri(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        TV poly[10]; int n = clipTriIdx(C, i0, i1, i2, 0, poly, 0);
        if (n < 3) continue;
        if (scScale >= 1) {
            for (int i = 0; i < n; ++i) {
                poly[i].sx = ((poly[i].sx + 0x800) >> 1) & ~0xFFF;
                if (scScale >= 2) poly[i].sy = ((poly[i].sy + 0x800) >> 1) & ~0xFFF;
            }
        }
        for (int i = 1; i + 1 < n; ++i) {
            if (fastOpq && trySceneFastAff16(C, &poly[0], &poly[i], &poly[i+1], T, sw16, sh16, cb, zDiv, pxLimH, pxLimF)) continue;
            submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
        }
    }
}

/* Live animated scene objects (v0.42.0: hoisted M34Q15 vertex loop + direct fastOpq -> rasterSceneFastAff16 bypass for Harbour/Temple!) */
static BL4_NOINLINE void drawSceneObjAnim(const SceneDrawCtx* D, int oi) {
    BL4Ctx* C = D->C;
    const BL4Scene* S = D->S;
    const BL4Cam* cam = D->cam;
    const BL4SObj* o = &S->obj[oi];
    const int sw = D->sw, sh = D->sh, scScale = D->scScale;
    const s32 fx = D->fx, fy = D->fy;
    const s32* camM = D->camM;
    int nv = o->nv; if (nv > 3000) nv = 3000;
    if (o->col) {
        int cf = wrapIdx((int)(S->frame256 >> 8), o->nAn);
        const u8* cc4 = o->col + cf * 4;
        if (cc4[0] >= 252 && cc4[1] >= 252 && cc4[2] >= 252 && cc4[3] >= 252) C->sMod = 0;
        else { C->sMod = 1; C->sR = cc4[0] + (cc4[0] >> 7); C->sG = cc4[1] + (cc4[1] >> 7); C->sB = cc4[2] + (cc4[2] >> 7); C->sA = cc4[3] + (cc4[3] >> 7); }
    } else C->sMod = 0;
    if ((o->flags & 1) && C->sMod && C->sA < 8) return;
    s32 duv = 0; if (o->du) { int uf = wrapIdx((int)(S->frame256 >> 8), o->nAn); duv = o->du[uf]; }
    int fastX = o->fastXform;
    if (o->sk) {
        s32 camK[BL4_MAXSBONES * 12];
        M34Q15 camKQ[BL4_MAXSBONES];
        for (int b = 0; b < o->nBn; ++b) {
            s32 skB[12]; BL4_SceneBoneMat(o, S->frame256, b, skB);
            BL4_MatMul(camM, skB, camK + b * 12);
            if (fastX) packM34Q15(camK + b * 12, &camKQ[b]);
        }
        if (fastX) {
            const int nb = o->nBn;
            for (int vi = 0; vi < nv; ++vi) {
                const s32* p = o->vtx + vi*5; const u8* s = o->sk + vi * 12;
                TV* t = &g_tv[vi]; s32* tc = g_tvCam[vi];
                u32 w0 = (u32)s[4] | ((u32)s[5] << 8);
                if (w0 == 32768u && s[6] == 0 && s[7] == 0 && s[0] < nb) xformScene32(&camKQ[s[0]], p[0], p[1], p[2], tc);
                else BL4_SceneSkinPos(o, camK, vi, tc);
                t->u = p[3] + duv; t->v = p[4]; t->iz = 0; t->oc = outcodeCamEx(C, fx, fy, tc);
            }
        } else {
            for (int vi = 0; vi < nv; ++vi) {
                const s32* p = o->vtx + vi*5; TV* t = &g_tv[vi]; s32* tc = g_tvCam[vi];
                BL4_SceneSkinPos(o, camK, vi, tc);
                t->u = p[3] + duv; t->v = p[4]; t->iz = 0; t->oc = outcodeCamEx(C, fx, fy, tc);
            }
        }
    } else {
        M34 oM; M34Q15 oMQ;
        if (S->frame256 == 0 && S->skZeroGen == g_skZeroGen && g_an0Valid[oi]) {
            BL4_MatMul(camM, g_anM0[oi], oM);
        } else {
            s32 Dm[12]; BL4_SceneObjMat(o, S->frame256, Dm); BL4_MatMul(camM, Dm, oM);
        }
        if (fastX) {
            packM34Q15(oM, &oMQ);
            xformLinearVertsFast(C, &oMQ, fx, fy, o->vtx, o->vtx + 3, 20, nv, duv);
        } else {
            for (int vi = 0; vi < nv; ++vi) {
                xformStaticVtx(C, cam, &oMQ, oM, 0, fx, fy, duv, scScale, o->vtx + vi*5, vi);
            }
        }
    }
    const BL4STex* T = &S->tex[o->tex];
    const int nt = o->nt, cb = o->cullBack, flags = o->flags;
    const u16* idx = o->idx;
    const s32 sw16 = sw << 16, sh16 = sh << 16;
    const int bil = (C->sceneFilter == 1) ? 0 : ((C->sceneFilter == 2) ? 1 : C->bilinear);
    const int fastOpq = (scScale == 0 && C->fb16 != 0 && !bil && (T->flags & 2) && !(flags & 3) && !C->sMod);
    C->st.tris += nt;
#if BL4_ARMV6
    if (fastOpq) { drawSceneTrisFast(C, cam, idx, nt, T, flags, sw, sh, cb); return; }
#endif
    const int sa = C->sceneAffine;
    const int zDiv = (sa == 1) ? 5 : ((sa == 2) ? 12 : 16);
    const u32 pxLimH = (sa == 1) ? 320u : ((sa == 2) ? 160u : 128u);
    const u32 pxLimF = pxLimH << 1;
    for (int ti = 0; ti < nt; ++ti) {
        int i0 = idx[ti*3], i1 = idx[ti*3+1], i2 = idx[ti*3+2];
        TV *a = &g_tv[i0], *b = &g_tv[i1], *c = &g_tv[i2];
        if (a->oc & b->oc & c->oc) continue;
        if (!((a->oc | b->oc | c->oc) & 31)) {
            ensureSceneVtx(cam, i0, scScale); ensureSceneVtx(cam, i1, scScale); ensureSceneVtx(cam, i2, scScale);
            if (fastOpq && trySceneFastAff16(C, a, b, c, T, sw16, sh16, cb, zDiv, pxLimH, pxLimF)) continue;
            submitSceneTri(C, a, b, c, T, flags, sw, sh, cb);
            continue;
        }
        TV poly[10]; int n = clipTriIdx(C, i0, i1, i2, 0, poly, 0);
        if (n < 3) continue;
        if (scScale >= 1) {
            for (int i = 0; i < n; ++i) {
                poly[i].sx = ((poly[i].sx + 0x800) >> 1) & ~0xFFF;
                if (scScale >= 2) poly[i].sy = ((poly[i].sy + 0x800) >> 1) & ~0xFFF;
            }
        }
        for (int i = 1; i + 1 < n; ++i) {
            if (fastOpq && trySceneFastAff16(C, &poly[0], &poly[i], &poly[i+1], T, sw16, sh16, cb, zDiv, pxLimH, pxLimF)) continue;
            submitSceneTri(C, &poly[0], &poly[i], &poly[i+1], T, flags, sw, sh, cb);
        }
    }
}

void BL4_DrawScene(BL4Ctx* C, const BL4Scene* S) { BL4_DrawScenePass(C, S, 0, 7); }
void BL4_DrawSceneMode(BL4Ctx* C, const BL4Scene* S, int mode) { BL4_DrawScenePass(C, S, mode, 7); }
void BL4_DrawScenePass(BL4Ctx* C, const BL4Scene* S, int mode, int passMask) {
    C->sMod = 0;
    const BL4Cam* cam = &C->cam;
    C->gx = ratio16(C->w, cam->foc); C->gy = ratio16(C->h, cam->foc);
    /* True screen frustum half-slopes (+3 px safety margin -> 100% pixel-identical culling, 4x tighter than guard-band!) */
    s32 hxPx = cam->cx > ((C->w << 16) - cam->cx) ? cam->cx : ((C->w << 16) - cam->cx);
    s32 hyPx = cam->cy > ((C->h << 16) - cam->cy) ? cam->cy : ((C->h << 16) - cam->cy);
    s32 fx = ratio16((hxPx >> 16) + 3, cam->foc);
    s32 fy = ratio16((hyPx >> 16) + 3, cam->foc);
    u32 fxq = (u32)(fx >> 2), fyq = (u32)(fy >> 2);
    s32 kfx = (s32)(isqrt32(((u32)(((u64)fxq * fxq) >> 14) + (1u << 14)) << 14) << 2) + 256;
    s32 kfy = (s32)(isqrt32(((u32)(((u64)fyq * fyq) >> 14) + (1u << 14)) << 14) << 2) + 256;

    M34 camM; for (int r = 0; r < 3; ++r) { for (int c = 0; c < 3; ++c) camM[r*4+c] = cam->rot[r*3+c];
        camM[r*4+3] = -(s32)(((s64)cam->rot[r*3]*cam->eye[0] + (s64)cam->rot[r*3+1]*cam->eye[1] + (s64)cam->rot[r*3+2]*cam->eye[2]) >> 16); }
    M34Q15 camMQ; packM34Q15(camM, &camMQ);

    /* Build 5 world-space inward frustum planes for tight AABB culling of chunks & static objects */
    FrustPlane wPl[5];
    {
        const s32 cn[5][3] = {
            { 0,      0,      65536 }, /* near: z >= NEAR16 */
            { -65536, 0,      fx    }, /* right: fx*z - x >= 0 */
            {  65536, 0,      fx    }, /* left:  fx*z + x >= 0 */
            { 0,     -65536,  fy    }, /* top:   fy*z - y >= 0 */
            { 0,      65536,  fy    }  /* bot:   fy*z + y >= 0 */
        };
        for (int p = 0; p < 5; ++p) {
            for (int c = 0; c < 3; ++c) {
                wPl[p].n[c] = (s32)(((s64)cam->rot[0*3+c]*cn[p][0] + (s64)cam->rot[1*3+c]*cn[p][1] + (s64)cam->rot[2*3+c]*cn[p][2]) >> 16);
            }
            wPl[p].d = -(((s64)wPl[p].n[0]*cam->eye[0] + (s64)wPl[p].n[1]*cam->eye[1] + (s64)wPl[p].n[2]*cam->eye[2]) >> 16);
            if (p == 0) wPl[p].d -= NEAR16;
            if ((u32)(wPl[p].n[0] + 131068) < 262136u && (u32)(wPl[p].n[1] + 131068) < 262136u &&
                (u32)(wPl[p].n[2] + 131068) < 262136u && wPl[p].d > -1000000000LL && wPl[p].d < 1000000000LL) {
                s32 nx14 = wPl[p].n[0] >> 2, ny14 = wPl[p].n[1] >> 2, nz14 = wPl[p].n[2] >> 2;
                wPl[p].nxy14 = (ny14 << 16) | (nx14 & 0xFFFF);
                wPl[p].nz14 = nz14;
                wPl[p].d32 = (s32)wPl[p].d;
                wPl[p].fast = 1;
            } else {
                wPl[p].nxy14 = wPl[p].nz14 = wPl[p].d32 = 0;
                wPl[p].fast = 0;
            }
        }
    }

    const int useChunks = (S->chunkPoolGen == g_scPoolGen);
    const int useSkZero = (S->frame256 == 0 && S->skZeroGen == g_skZeroGen);
    /* True front-to-back minCamZ sort: closest foreground chunks/objects draw FIRST while preserving 100% per-chunk texture locality! */
    int ord[BL4_MAXSOBJ + BL4_MAXCHUNKS], key[BL4_MAXSOBJ + BL4_MAXCHUNKS], no = 0;
    for (int pass = 0; pass < 3; ++pass) {
        if (!(passMask & (1 << pass))) continue;
        for (int oi = 0; oi < S->nObjs; ++oi) {
            const BL4SObj* o = &S->obj[oi]; if (mode == 1 && o->an) continue; if (mode == 2 && !o->an) continue;
            int op = (o->flags & 2) ? 1 : ((o->flags & 1) ? 2 : 0); if (op != pass) continue;
            const int an0Box = (useSkZero && o->an && !(o->flags & 2) && g_an0Valid[oi]);
#ifndef BL4_NOCULL
            if (an0Box) {
                if (!sphereInFrust(camM, &camMQ, g_an0Bs[oi], fx, fy, kfx, kfy)) continue;
                if (!aabbInFrust(wPl, g_an0BMin[oi], g_an0BMax[oi])) continue;
            } else {
                const s32* bs = o->bs ? o->bs : (o->hasSbs ? o->sbs : 0);
                if (bs && !sphereInFrust(camM, &camMQ, bs, fx, fy, kfx, kfy)) continue;
                if (!o->an && !(o->flags & 2) && o->hasSbs && !aabbInFrust(wPl, o->bmin, o->bmax)) continue;
            }
#endif
            if (useChunks && o->chunkCount > 0) {
                int cs = o->chunkStart, ce = cs + o->chunkCount;
                for (int ci = cs; ci < ce; ++ci) {
                    const BL4SChunk* ch = &S->chunks[ci];
#ifndef BL4_NOCULL
                    if (!sphereInFrust(camM, &camMQ, ch->bs, fx, fy, kfx, kfy)) continue;
                    if (!aabbInFrust(wPl, ch->bmin, ch->bmax)) continue;
#endif
                    int keyPass = pass * 0x20000000;
                    if (pass == 0) {
                        int ubk = aabbSmartSortBucket(camM, &camMQ, ch->bmin, ch->bmax);
                        keyPass |= (ubk << 10) | (oi & 0x3FF);
                    }
                    ord[no] = -(ci + 1);
                    key[no] = keyPass;
                    ++no;
                }
                continue;
            }
            int keyPass = pass * 0x20000000;
            if (pass == 0 && o->nv > 0) {
                int ubk;
                if (an0Box) ubk = aabbSmartSortBucket(camM, &camMQ, g_an0BMin[oi], g_an0BMax[oi]);
                else if (!o->an && o->hasSbs) ubk = aabbSmartSortBucket(camM, &camMQ, o->bmin, o->bmax);
                else {
                    const s32* p = o->bs ? o->bs : o->ctr;
                    int d = camZ32(camM, &camMQ, p[0], p[1], p[2]);
                    ubk = (d >> 21) + 512;
                    if (ubk < 0) ubk = 0; else if (ubk > 1023) ubk = 1023;
                }
                keyPass |= (ubk << 10) | (oi & 0x3FF);
            }
            ord[no] = oi; key[no] = keyPass; ++no;
        }
    }
    for (int i = 1; i < no; ++i) { int ko = ord[i], kk = key[i], j = i - 1; while (j >= 0 && key[j] > kk) { ord[j+1] = ord[j]; key[j+1] = key[j]; --j; } ord[j+1] = ko; key[j+1] = kk; }

    const int scScale = C->sceneScale;
    const int sw = (scScale >= 1) ? (C->w >> 1) : C->w;
    const int sh = (scScale >= 2) ? (C->h >> 1) : C->h;
    const SceneDrawCtx D = { C, S, cam, camM, &camMQ, fx, fy, sw, sh, scScale };
    int curTvObj = -1;

    for (int q = 0; q < no; ++q) {
        int item = ord[q];
        if (item < 0) {
            int ci = -(item + 1);
            if (scScale == 0 && S->obj[S->chunks[ci].objIdx].fastXform) drawSceneChunkFast(&D, ci, &curTvObj);
            else drawSceneChunk(&D, ci, &curTvObj);
            continue;
        }
        curTvObj = -1;
        const BL4SObj* o = &S->obj[item];
        if (!o->an) {
            drawSceneObjStatic(&D, item);
        } else if (o->sk && useSkZero && g_skZeroOff[item] != 0xFFFFu) {
            drawSceneObjSkZero(&D, item);
        } else {
            drawSceneObjAnim(&D, item);
        }
    }
    C->sMod = 0;
}

void BL4_StageAmbient(const s32 col[5][3], s32 x, s32 y, s32 out[3]) {   /* weights (+-x +-y)/800 clamped at 0, exactly as the original */
    s32 w[4]; w[0] = (y - x) / 800; w[1] = (x + y) / 800; w[2] = (x - y) / 800; w[3] = (-x - y) / 800;
    for (int c = 0; c < 3; ++c) { s32 v = col[4][c]; for (int i = 0; i < 4; ++i) if (w[i] > 0) v += (s32)(((s64)w[i] * (col[i][c] - col[4][c])) >> 16); out[c] = v; }
}


/* ============================================================ animation */
int BL4_AnimLoad(BL4AnimPack* a, const u8* d, int len) {
    if (len < 16 || rd32(d) != 0x31414C42u) return 1;
    a->nClips = (int)rd32(d+4); a->base = d; return 0;
}
const u8* BL4_AnimDir(const BL4AnimPack* a, int idx) { return (idx < 0 || idx >= a->nClips) ? 0 : a->base + rd32(a->base+8) + idx * 64; }
void BL4_AnimRange(const u8* e, u32* off, u32* size) { *off = rd32(e+32); *size = rd32(e+60); }
int BL4_ClipFromData(const u8* e, const u8* data, BL4Clip* c) {
    for (int i = 0; i < 32; ++i) c->name[i] = (char)e[i]; c->name[32] = 0;
    c->nFrames = (int)rd32(e+36); c->fps = (int)rd32(e+40); c->nRot = (int)rd32(e+44); c->nSRot = (int)rd32(e+48); c->nPos = (int)rd32(e+52); c->nSPos = (int)rd32(e+56);
    const u8* p = data;
    c->rotIdx = (const u16*)p; p += (c->nRot * 2 + 3) & ~3; c->rot = (const s16*)p; p += c->nFrames * c->nRot * 8;
    c->srotIdx = (const u16*)p; p += (c->nSRot * 2 + 3) & ~3; c->srot = (const s16*)p; p += c->nSRot * 8;
    c->posIdx = (const u16*)p; p += (c->nPos * 2 + 3) & ~3; c->pos = (const s32*)p; p += c->nFrames * c->nPos * 12;
    c->sposIdx = (const u16*)p; p += (c->nSPos * 2 + 3) & ~3; c->spos = (const s32*)p;
    return 0;
}
int BL4_AnimGet(const BL4AnimPack* a, int idx, BL4Clip* c) {
    const u8* e = BL4_AnimDir(a, idx); if (!e) return 1;
    return BL4_ClipFromData(e, a->base + rd32(e+32), c);
}
static int strEqCI(const char* a, const char* b) {
    while (*a && *b) {
        char ca = (*a >= 'A' && *a <= 'Z') ? (char)(*a + 32) : *a;
        char cb = (*b >= 'A' && *b <= 'Z') ? (char)(*b + 32) : *b;
        if (ca != cb) return 0;
        ++a; ++b;
    }
    return (*a == 0 && *b == 0);
}
static int strPrefCI(const char* s, const char* p) {
    while (*p) {
        if (!*s) return 0;
        char cs = (*s >= 'A' && *s <= 'Z') ? (char)(*s + 32) : *s;
        char cp = (*p >= 'A' && *p <= 'Z') ? (char)(*p + 32) : *p;
        if (cs != cp) return 0;
        ++s; ++p;
    }
    return 1;
}
/* Verified 279/279 original KDF skeleton-to-Bruce channel remap tables (0 data re-copy!):
 * In the original game, 116 of 279 .anm clips were authored on Master (92 bones, +22 beard/cloth shift),
 * Brick (70 bones, 21 swapped face channels), or SinFu (70 bones, 17 swapped face channels).
 * BLM2 skel[].ri/pi use Bruce's 0..69 bone-index space; remapping clip channels restores 100% original bone binding! */
static const s8 KMasterToBruce[92] = {
     0, 1, 2, 3, 4, 5, 6, 7, 15,18, 8, 9,10,17,16,25,21,13,22,27,28,11,12,29,19,20,26,24,14,23,
    -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
    30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69
};
static const s8 KBrickToBruce[70] = {
     0, 1, 2, 3, 4, 5, 6, 7, 17,24,26,23,25,22,21,28,20,19,18,16,27,15,14,13,29,12,11,10, 9, 8,
    30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69
};
static const s8 KSinFuToBruce[70] = {
     0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,29,13,14,15,27,16,17,18,19,20,28,21,22,25,23,26,24,
    30,31,32,33,34,35,36,37,38,39,40,41,42,43,44,45,46,47,48,49,50,51,52,53,54,55,56,57,58,59,60,61,62,63,64,65,66,67,68,69
};
static const s8* clipChannelRemap(const char* name, int* outLen) {
    *outLen = 0;
    if (!name || !name[0]) return 0;
    if (strEqCI(name, "all_idle_face_up_forsmallguy") ||
        strEqCI(name, "all_idle_face_down_forsmallguy") ||
        strEqCI(name, "master_grabbed_02_forset01")) {
        *outLen = 92; return KMasterToBruce;
    }
    if (strPrefCI(name, "m03_") ||
        strEqCI(name, "all_idle_face_up_forbigguy") ||
        strEqCI(name, "all_idle_face_down_forbigguy")) {
        *outLen = 70; return KBrickToBruce;
    }
    if (strPrefCI(name, "m04_") &&
        !strEqCI(name, "m04_grab_01_forbigguy") &&
        !strEqCI(name, "m04_grab_01_forsmallguy") &&
        !strEqCI(name, "m04_idle_01") &&
        !strEqCI(name, "m04_idle_02") &&
        !strEqCI(name, "m04_idle_03") &&
        !strEqCI(name, "m04_victory_02")) {
        *outLen = 70; return KSinFuToBruce;
    }
    return 0;
}
static int findSlotRemap(const u16* idx, int n, int key, const s8* remap, int remapLen) {
    if (key < 0) return -1;
    if (!remap) {
        for (int i = 0; i < n; ++i) if ((int)idx[i] == key) return i;
        return -1;
    }
    for (int i = 0; i < n; ++i) {
        int ch = (int)idx[i];
        if (ch < remapLen && (int)remap[ch] == key) return i;
    }
    return -1;
}
void BL4_AnimBind(const BL4Model* m, const BL4Clip* c, BL4Bind* b) {
    for (int i = 0; i < BL4_MAXSKEL; ++i) b->rot[i] = b->srot[i] = b->pos[i] = b->spos[i] = -1;
    int remapLen = 0;
    const s8* remap = clipChannelRemap(c->name, &remapLen);
    for (int i = 0; i < m->nSkel; ++i) {
        int ri = m->skel[i].ri, pi = m->skel[i].pi;
        b->rot[i]  = (s8)findSlotRemap(c->rotIdx,  c->nRot,  ri, remap, remapLen);
        b->srot[i] = (s8)findSlotRemap(c->srotIdx, c->nSRot, ri, remap, remapLen);
        b->pos[i]  = (s8)findSlotRemap(c->posIdx,  c->nPos,  pi, remap, remapLen);
        b->spos[i] = (s8)findSlotRemap(c->sposIdx, c->nSPos, pi, remap, remapLen);
    }
}
static void qnorm4(s32* q) {                       /* unit quaternion (1.0 = 65536): rsqrt table + 1 Newton step */
    s64 l2 = (s64)q[0]*q[0] + (s64)q[1]*q[1] + (s64)q[2]*q[2] + (s64)q[3]*q[3];
    if (l2 < 16) { q[0] = q[1] = q[2] = 0; q[3] = 65536; return; }
    u32 hi = (u32)(l2 >> 32); int e = hi ? 64 - clz32(hi) : 32 - clz32((u32)l2);
    int s0 = e - 32, sh2 = s0 + (s0 & 1);
    u32 mm = sh2 >= 0 ? (u32)(l2 >> sh2) : (u32)(l2 << (-sh2));
    u32 R0 = BL4_RSQ[(mm >> 24) - 64]; s64 u = ((s64)mm * R0) >> 32, w = u * (s64)R0;
    u32 f = (u32)(((s64)3 << 60) - w >> 31); u32 R1 = (u32)(((s64)R0 * f) >> 30); int sh = 30 + (sh2 >> 1);
    for (int i = 0; i < 4; ++i) q[i] = (s32)(((s64)q[i] * R1) >> sh);
}
static void qmul16(const s32* a, const s32* b, s32* o) {   /* Hamilton product, xyzw */
    s32 x = (s32)(((s64)a[3]*b[0] + (s64)a[0]*b[3] + (s64)a[1]*b[2] - (s64)a[2]*b[1]) >> 16);
    s32 y = (s32)(((s64)a[3]*b[1] - (s64)a[0]*b[2] + (s64)a[1]*b[3] + (s64)a[2]*b[0]) >> 16);
    s32 z = (s32)(((s64)a[3]*b[2] + (s64)a[0]*b[1] - (s64)a[1]*b[0] + (s64)a[2]*b[3]) >> 16);
    s32 w = (s32)(((s64)a[3]*b[3] - (s64)a[0]*b[0] - (s64)a[1]*b[1] - (s64)a[2]*b[2]) >> 16);
    o[0] = x; o[1] = y; o[2] = z; o[3] = w;
}
static void q2m16(const s32* q, const s32* t, s32* m) {    /* 3x4 = [R(q) | t] ; same formulas as bl2_model.q2m */
    s32 x = q[0], y = q[1], z = q[2], w = q[3];
    s32 xx = mulf(x,x), yy = mulf(y,y), zz = mulf(z,z), xy = mulf(x,y), xz = mulf(x,z), yz = mulf(y,z), xw = mulf(x,w), yw = mulf(y,w), zw = mulf(z,w);
    m[0] = 65536 - 2*(yy+zz); m[1] = 2*(xy-zw); m[2] = 2*(xz+yw); m[3] = t[0];
    m[4] = 2*(xy+zw); m[5] = 65536 - 2*(xx+zz); m[6] = 2*(yz-xw); m[7] = t[1];
    m[8] = 2*(xz-yw); m[9] = 2*(yz+xw); m[10] = 65536 - 2*(xx+yy); m[11] = t[2];
}
static inline void SampleSkelLocal(const BL4SkelBone* sb, const BL4Clip* c, int rs, int ss, int ps, int sp,
                                   int f0, int f1, int fr, s32 ql[4], s32 t[3]) {
    s32 rq[4] = { (s32)sb->q[0] << 2, (s32)sb->q[1] << 2, (s32)sb->q[2] << 2, (s32)sb->q[3] << 2 }, q[4];
    int has = 0;
    if (rs >= 0) {
        const s16* a = c->rot + (f0 * c->nRot + rs) * 4; const s16* b = c->rot + (f1 * c->nRot + rs) * 4;
        int dot = a[0]*b[0] + a[1]*b[1] + a[2]*b[2] + a[3]*b[3]; int sg = dot < 0 ? -1 : 1;
        for (int k = 0; k < 4; ++k) { s32 av = (s32)a[k] << 4, bv = sg * ((s32)b[k] << 4); q[k] = av + (s32)(((s64)(bv - av) * fr) >> 16); }
        qnorm4(q); has = 1;
    } else if (ss >= 0) {
        for (int k = 0; k < 4; ++k) q[k] = (s32)c->srot[ss*4 + k] << 2;
        has = 1;
    }
    if (has) qmul16(rq, q, ql); else { ql[0] = rq[0]; ql[1] = rq[1]; ql[2] = rq[2]; ql[3] = rq[3]; }
    t[0] = sb->t[0]; t[1] = sb->t[1]; t[2] = sb->t[2];
    if (ps >= 0 || sp >= 0) {
        s32 d[3];
        if (ps >= 0) {
            const s32* a = c->pos + (f0 * c->nPos + ps) * 3; const s32* b = c->pos + (f1 * c->nPos + ps) * 3;
            for (int k = 0; k < 3; ++k) d[k] = (a[k] + (s32)(((s64)(b[k] - a[k]) * fr) >> 16)) * 16;
        } else for (int k = 0; k < 3; ++k) d[k] = c->spos[sp*3 + k] * 16;
        s32 z3[3] = { 0, 0, 0 }, Rr[12]; q2m16(rq, z3, Rr);
        for (int r = 0; r < 3; ++r) t[r] += (s32)(((s64)Rr[r*4 + 0] * d[0] + (s64)Rr[r*4 + 1] * d[1] + (s64)Rr[r*4 + 2] * d[2]) >> 16);
    }
}

static s32 g_Wa[BL4_MAXSKEL][12];
void BL4_PoseFromClip(const BL4Model* m, const BL4Clip* c, const BL4Bind* bd, s32 frame16, int loop, BL4Pose* out) {
    int nf = c->nFrames; int f0 = frame16 >> 16, fr = frame16 & 0xFFFF;
    if (f0 < 0) { f0 = 0; fr = 0; } if (f0 >= nf) { f0 = nf - 1; fr = 0; }
    int f1 = f0 + 1; if (f1 >= nf) f1 = loop ? 0 : f0;
    for (int i = 0; i < m->nSkel; ++i) {
        const BL4SkelBone* sb = &m->skel[i];
        s32 ql[4], t[3];
        SampleSkelLocal(sb, c, bd->rot[i], bd->srot[i], bd->pos[i], bd->spos[i], f0, f1, fr, ql, t);
        s32 L[12]; q2m16(ql, t, L);
        if (sb->parent >= 0) BL4_MatMul(g_Wa[sb->parent], L, g_Wa[i]); else for (int k = 0; k < 12; ++k) g_Wa[i][k] = L[k];
        if (sb->meshBone >= 0) BL4_MatMul(g_Wa[i], sb->M, out->W[sb->meshBone]);
    }
    for (int i = 0; i < m->nExtra; ++i) {                      /* cloth bones follow their mesh parent; root-level ones (no parent) stay at bind: W = local */
        int mb = m->extra[i].meshBone, mp = m->extra[i].meshParent;
        if (mp >= 0) BL4_MatMul(out->W[mp], m->local[mb], out->W[mb]); else for (int k = 0; k < 12; ++k) out->W[mb][k] = m->local[mb][k];
    }
}

void BL4_PoseFromBlendClips(const BL4Model* m, const BL4Clip* cA, const BL4Bind* bA, s32 fA16, int loopA,
                            const BL4Clip* cB, const BL4Bind* bB, s32 fB16, int loopB, s32 w16, BL4Pose* out) {
    if (w16 <= 0)     { BL4_PoseFromClip(m, cA, bA, fA16, loopA, out); return; }
    if (w16 >= 65536) { BL4_PoseFromClip(m, cB, bB, fB16, loopB, out); return; }
    int nfA = cA->nFrames, fA0 = fA16 >> 16, frA = fA16 & 0xFFFF;
    if (fA0 < 0) { fA0 = 0; frA = 0; } if (fA0 >= nfA) { fA0 = nfA - 1; frA = 0; }
    int fA1 = fA0 + 1; if (fA1 >= nfA) fA1 = loopA ? 0 : fA0;
    int nfB = cB->nFrames, fB0 = fB16 >> 16, frB = fB16 & 0xFFFF;
    if (fB0 < 0) { fB0 = 0; frB = 0; } if (fB0 >= nfB) { fB0 = nfB - 1; frB = 0; }
    int fB1 = fB0 + 1; if (fB1 >= nfB) fB1 = loopB ? 0 : fB0;
    for (int i = 0; i < m->nSkel; ++i) {
        const BL4SkelBone* sb = &m->skel[i];
        s32 qlA[4], tA[3], qlB[4], tB[3], ql[4], t[3];
        SampleSkelLocal(sb, cA, bA->rot[i], bA->srot[i], bA->pos[i], bA->spos[i], fA0, fA1, frA, qlA, tA);
        SampleSkelLocal(sb, cB, bB->rot[i], bB->srot[i], bB->pos[i], bB->spos[i], fB0, fB1, frB, qlB, tB);
        s64 dot = (s64)qlA[0]*qlB[0] + (s64)qlA[1]*qlB[1] + (s64)qlA[2]*qlB[2] + (s64)qlA[3]*qlB[3];
        int sg = (dot < 0) ? -1 : 1;
        for (int k = 0; k < 4; ++k) {
            s32 bv = sg * qlB[k];
            ql[k] = qlA[k] + (s32)(((s64)(bv - qlA[k]) * w16) >> 16);
        }
        qnorm4(ql);
        for (int k = 0; k < 3; ++k) t[k] = tA[k] + (s32)(((s64)(tB[k] - tA[k]) * w16) >> 16);
        s32 L[12]; q2m16(ql, t, L);
        if (sb->parent >= 0) BL4_MatMul(g_Wa[sb->parent], L, g_Wa[i]); else for (int k = 0; k < 12; ++k) g_Wa[i][k] = L[k];
        if (sb->meshBone >= 0) BL4_MatMul(g_Wa[i], sb->M, out->W[sb->meshBone]);
    }
    for (int i = 0; i < m->nExtra; ++i) {
        int mb = m->extra[i].meshBone, mp = m->extra[i].meshParent;
        if (mp >= 0) BL4_MatMul(out->W[mp], m->local[mb], out->W[mb]); else for (int k = 0; k < 12; ++k) out->W[mb][k] = m->local[mb][k];
    }
}

/* ---- pose cross-fade (zero 64-bit divisions: uses fast BL4_RSQ normalize16!) */
void BL4_PoseBlend(const BL4Model* m, const BL4Pose* a, const BL4Pose* b, s32 w16, BL4Pose* out)
{
    for (int i = 0; i < m->nBones; ++i)
        {
        s32 t[12];
        for (int k = 0; k < 12; ++k) t[k] = (s32)(a->W[i][k] + (((s64)(b->W[i][k] - a->W[i][k]) * w16) >> 16));
        s32 r0[3] = { t[0], t[1], t[2] }, r1[3] = { t[4], t[5], t[6] };
        normalize16(r0);
        s32 d = (s32)(((s64)r0[0] * r1[0] + (s64)r0[1] * r1[1] + (s64)r0[2] * r1[2]) >> 16);
        for (int c = 0; c < 3; ++c) r1[c] -= (s32)(((s64)r0[c] * d) >> 16);
        normalize16(r1);
        s32 r2[3] = {
            (s32)(((s64)r0[1] * r1[2] - (s64)r0[2] * r1[1]) >> 16),
            (s32)(((s64)r0[2] * r1[0] - (s64)r0[0] * r1[2]) >> 16),
            (s32)(((s64)r0[0] * r1[1] - (s64)r0[1] * r1[0]) >> 16)
        };
        for (int c = 0; c < 3; ++c) { out->W[i][c] = r0[c]; out->W[i][4 + c] = r1[c]; out->W[i][8 + c] = r2[c]; }
        out->W[i][3] = t[3]; out->W[i][7] = t[7]; out->W[i][11] = t[11];
        }
}
