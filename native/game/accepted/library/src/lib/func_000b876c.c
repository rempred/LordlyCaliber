void func_000b876c(signed short x, signed short y, signed char enabled) {
    unsigned char *state = *(unsigned char **)0x80196AF8;

    *(signed char *)(state + 0x180) = enabled;
    if (enabled & 0xFF) {
        *(signed short *)(state + 0x17C) = x;
        *(signed short *)(state + 0x17E) = y;
    }
}
