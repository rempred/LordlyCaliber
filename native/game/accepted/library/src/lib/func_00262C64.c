void func_00262C64(signed short count, signed short command) {
    unsigned char *state = *(unsigned char **)0x80220FE8;

    *(signed short *)(state + 0x1A) = count;
    *(signed short *)(state + 0x18) = command;
    *(signed short *)(state + 8) = 1;
}
