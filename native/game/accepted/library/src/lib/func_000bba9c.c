int func_000bba9c(void *entry) {
    unsigned char *base = (unsigned char *)entry;
    int result = 1;

    if ((*(unsigned char *)(base + 0x11) == 0) ||
        (*(unsigned char *)(base + 0x33) & 4) ||
        (*(unsigned short *)(base + 0x18) == 0)) {
        result = 0;
    }
    return result;
}
