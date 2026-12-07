#include "game/combat_draw.h"
#include "common/types.h"

typedef struct {
    s32 x0, y0, x1, y1;
} Rect23;
typedef struct {
    u16 x, y;
    u8 vertical, tile, count, reserved;
} TileRun;
typedef struct {
    u8 magic[2], format, size;
    u16 width, height;
} ImageHeader;

extern TileRun D_801F0170[];
extern Rect23 D_801F00F0[], D_801F01C0, D_801F01B0;
void *resource_alloc(u32);
void *resource_free(void *);
void bzero(void *, s32);
void *func_0023D090(s32);
void func_00241494(u8 *, s32, s32, u8 *, Rect23);
void func_0023E744(Rect23, Rect23, u8 *, u8 *);

static inline void draw_run(ImageHeader *destination, u8 *source, TileRun *table, s32 index)
{
    s32 repeat;
    s32 x = table[index].x, y = table[index].y;
    for (repeat = 0; repeat < table[index].count; repeat++) {
        s32 tile = table[index].tile;
        func_00241494((u8 *)destination, x, y, source, D_801F00F0[tile]);
        if (table[index].vertical)
            y += D_801F00F0[tile].y1 - D_801F00F0[tile].y0;
        else
            x += D_801F00F0[tile].x1 - D_801F00F0[tile].x0;
    }
}

void func_0023E9E0(u8 **image)
{
    u8 *source;
    ImageHeader *destination;
    s32 index;
    destination = resource_alloc(func_00201E08(2, 280, 60) + 8);
    bzero(destination, func_00201E08(2, 280, 60) + 8);
    destination->magic[0] = '6';
    destination->magic[1] = '4';
    destination->format = 0;
    destination->size = 2;
    destination->width = 280;
    destination->height = 60;
    *image = (u8 *)destination;
    source = func_0023D090(0x36A9A0);
    destination = (ImageHeader *)*image;
    for (index = 0; index < 8; index++)
        draw_run(destination, source, D_801F0170, index);
    func_0023E744(D_801F01C0, D_801F01B0, (u8 *)destination, source);
    resource_free(source);
}
