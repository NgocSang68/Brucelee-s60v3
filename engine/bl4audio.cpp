#include "bl4audio.h"
static u32 rd32(const u8* p) { return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24); }
static int rd16(const u8* p) { return p[0] | (p[1] << 8); }
void BA_SetRate(BAMixer* m, int r) { m->outRate = r; }
void BA_Init(BAMixer* m, int outRate, int sfx, int mus)
{
    m->outRate = outRate; m->sfxVol = sfx; m->musVol = mus; m->paused = 0; m->fightSfxPaused = 0; m->seq = 0; m->played = m->stolen = 0;
    for (int i = 0; i < BA_VOICES; ++i) { m->v[i].active = 0; m->v[i].isFight = 0; m->v[i].voiceSlot = -1; }
    m->mus.active = 0; m->mus.loaded = 0;
}
void BA_PlayVoice(BAMixer* m, const s16* pcm, int n, int rate, int vol, int isFight, int voiceSlot)
{
    if (!pcm || n <= 0 || rate <= 0 || m->outRate <= 0) return;
    int k = -1;
    if (voiceSlot >= 0)
        {
        /* Per-fighter vocal channel: cleanly cut off prior long shout/scream on this same fighter slot */
        for (int i = 0; i < BA_VOICES; ++i)
            {
            if (m->v[i].active && m->v[i].voiceSlot == (s8)voiceSlot)
                {
                m->v[i].active = 0;
                if (k < 0) k = i;
                }
            }
        }
    if (k < 0) for (int i = 0; i < BA_VOICES; ++i) if (!m->v[i].active) { k = i; break; }
    if (k < 0) { k = 0; for (int i = 1; i < BA_VOICES; ++i) if (m->v[i].seq < m->v[k].seq) k = i; m->stolen++; }
    BAVoice* v = &m->v[k]; v->pcm = pcm; v->n = n; v->idx = 0; v->frac = 0;
    v->step = ((u32)rate << 16) / (u32)m->outRate; v->vol = vol; v->active = 1; v->isFight = isFight ? 1 : 0;
    v->voiceSlot = (s8)voiceSlot; v->seq = ++m->seq; m->played++;
}
void BA_PlayEx(BAMixer* m, const s16* pcm, int n, int rate, int vol, int isFight) { BA_PlayVoice(m, pcm, n, rate, vol, isFight, -1); }
void BA_Play(BAMixer* m, const s16* pcm, int n, int rate, int vol) { BA_PlayVoice(m, pcm, n, rate, vol, 1, -1); }
void BA_StopSlot(BAMixer* m, int voiceSlot)
{
    if (voiceSlot < 0) return;
    for (int i = 0; i < BA_VOICES; ++i) if (m->v[i].active && m->v[i].voiceSlot == (s8)voiceSlot) m->v[i].active = 0;
}
void BA_SetFightSfxPaused(BAMixer* m, int paused) { m->fightSfxPaused = paused ? 1 : 0; }
void BA_StopFightSfx(BAMixer* m) { for (int i = 0; i < BA_VOICES; ++i) if (m->v[i].isFight) m->v[i].active = 0; }
void BA_StopAll(BAMixer* m) { for (int i = 0; i < BA_VOICES; ++i) m->v[i].active = 0; }
static int MusRefill(BAMixer* m)                                  /* keep buf[0] = last sample, read directly into buf[1..] (0 copy buffer, 2x fewer SD reads!) */
{
    BAMusic* s = &m->mus;
    const s16 prevLast = s->bufLen > 0 ? s->buf[s->bufLen - 1] : 0;
    if (!s->bits8)
        {
        u8* dst = (u8*)(s->buf + 1);
        int got = s->read(s->user, dst, BA_MBUF * 2);
        if (got < 2) { s->rewind(s->user); got = s->read(s->user, dst, BA_MBUF * 2); if (got < 2) { s->active = 0; return 0; } }
        int cnt = got >> 1;
        s->buf[0] = prevLast;
        s->bufLen = cnt + 1;
        return 1;
        }
    u8* dst8 = (u8*)(s->buf + 1) + BA_MBUF;
    int got = s->read(s->user, dst8, BA_MBUF);
    if (got < 1) { s->rewind(s->user); got = s->read(s->user, dst8, BA_MBUF); if (got < 1) { s->active = 0; return 0; } }
    s->buf[0] = prevLast;
    for (int i = 0; i < got; ++i) s->buf[1 + i] = (s16)(((int)dst8[i] - 128) << 8);
    s->bufLen = got + 1;
    return 1;
}
void BA_MusicStart(BAMixer* m, int rate, int bits8, void* user, int (*read)(void*, u8*, int), void (*rewind)(void*))
{
    BAMusic* s = &m->mus; s->active = 0; s->bits8 = bits8; s->user = user; s->read = read; s->rewind = rewind; s->bufLen = 0; s->buf[0] = 0;
    s->step = ((u32)rate << 16) / (u32)m->outRate; s->vol = 256;
    if (!MusRefill(m)) return;
    s->pos = 1 << 16; s->active = 1;                              /* position 1 = first new sample (0 is the dummy previous one) */
}
void BA_MusicStop(BAMixer* m) { m->mus.active = 0; }
#if defined(__GNUC__) && (defined(__ARM_ARCH_6__) || defined(__ARM_ARCH_6J__) || defined(__ARM_ARCH_6K__) || defined(__ARM_ARCH_6Z__) || defined(__ARM_ARCH_6ZK__))
static inline s16 ba_ssat16(s32 x) { s32 r; __asm__("ssat %0, #16, %1" : "=r"(r) : "r"(x)); return (s16)r; }
#else
static inline s16 ba_ssat16(s32 x) { return (s16)(x > 32767 ? 32767 : (x < -32768 ? -32768 : x)); }
#endif
void BA_Render(BAMixer* m, s16* out, int n)
{
    if (m->paused) { for (int i = 0; i < n; ++i) out[i] = 0; return; }
    int anyVoice = 0;
    for (int k = 0; k < BA_VOICES; ++k)
        {
        const BAVoice* v = &m->v[k];
        if (v->active && !(v->isFight && m->fightSfxPaused)) { anyVoice = 1; break; }
        }
    BAMusic* s = &m->mus;
    if (!anyVoice)
        {
        /* Zero-SFX fast path: skips acc[256] clear, 12-voice scan, and ssat16 completely (100% bit-exact for 0<=musVol<=256!) */
        if (!s->active || m->musVol <= 0)
            {
            int i = 0;
            if ((((u32)(unsigned long)out) & 3u) == 0u)
                {
                u32* o32 = (u32*)out;
                for (; i + 1 < n; i += 2) *o32++ = 0u;
                }
            for (; i < n; ++i) out[i] = 0;
            return;
            }
        const int mvol = m->musVol;
        if (s->step == 0x10000u && (s->pos & 0xFFFFu) == 0u && mvol <= 256)
            {
            int i = 0;
            while (i < n && s->active)
                {
                u32 ip = s->pos >> 16;
                while ((int)ip + 1 >= s->bufLen) { s->pos -= (u32)(s->bufLen - 1) << 16; if (!MusRefill(m)) break; ip = s->pos >> 16; }
                if (!s->active) break;
                int avail = (s->bufLen - 1) - (int)ip;
                int take = n - i;
                if (take > avail) take = avail;
                const s16* sp = s->buf + ip;
                s16* dst = out + i;
                int j = 0;
                if (mvol == 256)
                    {
                    for (; j + 3 < take; j += 4)
                        {
                        dst[j] = sp[j]; dst[j + 1] = sp[j + 1]; dst[j + 2] = sp[j + 2]; dst[j + 3] = sp[j + 3];
                        }
                    for (; j < take; ++j) dst[j] = sp[j];
                    }
                else
                    {
                    for (; j + 3 < take; j += 4)
                        {
                        dst[j]     = (s16)(((int)sp[j]     * mvol) >> 8);
                        dst[j + 1] = (s16)(((int)sp[j + 1] * mvol) >> 8);
                        dst[j + 2] = (s16)(((int)sp[j + 2] * mvol) >> 8);
                        dst[j + 3] = (s16)(((int)sp[j + 3] * mvol) >> 8);
                        }
                    for (; j < take; ++j) dst[j] = (s16)(((int)sp[j] * mvol) >> 8);
                    }
                s->pos += (u32)take << 16;
                i += take;
                }
            for (; i < n; ++i) out[i] = 0;
            return;
            }
        }
    s32* acc = m->acc;
    for (int base = 0; base < n; base += 256)
        {
        int c = n - base < 256 ? n - base : 256;
        int z = 0;
        for (; z + 3 < c; z += 4) { acc[z] = 0; acc[z + 1] = 0; acc[z + 2] = 0; acc[z + 3] = 0; }
        for (; z < c; ++z) acc[z] = 0;
        for (int k = 0; k < BA_VOICES; ++k)
            {
            BAVoice* v = &m->v[k]; if (!v->active) continue;
            if (v->isFight && m->fightSfxPaused) continue;
            int gain = (v->vol * m->sfxVol) >> 8;
            u32 idx = v->idx, frac = v->frac, step = v->step;
            const s16* pcm = v->pcm;
            const u32 vn = (u32)v->n;
            if (step == 0x20000u && frac == 0u)
                {
                /* Exact 2:1 downsample (32 kHz SFX -> 16 kHz E72 output): 2x unrolled, zero interpolation! */
                int lim = (int)((vn - idx + 1u) >> 1);
                if (lim > c) lim = c;
                int i = 0;
                for (; i + 1 < lim; i += 2)
                    {
                    acc[i]     += ((int)pcm[idx]      * gain) >> 8;
                    acc[i + 1] += ((int)pcm[idx + 2u] * gain) >> 8;
                    idx += 4u;
                    }
                for (; i < lim; ++i)
                    {
                    acc[i] += ((int)pcm[idx] * gain) >> 8;
                    idx += 2u;
                    }
                if (idx >= vn) v->active = 0;
                }
            else if (step == 0x10000u && frac == 0u)
                {
                int lim = (int)(vn - idx);
                if (lim > c) lim = c;
                int i = 0;
                for (; i + 1 < lim; i += 2)
                    {
                    acc[i]     += ((int)pcm[idx]      * gain) >> 8;
                    acc[i + 1] += ((int)pcm[idx + 1u] * gain) >> 8;
                    idx += 2u;
                    }
                for (; i < lim; ++i)
                    {
                    acc[i] += ((int)pcm[idx++] * gain) >> 8;
                    }
                if (idx >= vn) v->active = 0;
                }
            else
                {
                for (int i = 0; i < c; ++i)
                    {
                    if (idx >= vn) { v->active = 0; break; }
                    int a = pcm[idx], b = (idx + 1u < vn) ? pcm[idx + 1u] : a, f = (int)((frac >> 8) & 255u);
                    acc[i] += (((a * (256 - f) + b * f) >> 8) * gain) >> 8;
                    frac += step; idx += (frac >> 16); frac &= 0xFFFFu;
                    }
                }
            v->idx = idx; v->frac = frac;
            }
        if (s->active)
            {
            const int mvol = m->musVol;
            if (s->step == 0x10000u && (s->pos & 0xFFFFu) == 0u)
                {
                /* Exact 1:1 native 16 kHz music stream: 2x unrolled, zero per-sample resampling! */
                int i = 0;
                while (i < c && s->active)
                    {
                    u32 ip = s->pos >> 16;
                    while ((int)ip + 1 >= s->bufLen) { s->pos -= (u32)(s->bufLen - 1) << 16; if (!MusRefill(m)) break; ip = s->pos >> 16; }
                    if (!s->active) break;
                    int avail = (s->bufLen - 1) - (int)ip;
                    int take = c - i;
                    if (take > avail) take = avail;
                    const s16* sp = s->buf + ip;
                    s32* ap = acc + i;
                    int j = 0;
                    for (; j + 1 < take; j += 2)
                        {
                        ap[j]     += ((int)sp[j]     * mvol) >> 8;
                        ap[j + 1] += ((int)sp[j + 1] * mvol) >> 8;
                        }
                    for (; j < take; ++j) ap[j] += ((int)sp[j] * mvol) >> 8;
                    s->pos += (u32)take << 16;
                    i += take;
                    }
                }
            else
                {
                for (int i = 0; i < c; ++i)
                    {
                    u32 ip = s->pos >> 16;
                    while ((int)ip + 1 >= s->bufLen) { s->pos -= (u32)(s->bufLen - 1) << 16; if (!MusRefill(m)) break; ip = s->pos >> 16; }
                    if (!s->active) break;
                    int a = s->buf[ip], b = s->buf[ip + 1], f = (int)((s->pos >> 8) & 255);
                    acc[i] += (((a * (256 - f) + b * f) >> 8) * mvol) >> 8; s->pos += s->step;
                    }
                }
            }
        s16* dst = out + base;
        int i = 0;
        for (; i + 1 < c; i += 2) { dst[i] = ba_ssat16(acc[i]); dst[i + 1] = ba_ssat16(acc[i + 1]); }
        for (; i < c; ++i) dst[i] = ba_ssat16(acc[i]);
        }
}
int BA_BankInfo(const u8* h, int* n, int* rate, u32* offDir, u32* offPcm)
{
    if (h[0] != 'B' || h[1] != 'S' || h[2] != 'N' || h[3] != 'D' || rd32(h + 4) != 1) return -1;
    *n = (int)rd32(h + 8); *rate = (int)rd32(h + 12); *offDir = rd32(h + 16); *offPcm = rd32(h + 20); return 0;
}
int BA_WavInfo(const u8* d, int len, int* rate, int* bits, int* dataOff, int* dataLen)
{
    if (len < 44 || d[0] != 'R' || d[1] != 'I' || d[2] != 'F' || d[3] != 'F' || d[8] != 'W') return -1;
    int p = 12, ok = 0;
    while (p + 8 <= len)
        {
        u32 sz = rd32(d + p + 4);
        if (d[p] == 'f' && d[p + 1] == 'm' && d[p + 2] == 't')
            { if (rd16(d + p + 8) != 1 || rd16(d + p + 10) != 1) return -2; *rate = (int)rd32(d + p + 12); *bits = rd16(d + p + 22); ok = 1; }
        else if (d[p] == 'd' && d[p + 1] == 'a' && d[p + 2] == 't' && d[p + 3] == 'a')
            { if (!ok || (*bits != 8 && *bits != 16)) return -3; *dataOff = p + 8; *dataLen = (int)sz; return 0; }
        p += 8 + (int)((sz + 1) & ~1u);
        }
    return -4;
}
