#include "game/scenario_18f100_slots.h"

extern u8 D_8021B309;
extern float D_8021B2F0, D_8021B2F4, D_8021B2F8, D_8021B2FC;

static __inline__ void slot_position(u8 input_slot, float *x, float *y)
{
    float left, top;
    u8 original_slot = input_slot;
    u8 slot;
    if (original_slot >= D_8021B309) {
        left = 24.0f;
        top = 162.0f;
        slot = input_slot - D_8021B309;
    } else {
        left = 214.0f;
        top = 22.0f;
        slot = original_slot;
    }
    if (slot < 3) {
        *x = left + slot * 18 + 12.0f;
        *y = top + 4.0f;
    } else if (slot < 7) {
        *x = left + (slot - 3) * 18 + 4.0f;
        *y = top + 18.0f + 4.0f;
    } else {
        *x = left + (slot - 7) * 18 + 12.0f;
        *y = top + 36.0f + 4.0f;
    }
}

static __inline__ void place_slot(s32 value, float *x, float *y)
{
    u8 position = value;
    slot_position(position, x, y);
}

void func_00194C50(s32 first, s32 second)
{
    place_slot(first, &D_8021B2F0, &D_8021B2F4);
    place_slot(second, &D_8021B2F8, &D_8021B2FC);
}
