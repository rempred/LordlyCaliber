typedef unsigned char u8;

extern u8 g_high_res_mode;
extern u8 D_80187021;

void func_00042c5c(int value)
{
    u8 selected = value;
    if (g_high_res_mode != selected) {
        D_80187021 = (unsigned int)value + 1;
    }
    g_high_res_mode = selected;
}
