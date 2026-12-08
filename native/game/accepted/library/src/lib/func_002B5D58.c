typedef unsigned char u8;
typedef signed int s32;
extern u8 *g_cutscene_scene_manager;
s32 func_002B5D58(void) {
    s32 *p = (*(s32 * *)((u8 *)(g_cutscene_scene_manager) + (0x1A44)));
    if (p != ((void *)0)) {
        return p[0] <= p[1];
    }
    return 0;
}
