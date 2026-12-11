void func_00046430(int unused0, int unused1, int index) {
    int offset = index * 0x24;

    *(unsigned short *)((unsigned char *)0x801951CC + offset) =
        *(unsigned short *)((unsigned char *)0x801951CC + offset) & 0xFFF9;
}
