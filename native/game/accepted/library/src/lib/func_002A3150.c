typedef unsigned char u8;
typedef signed int s32;
u8 *cutscene_resolve_pose_program_table(s32 a, s32 b);
u8 *func_002A3150(s32 a, s32 i, s32 b) {
    u8 *p = cutscene_resolve_pose_program_table(a, b);
    if (p != ((void *)0)) {
        return (u8 *)(((s32 *)p)[i] + (s32)p);
    }
    return ((void *)0);
}
