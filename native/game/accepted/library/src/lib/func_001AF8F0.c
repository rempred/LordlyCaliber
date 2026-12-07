#include "game/scenario_1a9290.h"
#include "common/types.h"

typedef struct {
    u8 count;
    u8 pad01;
    u16 flags[32];
} ScenarioChoices;
extern ScenarioChoices D_801F0FE2;
extern u16 D_801F0FE4[];
extern u8 D_801F1024[], D_80196A38[];
extern u32 func_00022e60(void);
extern void memset_00023780(void *buffer, s32 size);

s32 func_001AF8F0(void)
{
    s32 candidates[17];
    s32 selected = -1;
    s32 count, marked, slot, ordinal;
    s32 bit, entry;

    memset_00023780(candidates, sizeof(candidates));
    marked = 0;
    count = 0;
    for (slot = 0; slot < D_801F0FE2.count; slot++) {
        bit = D_801F1024[slot];
        if (((D_80196A38[bit / 8] >> (bit % 8)) & 1) == 0) {
            candidates[count++] = slot;
            marked += D_801F0FE2.flags[slot] >> 15;
        }
    }
    candidates[count] = -1;
    if (count != 0) {
        if (marked != 0) {
            if (count == marked || (s32)func_00022e60() % 100 < 76) {
                ordinal = (s32)func_00022e60() % marked;
                for (slot = 0; candidates[slot] != -1; slot++) {
                    entry = candidates[slot];
                    if (D_801F0FE4[entry] & 0x8000) {
                        if (ordinal == 0) {
                            selected = entry;
                            break;
                        }
                        ordinal--;
                    }
                }
            } else {
                for (slot = 0; candidates[slot] != -1; slot++) {
                    entry = candidates[slot];
                    if (!(D_801F0FE4[entry] & 0x8000)) {
                        selected = entry;
                        break;
                    }
                }
            }
        } else {
            selected = candidates[0];
        }
    }
    if (selected != -1) {
        bit = D_801F1024[selected];
        D_80196A38[bit / 8] |= 1 << (bit % 8);
    }
    return selected;
}
