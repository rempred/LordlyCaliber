void func_00147FB8(int unused0, int index) {
    int offset = index * 4;
    int *entry = ((int **)0x801F0CB0)[index];
    unsigned char *flags = (unsigned char *)(offset + *(unsigned int *)0x801FDA3C);

    *entry |= 0x04000000;
    *flags |= 2;
}
