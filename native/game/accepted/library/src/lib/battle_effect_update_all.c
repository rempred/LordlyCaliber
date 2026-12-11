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

typedef void BattleEffectUpdate(u16, void *, void *);
extern BattleEffectUpdate *g_battle_effect_update_table[];

static __inline__ void return_effect_to_free_list(Fx224 *node) {
    /* Retail clears kind again when the unlinked node enters the free list. */
    ((volatile Fx224 *)node)->kind = 0;
    node->link = g_battle_effect_free_head;
    g_battle_effect_free_head = node - g_battle_effect_pool;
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

static __inline__ void advance_effect_positions(void) {
    s32 index = g_battle_effect_active_head;
    Fx224 *node;
    if (index == 0xFFFF) {
        return;
    }
    do {
        node = &g_battle_effect_pool[index];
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

void battle_effect_update_all(void)
{
    s32 index = g_battle_effect_active_tail;
    while (index != 0xFFFF) {
        Fx224 *node = &g_battle_effect_pool[index];
        if (node->kind != 0) {
            if ((u16)node->state < 0x80) {
                if ((u16)node->state == 1) {
                    unlink_effect(node);
                    return_effect_to_free_list(node);
                }
            } else {
                g_battle_effect_update_table[node->kind](node->state, node, node->unk22 + 2);
            }
        }
        index = node->prev;
    }
    advance_effect_positions();
}
