typedef unsigned char u8;
typedef signed int s32;
extern u8 *g_cutscene_scene_manager;
inline void func_002A8EDC(u8 a, u8 b) {
    u8 *ctx = g_cutscene_scene_manager;
    u8 *pa = (*(u8 * *)((u8 *)(ctx + a * 4) + (0x18)));
    u8 *pb = (*(u8 * *)((u8 *)(ctx + b * 4) + (0x18)));
    (*(u8 * *)((u8 *)(ctx + a * 4) + (0x18))) = pb;
    (*(u8 * *)((u8 *)(ctx + b * 4) + (0x18))) = pa;
    if (pa != ((void *)0)) {
        (*(s32 *)((u8 *)(pa) + (0xE4))) = b;
    }
    if (pb != ((void *)0)) {
        (*(s32 *)((u8 *)(pb) + (0xE4))) = a;
    }
}
