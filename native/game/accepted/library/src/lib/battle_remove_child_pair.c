/*
 * Remove a primary battle child and its paired secondary scene node.
 * Clear both node words at +0x18 and both pointers in the roster row.
 */
typedef unsigned char u8;
typedef signed int s32;
void func_001F0F90(void *a);
void battle_scene_remove_secondary_node(void *actor);
void func_0021EB70(void **o, s32 k) {
    void **e = (void **)(k * 4 + (s32)o);
    func_001F0F90(e[0]);
    battle_scene_remove_secondary_node(e[3]);
    (*(s32 *)((u8 *)(e[0]) + (0x18))) = 0;
    (*(s32 *)((u8 *)(e[3]) + (0x18))) = 0;
    e[0] = ((void *)0);
    e[3] = ((void *)0);
}
