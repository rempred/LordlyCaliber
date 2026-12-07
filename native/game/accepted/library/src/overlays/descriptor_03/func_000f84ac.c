#include "game/ovl03_block.h"
#include "common/bcopy.h"

extern u32 func_000F8310(u8 *source, u32 size, void *destination);

static inline u32 read_size(const u8 *bytes)
{
    return ((u32)bytes[0] << 24) | (bytes[1] << 16) | (bytes[2] << 8) | bytes[3];
}

u32 func_000f84ac(void *destination, void *source)
{
    u8 *block = source;
    u32 size = read_size(block + 4);
    u32 result;

    if (size == 0) {
        size = read_size(block);
        bcopy(block + 8, destination, size);
        result = size;
    } else {
        result = func_000F8310((u8 *)source + 8, size, destination);
    }
    return result;
}
