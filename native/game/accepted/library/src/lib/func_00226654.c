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

void func_00226654(Fx224 *node)
{
    unlink_effect(node);
}
