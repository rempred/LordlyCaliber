void func_001F0F6C(void *record) {
    unsigned char *state = *(unsigned char **)0x801CE8BC;
    int count = *(int *)(state + 0x56C0);

    *(int *)(state + 0x56C0) = count + 1;
    ((void **)(state + 0x52C0))[count] = record;
}
