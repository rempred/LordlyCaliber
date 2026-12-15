/*
 * Compute the padded byte stride of an image row from its pixel format.
 * Format 3 uses 16 bytes per four pixels and format 2 uses eight.
 */
typedef signed int s32;
typedef unsigned int u32;

u32 func_00201E38(s32 format, u32 width)
{
    u32 stride;

    if (format == 3) {
        stride = ((width + 3) >> 2) << 4;
    } else if (format == 2) {
        stride = ((width + 3) >> 2) << 3;
    } else if (format == 1) {
        stride = ((width + 7) >> 3) << 3;
    } else if (format != 0) {
        stride = ((width + 31) >> 5) << 3;
    } else {
        stride = ((width + 15) >> 4) << 3;
    }
    return stride;
}
