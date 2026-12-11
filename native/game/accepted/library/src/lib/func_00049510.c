typedef unsigned char u8;
typedef signed int s32;
extern u8 D_801936B0[];
extern u8 D_80196AEC;
extern u8 D_801936E0;
extern u8 D_801951A0;
extern u8 D_80197AFC;
extern u8 D_80197AE6;
extern s32 D_801971E8;
extern u8 D_801969B4;
extern s32 D_80193674;
extern void bzero(void *, s32);
void func_00049510(void) {
    D_80196AEC = 0;
    D_801936E0 = 0;
    D_801951A0 = 0;
    D_80197AFC = 0;
    D_80197AE6 = 0;
    D_801971E8 = 0;
    D_801969B4 = 0;
    D_80193674 = 0;
    bzero(&D_801936B0[2], 5);
}
