#include "common/types.h"

void *boot_byte_copy_aligned_leaf(void *destination, const void *source, u32 bytes)
{
    u8 *write;
    const u8 *read;
    u32 words;

    if (bytes != 0) {
        write = destination;
        read = source;
        if (((u32)read - (u32)write) & 3) {
            while (bytes-- != 0) {
                *write++ = *read++;
            }
        } else {
            if ((u32)write & 1) {
                *write++ = *read++;
                bytes--;
            }
            if (bytes >= 2 && ((u32)write & 2)) {
                *(u16 *)write = *(const u16 *)read;
                write += 2;
                read += 2;
                bytes -= 2;
            }
            words = bytes >> 2;
            while (words-- != 0) {
                *(u32 *)write = *(const u32 *)read;
                write += 4;
                read += 4;
            }
            if (bytes & 2) {
                *(u16 *)write = *(const u16 *)read;
                write += 2;
                read += 2;
            }
            if (bytes & 1) {
                *write = *read;
            }
        }
    }
    return destination;
}

void *boot_byte_fill_aligned_leaf(void *destination, int value, u32 bytes)
{
    u8 *write;
    u32 words;

    if (bytes != 0) {
        value &= 0xff;
        value |= value << 8;
        value |= value << 16;
        write = destination;
        if ((u32)write & 1) {
            *write++ = value;
            bytes--;
        }
        if (bytes >= 2 && ((u32)write & 2)) {
            *(u16 *)write = value;
            write += 2;
            bytes -= 2;
        }
        words = bytes >> 2;
        while (words-- != 0) {
            *(u32 *)write = value;
            write += 4;
        }
        if (bytes & 2) {
            *(u16 *)write = value;
            write += 2;
        }
        if (bytes & 1) {
            *write = value;
        }
    }
    return destination;
}
