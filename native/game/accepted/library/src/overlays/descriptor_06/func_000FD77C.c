#include "common/types.h"

typedef struct {
    u8 reserved[3], size;
    u16 width, height;
    u8 pixels[1];
} Image;

typedef struct { s16 left, right; } Span;
extern s32 D_801B48A4[];
void *resource_alloc(u32 bytes);
void *resource_free(void *allocation);
void memset_00023780(void *destination, int bytes);

#define MARK_ROWS(horizontal, vertical) { \
    Span *bottom, *top; \
    coordinate = center_y + (vertical); \
    if (coordinate >= source->height) coordinate = source->height - 1; \
    bottom = (Span *)((u32)coordinate * sizeof(Span) + (u32)spans); \
    coordinate = center_y - (vertical); \
    if (coordinate < 0) coordinate = 0; \
    top = (Span *)((u32)coordinate * sizeof(Span) + (u32)spans); \
    bottom->right = center_x + (horizontal); \
    bottom->left = center_x - (horizontal); \
    top->right = center_x + (horizontal); \
    top->left = center_x - (horizontal); \
}

void func_000FD77C(void *image, void *output, int radius, int center_x, int center_y)
{
    Image *source = image;
    s32 x, y, decision, row, coordinate;
    Span *spans;
    u8 *src_pixels, *dst_pixels;
    s32 span_bytes, bits;

    bits = source->width * source->height * D_801B48A4[source->size];
    bits /= 8;
    dst_pixels = ((Image *)output)->pixels;
    memset_00023780(dst_pixels, bits);
    if (radius == 0)
        return;
    span_bytes = source->height * sizeof(Span);
    spans = resource_alloc(span_bytes);
    memset_00023780(spans, span_bytes);
    x = 0;
    y = radius;
    decision = 3 - 2 * y;
    while (x <= y) {
        MARK_ROWS(x, y);
        MARK_ROWS(y, x);
        if (decision < 0)
            decision = decision + 4 * x + 6;
        else {
            decision = decision + 4 * (x - y) + 10;
            y--;
        }
        x++;
    }
    for (row = 0; row < source->height; row++) {
        if (spans[row].left < 0)
            spans[row].left = 0;
        if (spans[row].right >= source->width)
            spans[row].right = source->width - 1;
    }
    {
        s32 scanline;
    scanline = 0;
    src_pixels = source->pixels;
    dst_pixels = ((Image *)output)->pixels;
    for (; scanline < source->height; scanline++) {
        s32 offset;
        coordinate = spans[scanline].left;
        offset = scanline * source->width + coordinate;
        for (; coordinate <= spans[scanline].right; offset++, coordinate++)
            dst_pixels[offset] = src_pixels[offset];
    }
    }
    resource_free(spans);
}
