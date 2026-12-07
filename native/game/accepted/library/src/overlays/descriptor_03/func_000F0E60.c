#include "common/types.h"
#include "game/ovl03_curve.h"

typedef struct {
    u8 pad00[0xE8];
    Curve ***groups;
    float (*values)[10];
    u8 padF0[9];
    u8 enabled;
} Ovl03GroupState;

extern Ovl03GroupState *D_801ABA58;
extern u8 D_8018F56D;

void func_000F0E60(s32 frame, s32 count)
{
    float time = frame / 30.0f;
    s32 group;
    s32 slot;

    if (D_801ABA58->enabled && D_8018F56D) {
        for (group = 0; group < count; group++) {
            Curve **entries = D_801ABA58->groups[group];
            for (slot = 0; slot < 10; slot++) {
                if (entries[slot]) {
                    D_801ABA58->values[group][slot] = func_000F4AFC(entries[slot], time);
                }
            }
        }
    }
}
