int func_002993C0(void *entry) {
    unsigned char *base = (unsigned char *)entry;
    int result = -1;

    if (*(unsigned short *)0x800E8100 & 0xC000) {
        result = 0 - (*(signed short *)(base + 0x18) != 0xFF);
    }
    return result;
}
