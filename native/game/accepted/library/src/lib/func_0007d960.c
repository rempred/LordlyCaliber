int func_0007d960(int index) {
    int bitIndex = (index & 0xFF) - 1;

    return (((unsigned char *)0x80196A81)[bitIndex / 8] >> (bitIndex & 7)) & 1;
}
