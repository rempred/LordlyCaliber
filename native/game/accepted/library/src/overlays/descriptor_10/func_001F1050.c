typedef unsigned char u8;
typedef signed int s32;
typedef struct {
    u8 unk0000[0x1C0];
    s32 strategy;
    u8 unk01C4[0x5020];
    void *listB[0x36];
    s32 nB;
    s32 listA[0x100];
    s32 nA;
} Ctx1F;
extern Ctx1F *g_battle_scene_context;
void func_001F1050(void *v) {
    s32 i;
    for (i = 0; i < g_battle_scene_context->nB; i++) {
        if (g_battle_scene_context->listB[i] == v) {
            bcopy(&g_battle_scene_context->listB[i + 1], &g_battle_scene_context->listB[i], (g_battle_scene_context->nB - i - 1) * 4);
            g_battle_scene_context->nB--;
            g_battle_scene_context->listB[g_battle_scene_context->nB] = 0;
            return;
        }
    }
}
