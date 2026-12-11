#include "common/types.h"
#include "game/boot_memory_copy.h"

typedef struct {
    u32 first, second;
} CopyPair;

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
    u32 word = (u32)destination;

    if (word & 7) {
        copy_bytes(out, in, count);
        return;
    }
    word = (u32)source;
    if (word & 7) {
        copy_bytes(out, in, count);
        return;
    }

    from = (const CopyPair *)in;
    to = (CopyPair *)out;
    word = count >> 3;
    end = from + word;
    while (from != end) {
        u32 first = from->first;
        u32 second = from->second;
        from++;
        to->first = first;
        to->second = second;
        to++;
    }

    word = count & 7;
    if (word) {
        copy_tail(word, (u8 *)to, (const u8 *)from);
    }
}
