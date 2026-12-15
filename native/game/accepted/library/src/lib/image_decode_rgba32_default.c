/*
 * Decode an image frame to RGBA32 without optional color filters.
 * Pass the palette and output byte pointer through to func_002043E0.
 */
#include "common/types.h"

extern void *func_002043E0(void *input, u32 index, u16 *table, u8 *value_out, u32 options);

void *func_002043C4(void *input, u32 index, u16 *table, u8 *value_out)
{
    return func_002043E0(input, index, table, value_out, 0);
}
