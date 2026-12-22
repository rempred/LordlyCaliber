/* Master BGM volume scaler for func_00012f64 (z64 0x012F64, RAM 0x80082B64, 340 B).
 * Scales song channels (unk78 == 0) by lc_bgm_scale (0..128) except in Sound Test
 * (D_800E810E == 16). Sound effects (unk78 != 0) are completely untouched.
 * Footer at offset 336..339: 'L', 'C', 'B', scale (0..128). */
#include "common/types.h"

typedef struct {
    u8 pad00[0x10];
    s32 unk10;
    u8 pad14[0x08];
    u32 unk1C;
    u8 pad20[0x58];
    void *unk78;
    u8 pad7C[0x22];
    s16 unk9E;
    u16 unkA0;
    u8 padA2[0x0E];
    s16 unkB0;
    u8 padB2[0x09];
    u8 unkBB;
    u8 unkBC;
    u8 unkBD;
    u8 unkBE;
    u8 padBF[0x05];
    u8 unkC4;
} LcMusChannel;

typedef struct {
    u8 *voices;    /* 0x800B1808 */
    u32 pad04[3];  /* 0x800B180C..0x800B1817 */
    s32 time;      /* 0x800B1818 */
    u16 fx_vol;    /* 0x800B181C */
    u16 song_vol;  /* 0x800B181E */
} LcMusState;

extern LcMusState lc_mus_state;
extern u16 D_800E810E;
extern const u8 lc_bgm_scale;

void func_00018810(void *voice, u32 volume, s32 time);
void func_000186e0(void *voice, u32 pan);

void func_00012f64(LcMusChannel *cp, s32 voice)
{
    LcMusState *ms = &lc_mus_state;
    u8 *vp;
    u32 v, m;
    __asm__("" : "=r"(ms) : "0"(ms));
    v = (u32)(cp->unkBC * cp->unkC4 * cp->unkBB * cp->unk9E) >> 13;
    if (v > 0x7FFFU) {
        v = 0x7FFFU;
    }
    m = ms->fx_vol;
    if (!cp->unk78) {
        m = ms->song_vol;
        if (D_800E810E != 16) {
            m = (m * lc_bgm_scale) >> 7;
        }
    }
    v = (v * m) >> 15;
    vp = ms->voices + voice * 28;
    if (cp->unk10 + 1) {
        u32 n = v * (u32)cp->unk10;
        u32 d = cp->unk1C;
        __asm__("" : "=r"(vp) : "0"(vp));
        __asm__("divu $0,%1,%2\n\tmflo %0" : "=r"(v) : "r"(n), "r"(d));
    }
    if (v != cp->unkA0) {
        cp->unkA0 = (u16)v;
        func_00018810(vp, v, ms->time);
    }
    v = ((u32)(cp->unkBD * cp->unkB0) >> 7) & 0x7FU;
    if (v != cp->unkBE) {
        cp->unkBE = (u8)v;
        func_000186e0(vp, v);
    }
}
