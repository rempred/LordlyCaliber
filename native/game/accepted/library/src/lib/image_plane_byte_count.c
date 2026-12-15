/*
 * Compute the storage size of an image plane, including row padding.
 * Multiply the format's byte stride from func_00201E38 by the height.
 */
typedef signed int s32;
typedef unsigned int u32;

extern u32 func_00201E38(s32 format, u32 width);

s32 func_00201E08(s32 format, s32 width, s32 height)
{
    return (s32)func_00201E38(format, (u32)width) * height;
}
