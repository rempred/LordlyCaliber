int func_00100298(void) {
    unsigned char *state = *(unsigned char **)0x801B3E20;
    int result = 0;

    if ((*(unsigned short *)(state + 0x444) != 0) &&
        (*(unsigned short *)(state + 0x460) != 0)) {
        result = *(unsigned short *)(state + 0x47C) != 0;
    }
    return result;
}
