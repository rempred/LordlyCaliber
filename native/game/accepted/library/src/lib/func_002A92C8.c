typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
extern u8 *g_cutscene_scene_manager;
s32 func_002A92C8(void) {
    s16 v = (*(s16 *)((u8 *)((*(u8 * *)((u8 *)(g_cutscene_scene_manager) + (0x19F0)))) + (0x48)));
    s32 r = 0;
    if (v != 0) {
        r = v;
    }
    return r;
}
