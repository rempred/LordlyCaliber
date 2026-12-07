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
extern s32 D_801E5FF0[];

typedef void BattleEffectUpdate(u16, void *, void *);
extern BattleEffectUpdate *D_801E64C8[];

static __inline__ Fx224 *take_free_effect(void) {
    Fx224 *node = ((void *)0);
    if (D_801D0714 != 0xFFFF) {
        node = &D_801D081C[D_801D0714];
        node->kind = 0;
        D_801D0714 = node->link;
    }
    return node;
}

static __inline__ void return_effect_to_free_list(Fx224 *node) {
    /* Retail clears kind again when the unlinked node enters the free list. */
    ((volatile Fx224 *)node)->kind = 0;
    node->link = D_801D0714;
    D_801D0714 = node - D_801D081C;
}

static __inline__ void prepend_effect(Fx224 *node) {
    u16 index = node - D_801D081C;
    u16 prev;
    if (D_801D0724 != 0xFFFF) {
        Fx224 *previous_head = D_801D081C + D_801D0724;
        previous_head->prev = index;
    }
    prev = D_801D0724;
    D_801D0724 = index;
    node->next = prev;
    if (D_801D0818 == 0xFFFF) {
        D_801D0818 = index;
    }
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

static __inline__ void offset_matching_effects(Fx224 *effect) {
    s32 index = D_801D0724;
    Fx224 *node;
    effect->y = 0;
    effect->floor = 0;
    effect->speed = 0;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &D_801D081C[index];
        if (node != effect && node->group == effect->group) {
            node->floor -= D_801E5FF0[effect->kind];
            node->speed = 1;
        }
        index = node->next;
    } while (index != 0xFFFF);
}

void func_002267A8(void *record, int kind, int value)
{
    Fx224 *node = take_free_effect();
    while (!node) {
        node = &D_801D081C[D_801D0818];
        unlink_effect(node);
        return_effect_to_free_list(node);
        node = take_free_effect();
    }
    node->kind = kind;
    node->group = (s32)record;
    node->unk10 = value;
    node->next = node->prev = 0xFFFF;
    prepend_effect(node);
    D_801E64C8[kind](0, node, node->unk22 + 2);
    node->state = 0x80;
    offset_matching_effects(node);
}
