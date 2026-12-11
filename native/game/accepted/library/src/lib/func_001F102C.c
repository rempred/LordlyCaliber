void func_001F102C(void *record) {
    unsigned char *state = *(unsigned char **)0x801CE8BC;
    int count = *(int *)(state + 0x52BC);

    *(int *)(state + 0x52BC) = count + 1;
    ((void **)(state + 0x51E4))[count] = record;
}
