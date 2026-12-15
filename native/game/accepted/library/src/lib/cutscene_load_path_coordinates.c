/*
 * Cache the cutscene path table in D_80238A90 on first use.
 * Convert coordinates in place with integer division by 1000, then add 0.01.
 */
#include "common/types.h"
void *resource_dma_read(void *out, u32 key);
u32 resource_read_header_size(u32 key);
void *resource_load_decompressed(u32 key);
void *resource_free(void *pointer);
extern s32 *D_80238A90;
extern const double D_80239378;

void func_002a3a74(s32 resource_index)
{
    if (!D_80238A90) {
        u32 *keys = resource_dma_read(0, 0x019A856A);
        u32 key = keys[resource_index];
        resource_free(keys);
        if (resource_read_header_size(key)) {
            s32 *table = resource_load_decompressed(key);
            s32 count = table[1];
            s32 i;
            float *coordinates;
            s32 *values;
            D_80238A90 = table;
            values = table + table[2];
            coordinates = (float *)values;
            for (i = 0; i < count; i++)
            {
                float coordinate = (float)(*values / 1000) + D_80239378;
                *coordinates++ = coordinate;
                values++;
            }
        }
    }
}
