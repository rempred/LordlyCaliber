char *strncpy(char *destination, const char *source, unsigned int count)
{
    char *out = destination;

    while (*source && count--) {
        *out++ = *source++;
    }
    *out = 0;
    return destination;
}
