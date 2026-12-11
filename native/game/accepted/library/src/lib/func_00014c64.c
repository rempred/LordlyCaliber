void *func_00014c64(void *state, unsigned char *cursor) {
    unsigned char *base = (unsigned char *)state;
    float scaled = (float)((double)(float)*cursor * *(double *)0x800AE4E0);

    *(float *)(base + 0x6C) = scaled;
    *(float *)(base + 0x24) = *(float *)(base + 0x70) * scaled;
    return cursor + 1;
}
