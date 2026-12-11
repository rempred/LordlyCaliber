void func_0005a030(void *state) {
    unsigned char *base = (unsigned char *)state;
    float duration = (float)*(unsigned short *)(base + 0x1E);

    *(float *)(base + 0x5C) = (float)*(int *)(base + 0x2C);
    *(float *)(base + 0x60) = (float)*(int *)(base + 0x30);
    *(float *)(base + 0x64) = (float)*(int *)(base + 0x34);
    *(float *)(base + 0x68) = (float)*(int *)(base + 0x38);
    *(float *)(base + 0x6C) = (float)(*(int *)(base + 0x3C) - *(int *)(base + 0x2C)) / duration;
    *(float *)(base + 0x70) = (float)(*(int *)(base + 0x40) - *(int *)(base + 0x30)) / duration;
    *(float *)(base + 0x74) = (float)(*(int *)(base + 0x44) - *(int *)(base + 0x34)) / duration;
    *(float *)(base + 0x78) = (float)(*(int *)(base + 0x48) - *(int *)(base + 0x38)) / duration;
}
