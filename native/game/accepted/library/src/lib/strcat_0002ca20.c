unsigned char *strcat_0002ca20(unsigned char *destination, const unsigned char *source)
{
    unsigned char *out = destination;

    while (*out) {
        out++;
    }
    while (*source) {
        *out++ = *source++;
    }
    *out = 0;
    return destination;
}
