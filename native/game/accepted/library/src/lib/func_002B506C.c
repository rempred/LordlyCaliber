#include "game/launch_config.h"

typedef struct {
    u8 tag, field1, format, size;
    u16 width, height;
} DispatchImage;

typedef struct { s16 words[3]; } LaunchPrefix;
extern LaunchPrefix D_80243CF8;
extern s8 D_8018F5A3[];
extern u16 D_8018F1A0;
extern u8 D_801936A7;
extern u8 *g_cutscene_dispatch_state;
extern void *D_801977CC;
extern void *cutscene_load_archive_entry(s32 id, s32 entry);
extern u32 func_00201E38(s32 format, u32 width);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *pointer);
#include "game/boot_memory_copy.h"
extern void memset_00023780(void *dst, s32 bytes);
extern void func_002836B0(s8 value);
extern void func_00202E44(u8 *output, u16 *palette, u32 format, u32 size,
                          u8 *input, u8 *source_palette, u32 source_format, u32 source_size,
                          u32 width, u32 height);

void func_002B506C(void)
{
    union {
        Func0004ED60Launch launch;
        LaunchPrefix prefix;
        u8 frame[16];
    } state;
    DispatchImage *original, *copy;
    s16 entry;
    s16 field_value;
    s32 value;
    u16 width, height;
    u8 *input;
    state.prefix = D_80243CF8;
    func_0004ed60(D_8018F1A0 & 0x3FFF, &state.launch);
    field_value = state.launch.field_4;
    value = field_value;
    entry = value;
    if (entry < 0) entry = D_801936A7;
    original = cutscene_load_archive_entry(0x018BD022, D_8018F5A3[entry * 9] - 4);
    copy = resource_alloc((s16)func_00201E38(2, original->width) * (s16)original->height + 8);
    memcpy_aligned(copy, original, 8);
    copy->size = 2;
    copy->format = 0;
    input = (u8 *)(original + 1);
    func_00202E44((u8 *)(copy + 1), 0, 0, 2, input,
                  input + func_00201E38(original->size, original->width) * original->height,
                  original->format, original->size, original->width, original->height);
    resource_free(original);
    field_value = copy->width;
    width = field_value;
    height = copy->height;
    g_cutscene_dispatch_state = resource_alloc(0x848);
    memset_00023780(g_cutscene_dispatch_state, 0x848);
    *(float *)(g_cutscene_dispatch_state + 0x818) = 1.0f;
    *(float *)(g_cutscene_dispatch_state + 0x81C) = 1.0f;
    *(u16 *)(g_cutscene_dispatch_state + 0x834) = width;
    *(u16 *)(g_cutscene_dispatch_state + 0x836) = height;
    *(DispatchImage **)(g_cutscene_dispatch_state + 0x4C) = copy;
    copy->tag = '7';
    func_002836B0(0);
    resource_free(D_801977CC);
}
