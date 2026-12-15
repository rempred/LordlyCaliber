/*
 * Round the image width up to the pixel group used by its format.
 * Texture loads use this width for tile bounds and line calculations.
 */
typedef signed int s32;
typedef unsigned int u32;

u32 func_00201E9C(s32 format, u32 width)
{
    u32 stride;

    if (format == 3) {
        stride = ((width + 3) >> 2) << 2;
    } else if (format == 2) {
        stride = ((width + 3) >> 2) << 2;
    } else if (format == 1) {
        stride = ((width + 7) >> 3) << 3;
    } else if (format != 0) {
        stride = ((width + 31) >> 5) << 5;
    } else {
        stride = ((width + 15) >> 4) << 4;
    }
    return stride;
}
