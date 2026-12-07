#include "common/types.h"
void *func_0002dfb8(void *out, u32 key);
u32 func_0002def4(u32 key);
void *func_0002e138(u32 key);
void *resource_free(void *pointer);
extern s32 *D_80238A90;
extern const double D_80239378;

void func_002a3a74(s32 resource_index)
{
    if (!D_80238A90) {
        u32 *keys = func_0002dfb8(0, 0x019A856A);
        u32 key = keys[resource_index];
        resource_free(keys);
        if (func_0002def4(key)) {
            s32 *table = func_0002e138(key);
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
