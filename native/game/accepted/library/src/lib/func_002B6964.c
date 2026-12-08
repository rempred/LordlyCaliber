#include "game/dispatch_path.h"

extern void *resource_alloc_tree_scan(u32 bytes);
extern void *resource_free(void *pointer);
extern void *resource_dma_read(void *buffer, u32 key);
extern u32 resource_read_header_size(u32 key);
extern u32 func_0000ABE0(const u8 *buffer);
extern u32 boot_lzss_decompress(u8 *destination, const u8 *source);
extern u8 *g_cutscene_scene_manager;
extern void *resource_alloc(u32 bytes);
extern void memset_00023780(void *dest, s32 bytes);
typedef struct { s32 slot, x, y; } DispatchPoint;

static __inline__ u32 read_key(u32 key, s32 index)
{
    u32 *table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    key = table[index];
    resource_free(table);
    return key;
}

static __inline__ s32 read_point_table(s32 group, s32 entry, DispatchPoint **output)
{
    u32 *table;
    u32 key;
    s32 size;
    key = read_key(0x1A8D7A6, group);
    key = read_key(key, entry);
    table = resource_alloc_tree_scan(resource_read_header_size(key));
    resource_dma_read(table, key);
    size = func_0000ABE0((u8 *)table);
    *output = resource_alloc_tree_scan(size);
    boot_lzss_decompress((u8 *)*output, (const u8 *)table);
    resource_free(table);
    return size;
}

static __inline__ void release_paths(s32 slot)
{
    u8 *record;
    s32 range_start, range_end, i;
    if (slot == -1) { range_start = 0; range_end = 20; }
    else { range_start = slot; range_end = slot + 1; }
    for (i = range_start; i < range_end; i++) {
        record = ((u8 **)(g_cutscene_scene_manager + 0x1B38))[i];
        if (record) {
            resource_free(*(float **)(record + 0x68));
            resource_free(*(float **)(record + 0x6C));
            resource_free(record);
            ((u8 **)(g_cutscene_scene_manager + 0x1B38))[i] = 0;
        }
    }
}

void func_002B6964(s32 slot, s32 group, s32 entry, s32 percent, s32 selected)
{
    struct {float *x, *y;} outputs;
    DispatchPoint *points;
    u8 *record;
    s32 i, count;
    outputs.x = resource_alloc_tree_scan(80);
    outputs.y = resource_alloc_tree_scan(80);
    if (((u8 **)(g_cutscene_scene_manager + 0x1B38))[slot]) {
        release_paths(slot);
    }
    record = resource_alloc(0x70);
    ((u8 **)(g_cutscene_scene_manager + 0x1B38))[slot] = record;
    memset_00023780(record, 0x70);
    count = read_point_table(group, entry, &points);
    count /= 12;

    for (i = 0; i < count; i++) {
        if (points[i].slot == -1) {
            outputs.x[i] = points[i].x;
            outputs.y[i] = points[i].y;
        } else {
            u8 *record = ((u8 **)(g_cutscene_scene_manager + 0x1AC0))[points[i].slot];
            if (record) {
                outputs.x[i] = *(s32 *)(record + 0x24);
                outputs.y[i] = *(s32 *)(record + 0x28);
            }
        }
    }
    *(s16 *)(record + 0) = outputs.x[0];
    *(s16 *)(record + 2) = outputs.y[0];
    *(s16 *)(record + 4) = outputs.x[count - 1];
    *(s16 *)(record + 6) = outputs.y[count - 1];
    *(s32 *)(record + 0x60) = percent;
    *(s32 *)(record + 0x64) = selected;
    record[0x1D] = 1;
    func_002B669C(outputs.x, outputs.y, count, (DispatchPath *)record);
    resource_free(outputs.x);
    resource_free(outputs.y);
    resource_free(points);
}
