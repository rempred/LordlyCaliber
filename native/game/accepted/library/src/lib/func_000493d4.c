typedef unsigned short u16;
typedef unsigned char u8;
extern void *resource_dma_read(void *, unsigned int);
extern void *resource_free(void *);

void func_000493d4(u16 *out_group, u16 *out_offset, u8 key)
{
    u16 *offsets = resource_dma_read(0, 0x01A8E7AE);
    u16 group = 0;
    u16 offset = 0;
    u16 *entries = offsets + offsets[0];
    u16 i, j;

    for (i = 0; entries[i] != 0xFFFF; ++i) {
        if (key == entries[i]) {
            for (j = 0; offsets[j] != 0xFFFF; ++j) {
                if (i < offsets[j] - offsets[0]) {
                    break;
                }
            }
            group = j - 1;
            offset = i - offsets[j];
            break;
        }
    }
    resource_free(offsets);
    *out_group = group;
    *out_offset = offset;
}
