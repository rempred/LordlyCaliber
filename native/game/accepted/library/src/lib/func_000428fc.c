typedef unsigned char u8;
typedef unsigned short u16;
typedef signed int s32;
void bzero(void *p, s32 n);
/* The clock starts with its 16-bit hour field. */
extern u16 D_80196A2C_hours;
extern u8 g_stage_clock_minute, D_80196A2F;
extern u8 g_calendar_date[];
extern u8 D_80196A28[];
extern u8 D_80196A32;
extern u8 D_80196A33;
extern u8 D_80196A36;
extern u16 D_80193678;
extern u8 D_8019367A;
extern u8 D_8019367B;
extern u8 D_801936A7;
extern u8 g_chaos_frame;
extern u8 D_801936AA;
extern u8 D_801936AC;
extern u8 D_801936AD;
extern u8 D_80196AA4;
extern u8 D_80197810[];
void *func_0002CD70(void *destination, int value, unsigned int count);
void calendar_reset_play_time(void *p);
void event_flag_set(int flag, int value);

void func_000428fc(void) {
    calendar_reset_play_time(D_80196A28);
    *(u16 *)g_calendar_date = 0xFB;
    D_80196A36 = 0;
    D_80196A32 = 4;
    D_80196A33 = 1;
    D_80196A2C_hours = 6;
    g_stage_clock_minute = 0;
    D_80196A2F = 0;
    bzero(&D_80193678, 0x3A);
    D_801936AA = 7;
    g_chaos_frame = 0x32;
    D_80193678 = 0xF9;
    D_801936A7 = 0;
    D_8019367A = 1;
    D_8019367B = 1;
    D_801936AD = 4;
    D_801936AC = 2;
    D_80196AA4 = 2;
    func_0002CD70(D_80197810, 0xFF, 0x2D6);
    event_flag_set(0x19, 1);
    D_80196A2C_hours = 7;
}
