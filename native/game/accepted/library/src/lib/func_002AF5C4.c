typedef unsigned char u8;
void *func_000016C4(void *ptr);
extern u8 *g_cutscene_scene_manager;
void func_002AF5C4(void) {
    func_000016C4((*(void * *)((u8 *)(g_cutscene_scene_manager) + (0x19B4))));
    (*(void * *)((u8 *)(g_cutscene_scene_manager) + (0x19B4))) = ((void *)0);
}
