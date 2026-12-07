typedef unsigned char u8;
typedef unsigned short u16;
extern struct { u8 pad[4]; u16 state; } *D_800C4BBC;
extern u8 D_8018FC19;

int func_0004eb64(void)
{
    if (D_800C4BBC->state == 2 && !D_8018FC19) {
        return 1;
    }
    return 0;
}
