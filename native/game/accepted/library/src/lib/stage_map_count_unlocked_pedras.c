/*
 * Count the Pedras enabled by event flags 5 through 10.
 * The viewer uses this count to wrap selection and show navigation arrows.
 */
typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
s32 event_flag_test(s16 k);
u8 func_0017A428(void) {
    u8 n = 0;
    s32 i;
    for (i = 0; i < 6; i++) {
        if (event_flag_test(i + 5) != 0) {
            n++;
        }
    }
    return n;
}
