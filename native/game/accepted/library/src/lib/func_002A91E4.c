void func_002A91E4(float targetX, float targetY, float targetZ, float targetW, int steps) {
    unsigned char *state = *(unsigned char **)(*(unsigned char **)0x8022A974 + 0x19F0);
    float divisor = (float)steps;

    *(signed short *)(state + 0x48) = (signed short)steps;
    *(float *)(state + 0xC) = (targetX - *(float *)(state + 0x30)) / divisor;
    *(float *)(state + 0x10) = (targetY - *(float *)(state + 0x34)) / divisor;
    *(float *)(state + 0) = (targetZ - *(float *)(state + 0x24)) / divisor;
    *(float *)(state + 4) = (targetW - *(float *)(state + 0x28)) / divisor;
}
