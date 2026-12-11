void func_00018dd4(int *node) {
    unsigned char *pool = *(unsigned char **)0x800A9E54;

    *(void **)node = *(void **)(pool + 0x2C);
    *(void **)(pool + 0x2C) = node;
}
