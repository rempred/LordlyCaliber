/*
 * Convert a packed RGBA16 pixel to a byte mask of 0 or 0xFF.
 * Any nonzero RGB component or a set alpha bit produces 0xFF.
 */
int func_0020236C(int pixel)
{
    unsigned int expanded = ((pixel & 0xF800u) << 16) | ((pixel & 0x07C0u) << 13) |
                            ((pixel & 0x003Eu) << 10) | (pixel & 1);

    return expanded != 0 ? 0xFF : 0;
}
