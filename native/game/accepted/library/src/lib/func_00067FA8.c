#include "game/ovl00_image.h"
#include "game/launch_config.h"

typedef union {
    Func0004ED60Launch record;
    /* The byte view preserves the unaligned eight-byte copy of the defaults. */
    struct { u8 bytes[8]; } raw;
} Func00067FA8Launch;

typedef struct {
    u16 bits;
} LaunchRequest;

extern Func00067FA8Launch D_8019A64C;
extern u16 D_8018F1A0;
extern void *D_8018FC14;
extern s8 D_80196AED;
extern u8 D_801976D9;

u32 resource_read_header_size(u32 resource);
void *resource_alloc(u32 size);
void *resource_dma_read(void *destination, u32 resource);
void *resource_free(void *pointer);
void func_0004ec10(void);

s32 func_00067fa8(void)
{
    Func00067FA8Launch launch;
    LaunchRequest *request = (LaunchRequest *)&D_8018F1A0;
    u32 selector;
    u32 request_flags;
    s32 environment;
    s32 terminal_class;
    u32 *table;
    u32 *group;

    selector = request->bits;
    launch.raw = D_8019A64C.raw;
    request_flags = ((volatile LaunchRequest *)request)->bits;
    D_8018FC14 = 0;
    selector &= 0x3FFF;
    if ((request_flags & 0x8000) == 0) {
        func_0004ed60(selector, &launch.record);
        environment = launch.record.environment;
        terminal_class = launch.record.terminal_class;
        if (environment >= -1) {
            if ((u32)(terminal_class - 4) < 2) {
                table = resource_alloc(resource_read_header_size(0x016B3D18));
                resource_dma_read(table, 0x016B3D18);
                group = resource_dma_read(0, table[environment]);
                resource_free(table);
                D_8018FC14 = func_80198B04(*group);
                resource_free(group);
            } else if (environment >= 0) {
                D_80196AED = environment;
                func_801988A8();
            } else {
                D_80196AED = func_80198360(D_801976D9) - 1;
                func_801988A8();
            }
        }
    } else {
        D_80196AED = func_80198360(D_801976D9) - 1;
        func_801988A8();
    }
    func_0004ec10();
    return 0;
}
