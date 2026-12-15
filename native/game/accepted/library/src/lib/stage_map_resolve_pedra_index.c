/*
 * Map a zero-based position in the unlocked Pedra list to its model index.
 * Scan flags 5 through 10 in order and return 6 if the position is absent.
 */
typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
s32 event_flag_test(s16 k);
s32 func_0017A488(u8 m) {
    u8 n = 0;
    s32 i;
    for (i = 0; i < 6; i++) {
        if (event_flag_test(i + 5) != 0) {
            if (n == m) {
                break;
            }
            n++;
        }
    }
    return i;
}
