typedef unsigned char u8;

extern u8 D_80187020;
extern u8 D_80187021;

void func_00042c5c(int value)
{
    u8 selected = value;
    if (D_80187020 != selected) {
        D_80187021 = (unsigned int)value + 1;
    }
    D_80187020 = selected;
}
