void func_000ecabc(int index) {
    *(int *)0x8018F568 = 0;
    *(signed char *)0x8018F56C = 1;
    *(signed char *)0x8018F56D = 1;
    ((unsigned char *)0x8018F520)[(index + 2) / 4] |= 1 << (((index * 2) + 5) & 7);
    ((unsigned char *)0x8018F520)[(index + 3) / 4] |= 1 << (((index * 2) + 6) & 7);
}
