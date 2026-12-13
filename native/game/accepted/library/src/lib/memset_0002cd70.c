void *func_0002CD70(void *destination, int value, unsigned int count)
{
    unsigned char *out = destination;

    while (count--) {
        *out++ = value;
    }
    return destination;
}
