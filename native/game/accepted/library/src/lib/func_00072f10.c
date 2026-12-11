void func_00072f10(unsigned short value) {
    unsigned char *state = *(unsigned char **)0x801951AC;
    unsigned short depth = *(unsigned short *)(state + 0x1A);

    *(unsigned short *)(state + 0x1A) = depth + 1;
    ((unsigned short *)(state + 6))[depth] = *(unsigned short *)state;
    *(unsigned short *)state = value;
}
