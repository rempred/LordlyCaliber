#include "common/types.h"
#include "game/boot_memory_copy.h"

typedef struct {
    u32 first, second;
} CopyPair;

void memcpy_bytewise(unsigned char *destination, unsigned char *source, unsigned int length)
{
    unsigned char *end;

    end = source + length;
    while (source != end) {
        *destination++ = *source++;
    }
}

static inline void copy_bytes(u8 *destination, const u8 *source, u32 count)
{
    const u8 *end = source + count;
    while (source != end) {
        *destination++ = *source++;
    }
}

static inline void copy_tail(u32 bytes, u8 *output, const u8 *first)
{
    const u8 *read;
    const u8 *last;
    u8 *write;

    read = first;
    last = first + bytes;
    write = output;

    while (read != last) {
        *write++ = *read++;
    }
}

void memcpy_aligned(void *destination, const void *source, u32 count)
{
    const CopyPair *end;
    const u8 *in = source;
    u8 *out = destination;
    CopyPair *to;
    const CopyPair *from;
    u32 alignment_or_count = (u32)destination;

    if (alignment_or_count & (sizeof(CopyPair) - 1)) {
        copy_bytes(out, in, count);
        return;
    }
    alignment_or_count = (u32)source;
    if (alignment_or_count & (sizeof(CopyPair) - 1)) {
        copy_bytes(out, in, count);
        return;
    }

    from = (const CopyPair *)in;
    to = (CopyPair *)out;
    alignment_or_count = count / sizeof(CopyPair);
    end = from + alignment_or_count;
    while (from != end) {
        u32 first = from->first;
        u32 second = from->second;
        from++;
        to->first = first;
        to->second = second;
        to++;
    }

    alignment_or_count = count % sizeof(CopyPair);
    if (alignment_or_count) {
        copy_tail(alignment_or_count, (u8 *)to, (const u8 *)from);
    }
}
