void func_000740e4(unsigned short value) {
    unsigned char *state = *(unsigned char **)0x8019780C;
    unsigned short depth = *(unsigned short *)(state + 0x1A);

    *(unsigned short *)(state + 0x1A) = depth + 1;
    ((unsigned short *)(state + 6))[depth] = *(unsigned short *)state;
    *(unsigned short *)state = value;
}
