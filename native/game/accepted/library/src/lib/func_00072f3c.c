void func_00072f3c(void) {
    unsigned char *state = *(unsigned char **)0x801951AC;
    unsigned short depth = *(unsigned short *)(state + 0x1A) - 1;

    *(unsigned short *)(state + 0x1A) = depth;
    *(unsigned short *)state = ((unsigned short *)(state + 6))[depth];
}
