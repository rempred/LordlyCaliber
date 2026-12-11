void func_002628E4(int value) {
    unsigned char *state = *(unsigned char **)0x80220FE8;

    (*(int (**)(int, void *))(state + 4))(value & 0xFFFF, state + 0x24);
}
