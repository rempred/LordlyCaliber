typedef unsigned char u8;
typedef signed int s32;
typedef unsigned int u32;

extern void *g_battle_scene_context;

void *func_800712C4(void *pointer);
void func_80093380(void *pointer, s32 size);

void func_001F34B0(void)
{
    u32 index;
    s32 offset;

    index = 0;
    offset = 0;
    do {
        func_800712C4(*(void **)((u8 *)g_battle_scene_context + offset));
        index++;
        offset += 0xC;
    } while (index < 0x10);

    index = 0;
    do {
        func_800712C4(*(void **)((u8 *)g_battle_scene_context + 0x180 + index * 4));
        index++;
    } while (index < 0xA);

    func_80093380(g_battle_scene_context, 0xC0);
}
