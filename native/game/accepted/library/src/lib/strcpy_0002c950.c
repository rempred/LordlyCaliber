unsigned char *strcpy_0002c950(unsigned char *destination, const unsigned char *source)
{
    unsigned char *out = destination;

    while (*source) {
        *out++ = *source++;
    }
    *out = 0;
    return destination;
}
