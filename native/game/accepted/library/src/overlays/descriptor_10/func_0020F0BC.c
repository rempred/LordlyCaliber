void bzero(void *p, int n);
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
void *func_00001330(unsigned int);
extern void *D_801D0824;
typedef struct {
    u16 next;
    u16 a;
    u16 b;
    u8 unk06[2];
    s32 c;
    u8 unk0C[0x78];
} Node20B;
extern Node20B *D_801D0708;
extern s16 g_battle_effect_free_head;
extern u16 g_battle_effect_active_head;
extern u16 g_battle_effect_active_tail;
extern Node20B *g_battle_effect_pool;
extern s32 D_801D0834;
void func_0020F0BC(void) {
    Node20B *n;
    s32 i;
    D_801D0834 = 16;
    n = func_00001330(0x8E0);
    D_801D0824 = n;
    g_battle_effect_pool = n;
    D_801D0708 = n + D_801D0834;
    for (i = 0; i < D_801D0834; i++) {
        n[i].c = 0;
        n[i].b = 0xFFFF;
        n[i].a = 0xFFFF;
    }
    for (i = 0; i < D_801D0834 - 1; i++) {
        g_battle_effect_pool[i].next = i + 1;
    }
    g_battle_effect_pool[i].next = 0xFFFF;
    bzero(D_801D0708, 0xA0);
    g_battle_effect_free_head = 0;
    g_battle_effect_active_tail = 0xFFFF;
    g_battle_effect_active_head = 0xFFFF;
}
