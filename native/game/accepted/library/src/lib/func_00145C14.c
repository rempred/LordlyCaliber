void func_00145C14(unsigned char *src, unsigned char *dst, int size) {
    int remaining = size - (size / 2);

    if (remaining > 0) {
        do {
            *dst++ = *src++;
            remaining--;
        } while (remaining > 0);
    }
}
