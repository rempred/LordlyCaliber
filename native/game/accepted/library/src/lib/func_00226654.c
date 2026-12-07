#include "common/types.h"

typedef struct {
    u16 link;
    u16 next;
    u16 prev;
    u16 unk06;
    s32 kind;
    s32 group;
    s32 unk10;
    s32 y;
    s32 floor;
    s32 speed;
    s16 state;
    u8 unk22[0x62];
} Fx224;
extern u16 D_801D0724;
extern u16 D_801D0818;
extern Fx224 *D_801D081C;

static __inline__ void unlink_effect(Fx224 *node)
{
    u16 index = node - D_801D081C;

    if (node->prev != 0xFFFF) {
        Fx224 *adjacent = D_801D081C + node->prev;
        adjacent->next = node->next;
    }
    if (node->next != 0xFFFF) {
        Fx224 *adjacent = D_801D081C + node->next;
        adjacent->prev = node->prev;
    }
    if (D_801D0818 == index) {
        D_801D0818 = node->prev;
    }
    if (D_801D0724 == index) {
        D_801D0724 = node->next;
    }
    node->kind = 0;
}

void func_00226654(Fx224 *node)
{
    unlink_effect(node);
}
