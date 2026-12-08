#include "game/dispatch_ribbon.h"

extern void *resource_alloc_tree_scan(u32 bytes);
extern void *resource_free(void *pointer);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 resource_read_header_size(u32 key);
extern u32 func_0000ABE0(const u8 *buffer);
extern u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern u8 *g_cutscene_scene_manager;
typedef struct { s32 slot, x, y; } DispatchPoint;

static __inline__ s32 read_point_table(s32 group, s32 entry, DispatchPoint **output)
{
    u32 *table;
    u32 key;
    s32 size;
    table = resource_alloc_tree_scan(resource_read_header_size(0x1A8D7A6));
    resource_dma_read(table, 0x1A8D7A6);
    key = table[group];
    resource_free(table);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    key = table[entry];
    resource_free(table);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    size = func_0000ABE0((u8 *)table);
    *output = resource_alloc_tree_scan(size);
    boot_lzss_decompress((u8 *)*output, (const u8 *)table);
    resource_free(table);
    return size;
}

s32 func_002B58E0(float **point_x, float **point_y, s32 group, s32 entry)
{
    struct { float *x, *y; } outputs;
    DispatchPoint *points;
    s32 count, size;
    s32 index;
    outputs.x = *point_x;
    outputs.y = *point_y;
    size = read_point_table(group, entry, &points);
    count = size;
    count /= 12;
    for (index = 0; index < count; index++) {
        if (points[index].slot == -1) {
            outputs.x[index] = points[index].x;
            outputs.y[index] = points[index].y;
        } else {
            u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1AC0))[points[index].slot];
            if (record) {
                outputs.x[index] = *(s32 *)(record + 0x24);
                outputs.y[index] = *(s32 *)(record + 0x28);
            }
        }
    }
    resource_free(points);
    return count;
}
