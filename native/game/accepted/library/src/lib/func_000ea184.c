#include "common/types.h"

typedef union {
    s32 packed;
    struct { s16 x, y; } axis;
} DialoguePosition;

typedef struct {
    u8 prefix[0x24];
    DialoguePosition position, target;
    u8 fields2C[0xC];
    u16 step;
    u8 fields3A[4];
    u8 arrived;
} DialogueMovement;
extern DialogueMovement *D_8019E194;

static inline void move_axis(s16 *position, s16 *target, u16 *amount)
{
    if (*position > *target) {
        *position -= *amount;
        if (*position < *target)
            *position = *target;
    } else {
        *position += *amount;
        if (*position > *target)
            *position = *target;
    }
}

void func_000ea184(void)
{
    move_axis(&D_8019E194->position.axis.x, &D_8019E194->target.axis.x, &D_8019E194->step);
    move_axis(&D_8019E194->position.axis.y, &D_8019E194->target.axis.y, &D_8019E194->step);
    if (D_8019E194->position.packed == D_8019E194->target.packed)
        D_8019E194->arrived = 1;
}
