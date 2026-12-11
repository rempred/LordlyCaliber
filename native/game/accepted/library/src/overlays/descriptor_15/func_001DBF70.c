#include "game/descriptor_15_archive.h"
#include "common/bcopy.h"

void *resource_alloc(u32 bytes);
u32 func_0000ABE0(const u8 *source);
u32 boot_lzss_decompress(u8 *destination, const u8 *source);

void *func_001DBF70(u32 index)
{
    u8 *result = 0;
    Descriptor15Archive *archive = D_801B8BE0;
    u32 offset;
    u32 bytes;
    u8 *source;
    u8 *decoded;

    index--;
    if (archive->signature == 0x4D583300 && index < archive->count) {
        void *directory = archive + 1;
        if (archive->flags & 2) {
            u16 *entry = directory;
            u32 start, end;
            start = entry[index];
            end = entry[index + 1];
            bytes = end - start;
            offset = start;
        } else {
            u32 *entry = directory;
            u32 start, end;
            /* KMC barrier: keeps the range start live through the length calculation. */
            do {
                start = entry[index];
                end = entry[index + 1];
                bytes = end - start;
                offset = start;
            } while (0);
        }
        source = (u8 *)archive + offset;
        if (archive->flags & 1) {
            decoded = resource_alloc(func_0000ABE0(source));
            boot_lzss_decompress(decoded, source);
            result = decoded;
        } else {
            decoded = resource_alloc(bytes);
            memcpy(source, decoded, bytes);
            result = decoded;
        }
    }
    return result;
}
