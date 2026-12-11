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
extern u16 g_battle_effect_free_head;
extern Fx224 *g_battle_effect_pool;
Fx224 *func_0022653C(void) {
    Fx224 *o = ((void *)0);
    if (g_battle_effect_free_head != 0xFFFF) {
        o = &g_battle_effect_pool[g_battle_effect_free_head];
        o->kind = 0;
        g_battle_effect_free_head = o->link;
    }
    return o;
}
