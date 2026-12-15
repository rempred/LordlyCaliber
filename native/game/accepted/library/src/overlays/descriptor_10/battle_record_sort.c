/*
 * Sort battle records with a caller-supplied comparator.
 * func_0020FEEC partitions larger ranges using an explicit stack
 * and finishes the array with insertion sort.
 */
#include "common/types.h"

typedef int (*Comparator)(const void *, const void *);

void *resource_alloc(unsigned int);
void *resource_free(void *ptr);
void *memcpy_00023884(void *dst, const void *src, u32 count);

inline void func_0020FDC0(u8 *base, s32 size, s32 count, s32 (*compare)(void *, void *)) {
    void *item = resource_alloc(size);
    s32 i;
    s32 j;
    u8 *src;
    for (i = 1; i < count; i++) {
        src = base;
        src += i * size;
        memcpy_00023884(item, src, size);
        for (j = i - 1; j >= 0 && compare(item, base + j * size) < 0; j--) {
            memcpy_00023884(base + (j + 1) * size, base + j * size, size);
        }
        memcpy_00023884(base + (j + 1) * size, item, size);
    }
    resource_free(item);
}

static inline void insertion_sort(u8 *base, int size, int count, Comparator compare)
{
    void *item = resource_alloc(size);
    int i, j;
    for (i = 1; i < count; i++) {
        u8 *source = base;
        source += i * size;
        memcpy_00023884(item, source, size);
        for (j = i - 1; j >= 0 && compare(item, base + j * size) < 0; j--) {
            memcpy_00023884(base + (j + 1) * size, base + j * size, size);
        }
        memcpy_00023884(base + (j + 1) * size, item, size);
    }
    resource_free(item);
}

void func_0020FEEC(void *base, int size, int count, Comparator compare)
{
    int lower[12], upper[12];
    int lo, hi, pending;
    lo = 0;
    hi = count - 1;
    pending = 0;

    for (;;) {
        int left, right;
        u8 *pivot;
        if (hi - lo < 11) {
            if (pending == 0) break;
            pending--;
            lo = lower[pending];
            hi = upper[pending];
        }
        pivot = (u8 *)base + ((lo + hi) / 2) * size;
        left = lo;
        right = hi;
        for (;;) {
            while (compare((u8 *)base + left * size, pivot) < 0) left++;
            while (compare(pivot, (u8 *)base + right * size) < 0) right--;
            if (left >= right) break;
            {
                u8 *left_byte = (u8 *)base + left * size, *right_byte = (u8 *)base + right * size;
                int bytes = size;
                while (bytes--) {
                    u8 saved = *left_byte;
                    *left_byte++ = *right_byte;
                    *right_byte++ = saved;
                }
            }
            left++;
            right--;
        }
        if (left - lo > hi - right) {
            if (left - lo >= 11) {
                lower[pending] = lo;
                upper[pending] = left - 1;
                pending++;
            }
            lo = right + 1;
        } else {
            if (hi - right >= 11) {
                lower[pending] = right + 1;
                upper[pending] = hi;
                pending++;
            }
            hi = left - 1;
        }
    }
    insertion_sort(base, size, count, compare);
}

void func_002101DC(void *base, int count, int size, Comparator compare)
{
    func_0020FEEC(base, size, count, compare);
}

const double D_801CFDA0 = 3.141592653589793;
const double D_801CFDA8 = -90.0;
const double D_801CFDB0 = 3.141592653589793;
const double D_801CFDB8 = -90.0;
