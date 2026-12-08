void *func_000016C4(void *ptr);
extern void *g_battle_scene_context;
void D_801BE894(void);
void D_801C1D98(void);
void D_801C1A9C(void);
void D_801C234C(void);
void func_002AE510(void) {
    D_801BE894();
    D_801C1D98();
    D_801C1A9C();
    D_801C234C();
    func_000016C4(g_battle_scene_context);
    g_battle_scene_context = ((void *)0);
}
