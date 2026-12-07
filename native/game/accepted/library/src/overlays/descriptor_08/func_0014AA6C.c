#include "common/types.h"

typedef struct {
    u8 next;
    u8 kind;
    u8 payload[0x8A];
} MapEffectSlot;

extern void *resource_alloc(u32 bytes);
extern void *D_801FDA44;
extern s16 D_801FDA40;
extern u8 D_801FDA42;

void func_0014AA6C(void)
{
    s32 index;
    D_801FDA40 = 16;
    D_801FDA44 = resource_alloc(16 * sizeof(MapEffectSlot));
    for (index = 0; index < D_801FDA40 - 1; index++) {
        ((MapEffectSlot *)D_801FDA44)[index].kind = 0;
        ((MapEffectSlot *)D_801FDA44)[index].next = index + 1;
    }
    ((MapEffectSlot *)D_801FDA44)[index].kind = 0;
    ((MapEffectSlot *)D_801FDA44)[index].next = 0xFF;
    D_801FDA42 = 0;
}
