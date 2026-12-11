void func_000ecb58(int index) {
    ((unsigned char *)0x8018F520)[(index + 2) / 4] &= ~(1 << (((index * 2) + 5) & 7));
    ((unsigned char *)0x8018F520)[(index + 3) / 4] &= ~(1 << (((index * 2) + 6) & 7));
}
