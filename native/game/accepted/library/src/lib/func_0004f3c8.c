#include "common/types.h"

extern u8 *D_8018FC70, *D_8018FC74;
extern u8 *D_80190F68;
extern u8 D_80190F6C;
extern s32 func_00051400(u8 **cursor);
extern s32 func_00051450(u8 code);

static inline u8 *find_small_end(u8 *scan)
{
    while (*scan) {
        if (*scan == 0x0F) return scan;
        ++scan;
    }
    return 0;
}

u16 func_0004f3c8(s8 *input)
{
    u16 width = 0;
    u16 spacing = 0;
    u8 *text = (u8 *)input;
    u16 total = 0;
    u8 small = 0;

    for (; *text != 0; ++text) {
        u8 code = *text;
        if (code == 0x0E) {
            small = 1;
            continue;
        }
        if (code == 0x0F) {
            small = 0;
            continue;
        }
        if (((code == 10) | (code == 13)) || code == 12) continue;
        if (code == 9) {
            total = total / (spacing + 11) + 1;
            total = ((total + 3) & ~3) * (spacing + 11);
            width = 0;
        } else if (code == 8) {
            total -= width + spacing;
        } else if (code == '{') {
            ++text;
            width = 0;
            switch (*text) {
            case 'T':
            case 't': {
                u16 index = func_00051400(&text);
                u8 *widths;
                if (!small) widths = D_8018FC70;
                else widths = D_8018FC74;
                width = ((u8 *)((u32)index + (u32)widths))[-1];
                break;
            }
            case 'H':
            case 'h':
                spacing = func_00051400(&text);
                break;
            default:
                do { ++text; } while (*text != '}');
                break;
            }
        } else if (func_00051450(code)) {
            width = 11;
            ++text;
        } else if (!small) {
            if (*text >= 0x80) width = D_8018FC70[*text];
            else width = ((u8 *)((u32)*text + (u32)D_8018FC70))[0x10];
        } else {
            u8 *scan;
            int has_offset;
            width = 0;
            D_80190F68 = find_small_end(text);
            if (!D_80190F68) {
                small = 0;
                continue;
            }
            has_offset = 1;
            for (scan = text; scan != D_80190F68; ++scan) {
                if (*scan == 0x10) {
                    u8 digit;
                    D_80190F68 = scan;
                    digit = scan[1];
                    {
                        int offset;
                        if (digit < 'A') offset = digit - '0';
                        else if (digit < 'a') offset = digit - ('A' - 10);
                        else offset = digit - ('a' - 10);
                        D_80190F6C = offset;
                    }
                    goto measure;
                }
            }
            has_offset = 0;
        measure:
            if (has_offset) {
                u8 first_width;
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68 + 2;
                first_width = width;
                D_80190F68 = find_small_end(text);
                width = D_80190F6C;
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68;
                {
                    u8 second_width = width;
                    if (first_width < second_width)
                        width = second_width;
                    else
                        width = first_width;
                }
            } else {
                while (text != D_80190F68) {
                    s32 glyph_width;
                    if (*text >= 0x80)
                        glyph_width = D_8018FC74[*text];
                    else
                        glyph_width = ((u8 *)((u32)*text + (u32)D_8018FC74))[0x10];
                    width += glyph_width;
                    ++text;
                }
                text = D_80190F68;
            }
        }
        total += width + spacing;
    }
    return total;
}
