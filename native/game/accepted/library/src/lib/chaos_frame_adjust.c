typedef signed char s8;
typedef unsigned char u8;
typedef signed short s16;
extern u8 g_chaos_frame;
void chaos_frame_adjust(s8 delta) {
    u8 *p = &g_chaos_frame;
    s16 v = *p;
    v += delta;
    if (v < 0) {
        *p = 0;
    } else if (v > 100) {
        *p = 100;
    } else {
        *p = v;
    }
}
