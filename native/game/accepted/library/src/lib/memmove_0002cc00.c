void *memmove_0002cc00(void *destination, const void *source, unsigned int count)
{
    /* Use 32-bit addresses so the reverse loop can step past the first byte. */
    unsigned int out = (unsigned int)destination;
    unsigned int in = (unsigned int)source;

    if (destination == source) {
        return destination;
    }
    if (out < in) {
        while (count--) {
            *(unsigned char *)out++ = *(const unsigned char *)in++;
        }
    } else {
        out += count - 1;
        in += count - 1;
        while (count--) {
            *(unsigned char *)out-- = *(const unsigned char *)in--;
        }
    }
    return destination;
}
