typedef unsigned char u8;
extern u8 *g_cutscene_scene_manager;
void *func_000016C4(void *p);
void func_002AC11C(void) {
    func_000016C4((*(void * *)((u8 *)(g_cutscene_scene_manager) + (0x19F0))));
    (*(void * *)((u8 *)(g_cutscene_scene_manager) + (0x19F0))) = ((void *)0);
}
