typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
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
void func_002265CC(Fx224 *o) {
    u16 idx = o - g_battle_effect_pool;
    u16 prev;
    if (g_battle_effect_active_head != 0xFFFF) {
        Fx224 *q = g_battle_effect_pool + g_battle_effect_active_head;
        q->prev = idx;
    }
    prev = g_battle_effect_active_head;
    g_battle_effect_active_head = idx;
    o->next = prev;
    if (g_battle_effect_active_tail == 0xFFFF) {
        g_battle_effect_active_tail = idx;
    }
}
