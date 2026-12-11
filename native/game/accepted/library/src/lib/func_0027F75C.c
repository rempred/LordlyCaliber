void func_0027F75C(void *entry) {
    unsigned char *base = (unsigned char *)entry;
    unsigned short prev;

    **(int **)(base + 0x18) = 0;
    prev = *(unsigned short *)(base + 0x1E);
    *(signed short *)(base + 0x1C) = 0;
    *(unsigned short *)(base + 0x1E) = prev ^ prev;
}
