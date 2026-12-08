unsigned char *strcat(unsigned char *dest, unsigned char *src) {
    unsigned char *out = dest;

    while (*out != '\0') {
        out++;
    }
    while (*src != '\0') {
        *out++ = *src++;
    }
    *out = '\0';
    return dest;
}
