typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
extern u16 g_stage_clock_hour;
extern u8 g_stage_clock_minute;
extern u8 D_801F0E0C;
extern u8 D_801F0E0D;
s32 func_00139D74(void) {
    return g_stage_clock_hour * 60 + g_stage_clock_minute < D_801F0E0C * 60 + D_801F0E0D;
}
