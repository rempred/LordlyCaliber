typedef unsigned char u8;
void *func_000016C4(void *ptr);
extern u8 *g_cutscene_scene_manager;
extern u8 D_8018FC19;
void func_002AF854(void) {
    if (D_8018FC19 == 0) {
        func_000016C4((*(void * *)((u8 *)(g_cutscene_scene_manager) + (0x1C54))));
    }
}
