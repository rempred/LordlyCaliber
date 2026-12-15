/*
 * Test whether a battle pose selector is in the idle set.
 * Accept signed halfwords below 5 and selectors 50 through 54.
 */
typedef signed short s16;
typedef unsigned short u16;
typedef signed int s32;
s32 func_002183D8(s32 k) {
    s32 r = 0;
    if ((s16)k < 5 || (u16)(k - 50) < 5) {
        r = 1;
    }
    return r;
}
