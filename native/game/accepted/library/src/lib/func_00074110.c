void func_00074110(void) {
    unsigned char *state = *(unsigned char **)0x8019780C;
    unsigned short depth = *(unsigned short *)(state + 0x1A) - 1;

    *(unsigned short *)(state + 0x1A) = depth;
    *(unsigned short *)state = ((unsigned short *)(state + 6))[depth];
}
