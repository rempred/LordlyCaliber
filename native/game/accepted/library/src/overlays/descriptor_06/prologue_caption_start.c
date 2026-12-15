/*
 * Start the prologue caption selected from D_801B3DE0.
 * Set the CardText line to 0xFF and clear the delay and text length.
 */
typedef unsigned char u8;
typedef signed short s16;
typedef signed int s32;
typedef struct {
    s16 h0;
    u8 unk02[2];
    s32 w4;
    u8 unk08[4];
    s32 wC;
    u8 unk10[0x74];
    const char *x84;
    u8 x88;
    u8 x89;
    u8 x8A;
    u8 x8B;
} Widget3390;
extern Widget3390 *D_801B3390;
extern const char *const D_801B3DE0[];
void func_000fb7dc(s32 i) {
    D_801B3390->x88 = 1;
    D_801B3390->x89 = 0xFF;
    D_801B3390->x84 = ((const char **)D_801B3DE0)[i];
    D_801B3390->x8B = 0;
    D_801B3390->x8A = 0;
}
