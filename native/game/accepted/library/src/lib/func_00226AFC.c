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
extern u16 D_801D0714;

typedef void BattleEffectUpdate(u16, void *, void *);
extern BattleEffectUpdate *D_801E64C8[];

static __inline__ void return_effect_to_free_list(Fx224 *node) {
    /* Retail clears kind again when the unlinked node enters the free list. */
    ((volatile Fx224 *)node)->kind = 0;
    node->link = D_801D0714;
    D_801D0714 = node - D_801D081C;
}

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

static __inline__ void advance_effect_positions(void) {
    s32 index = D_801D0724;
    Fx224 *node;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &D_801D081C[index];
        index = node->y;
        if (node->floor < index) {
            node->y -= node->speed;
            node->speed++;
            if (node->y <= node->floor) {
                node->y = node->floor;
                node->speed = 0;
            }
        }
        index = node->next;
    } while (index != 0xFFFF);
}

void func_00226AFC(void)
{
    s32 index = D_801D0818;
    while (index != 0xFFFF) {
        Fx224 *node = &D_801D081C[index];
        if (node->kind != 0) {
            if ((u16)node->state < 0x80) {
                if ((u16)node->state == 1) {
                    unlink_effect(node);
                    return_effect_to_free_list(node);
                }
            } else {
                D_801E64C8[node->kind](node->state, node, node->unk22 + 2);
            }
        }
        index = node->prev;
    }
    advance_effect_positions();
}
