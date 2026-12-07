typedef unsigned char u8;
typedef int (*Comparator)(const void *, const void *);
extern void *func_00001330(unsigned int);
extern void *func_000016C4(void *);
extern void *memcpy_00023884(void *, const void *, unsigned int);

static inline void insertion_sort(u8 *base, int size, int count, Comparator compare)
{
    void *item = func_00001330(size);
    int i, j;
    for (i = 1; i < count; i++) {
        u8 *source = base;
        source += i * size;
        memcpy_00023884(item, source, size);
        for (j = i - 1; j >= 0 && compare(item, (u8 *)base + j * size) < 0; j--) {
            memcpy_00023884((u8 *)base + (j + 1) * size, (u8 *)base + j * size, size);
        }
        memcpy_00023884((u8 *)base + (j + 1) * size, item, size);
    }
    func_000016C4(item);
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
                u8 *a = (u8 *)base + left * size, *b = (u8 *)base + right * size;
                int bytes = size;
                while (bytes--) {
                    u8 saved = *a;
                    *a++ = *b;
                    *b++ = saved;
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
