#include "common/mus_synth.h"

extern AlGlobalsLike *D_800A9E54;
extern void *D_800A9E50;

void func_00018630(void);

void func_00018380(void *globals, void *config)
{
    if (!D_800A9E50) {
        D_800A9E50 = globals;
        if (!D_800A9E54) {
            D_800A9E54 = globals;
            func_000189d0(config);
        }
    }
}

void func_000183c4(void)
{
    if (D_800A9E50) {
        func_00018630();
        D_800A9E50 = 0;
        D_800A9E54 = 0;
    }
}
