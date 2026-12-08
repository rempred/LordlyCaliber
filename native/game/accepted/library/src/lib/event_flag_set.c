typedef unsigned char u8;
typedef signed int s32;
extern u8 g_event_flags[];
void event_flag_set(s32 flag, s32 value) {
    if (value == 1) {
        g_event_flags[flag / 8] |= 1 << (flag % 8);
    } else {
        g_event_flags[flag / 8] &= ~(1 << (flag % 8));
    }
}
