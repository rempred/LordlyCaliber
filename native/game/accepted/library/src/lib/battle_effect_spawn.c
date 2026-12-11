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
extern u16 g_battle_effect_active_head;
extern u16 g_battle_effect_active_tail;
extern Fx224 *g_battle_effect_pool;
extern u16 g_battle_effect_free_head;
extern s32 D_801E5FF0[];

typedef void BattleEffectUpdate(u16, void *, void *);
extern BattleEffectUpdate *g_battle_effect_update_table[];

static __inline__ Fx224 *take_free_effect(void) {
    Fx224 *node = ((void *)0);
    if (g_battle_effect_free_head != 0xFFFF) {
        node = &g_battle_effect_pool[g_battle_effect_free_head];
        node->kind = 0;
        g_battle_effect_free_head = node->link;
    }
    return node;
}

static __inline__ void return_effect_to_free_list(Fx224 *node) {
    /* Retail clears kind again when the unlinked node enters the free list. */
    ((volatile Fx224 *)node)->kind = 0;
    node->link = g_battle_effect_free_head;
    g_battle_effect_free_head = node - g_battle_effect_pool;
}

static __inline__ void prepend_effect(Fx224 *node) {
    u16 index = node - g_battle_effect_pool;
    u16 prev;
    if (g_battle_effect_active_head != 0xFFFF) {
        Fx224 *previous_head = g_battle_effect_pool + g_battle_effect_active_head;
        previous_head->prev = index;
    }
    prev = g_battle_effect_active_head;
    g_battle_effect_active_head = index;
    node->next = prev;
    if (g_battle_effect_active_tail == 0xFFFF) {
        g_battle_effect_active_tail = index;
    }
}

static __inline__ void unlink_effect(Fx224 *node)
{
    u16 index = node - g_battle_effect_pool;

    if (node->prev != 0xFFFF) {
        Fx224 *adjacent = g_battle_effect_pool + node->prev;
        adjacent->next = node->next;
    }
    if (node->next != 0xFFFF) {
        Fx224 *adjacent = g_battle_effect_pool + node->next;
        adjacent->prev = node->prev;
    }
    if (g_battle_effect_active_tail == index) {
        g_battle_effect_active_tail = node->prev;
    }
    if (g_battle_effect_active_head == index) {
        g_battle_effect_active_head = node->next;
    }
    node->kind = 0;
}

static __inline__ void offset_matching_effects(Fx224 *effect) {
    s32 index = g_battle_effect_active_head;
    Fx224 *node;
    effect->y = 0;
    effect->floor = 0;
    effect->speed = 0;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &g_battle_effect_pool[index];
        if (node != effect && node->group == effect->group) {
            node->floor -= D_801E5FF0[effect->kind];
            node->speed = 1;
        }
        index = node->next;
    } while (index != 0xFFFF);
}

void battle_effect_spawn(void *record, int kind, int value)
{
    Fx224 *node = take_free_effect();
    while (!node) {
        node = &g_battle_effect_pool[g_battle_effect_active_tail];
        unlink_effect(node);
        return_effect_to_free_list(node);
        node = take_free_effect();
    }
    node->kind = kind;
    node->group = (s32)record;
    node->unk10 = value;
    node->next = node->prev = 0xFFFF;
    prepend_effect(node);
    g_battle_effect_update_table[kind](0, node, node->unk22 + 2);
    node->state = 0x80;
    offset_matching_effects(node);
}
