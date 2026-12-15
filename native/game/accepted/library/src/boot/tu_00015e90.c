#include "common/audio_heap.h"
#include "common/types.h"

L4Heap D_800B1A70;

void func_0001fc50(L4Heap *hp, u8 *base, s32 len);
void *bump_alloc(void *file, s32 line, void *hp, s32 num, s32 size);

void func_00015f30(void *dest, u8 value, u32 length);

void func_00015e90(u8 *heap, s32 length) {
    func_00015f30(heap, 0, length);
    func_0001fc50(&D_800B1A70, heap, length);
}

void *func_00015edc(s32 size) {
    return bump_alloc(0, 0, &D_800B1A70, 1, size);
}

int func_00015f0c(void) {
    return D_800B1A70.current - D_800B1A70.base;
}

L4Heap *func_00015f24(void) {
    return &D_800B1A70;
}

void func_00015f30(void *dest, u8 value, u32 length) {
    u8 *write = dest;
    while (length--) {
        *write++ = value;
    }
}

void memmove(u8 *dest, const u8 *src, u32 length) {
    if (src < dest) {
        dest += length;
        src += length;
        while (length--) {
            *--dest = *--src;
        }
    } else {
        while (length--) {
            *dest++ = *src++;
        }
    }
}
