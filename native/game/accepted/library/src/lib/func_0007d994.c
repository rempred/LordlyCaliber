int func_0007d994(int index) {
    int slot = (index & 0xFF) - 1;

    return (((unsigned char *)0x80196A86)[slot / 4] >> ((slot & 3) * 2)) & 3;
}
