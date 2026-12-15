#include "common/mus_voice.h"

typedef double f64;
typedef struct {
    u32 w0;
    u32 w1;
} Acmd;

u32 os_virtual_to_physical(void *addr);
Acmd *func_000177b0(N_PVoice *e, s16 *outp, Acmd *p);
s16 func_00016efc(f64 vol, f64 tgt, s32 count, u16 *ratel);
extern s16 D_800A9D40[];
Acmd *func_00016cdc(void *filter, s16 *inp, s16 *outp, s32 outCount, Acmd *p);

enum {
    N_A_LEFT_RAMP = 0,
    N_A_RIGHT_RAMP = 4,
    N_A_LEFT_VOLUME = 6,
    N_A_CONTINUE = 0,
    N_A_INIT = 1
};

#define N_A_SHIFTL(value, shift, width) \
    (((u32)(value) & ((1u << (width)) - 1)) << (shift))

/* Plain blocks preserve KMC scheduling. The second volume word holds the two
 * halves of a ramp rate or the dry and wet levels. */
#define N_A_SETVOL(packet, mode, volume, high, low) { \
    Acmd *command = (packet); \
    command->w0 = N_A_SHIFTL(9, 24, 8) | N_A_SHIFTL(mode, 16, 8) | N_A_SHIFTL(volume, 0, 16); \
    command->w1 = N_A_SHIFTL(high, 16, 16) | N_A_SHIFTL(low, 0, 16); \
}

#define N_A_ENVMIXER(packet, flags, right_volume, state) { \
    Acmd *command = (packet); \
    command->w0 = N_A_SHIFTL(3, 24, 8) | N_A_SHIFTL(flags, 16, 8) | N_A_SHIFTL(right_volume, 0, 16); \
    command->w1 = os_virtual_to_physical(state); \
}

Acmd *func_00016cdc(void *filter, s16 *inp, s16 *outp, s32 outCount, Acmd *p)
{
    Acmd *ptr = p;
    N_PVoice *e = filter;

    if (e->em_motion != 1 || !outCount) {
        return ptr;
    }
    ptr = func_000177b0(e, inp, p);
    if (e->em_first) {
        e->em_first = 0;
        e->em_ltgt = (e->em_volume * D_800A9D40[e->em_pan]) >> 15;
        e->em_lratm = func_00016efc((f64)e->em_cvolL, (f64)e->em_ltgt, e->em_segEnd, &e->em_lratl);
        e->em_rtgt = (e->em_volume * D_800A9D40[128 - e->em_pan - 1]) >> 15;
        e->em_rratm = func_00016efc((f64)e->em_cvolR, (f64)e->em_rtgt, e->em_segEnd, &e->em_rratl);

        N_A_SETVOL(ptr++, N_A_LEFT_RAMP, e->em_ltgt, e->em_lratm, e->em_lratl);
        N_A_SETVOL(ptr++, N_A_LEFT_VOLUME, e->em_cvolL, e->em_dryamt, e->em_wetamt);
        N_A_SETVOL(ptr++, N_A_RIGHT_RAMP, e->em_rtgt, e->em_rratm, e->em_rratl);
        N_A_ENVMIXER(ptr++, N_A_INIT, e->em_cvolR, e->em_state);
    } else {
        N_A_ENVMIXER(ptr++, N_A_CONTINUE, 0, e->em_state);
    }
    *inp += 184 << 1;
    e->em_delta += 184;
    return ptr;
}
