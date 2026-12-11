#include "common/types.h"

extern u8 D_800AA050[][2];

void decode_glyph_to_ascii(const u8 *glyphs, u8 *output, u32 length)
{
    u32 index = 0;
    while (index < length) {
        u32 glyph = *glyphs;
        if ((u8)glyph == 0) {
            *output = glyph;
        } else if ((u32)(glyph - 0x1A) < 26) {
            *output = glyph + 0x27;
        } else if ((u32)(glyph - 0x10) < 10) {
            *output = glyph + 0x20;
        } else if ((u32)(glyph - 0x50) < 44) {
            *output = glyph + 0x61;
        } else if ((u32)(glyph - 0x7C) < 15) {
            *output = glyph + 0x3A;
            output[1] = 0xDE;
            output++;
        } else if ((u8)(glyph - 0x8B) < 5) {
            *output = glyph + 0x3F;
            output[1] = 0xDE;
        } else if ((u8)(glyph - 0x90) < 5) {
            *output = glyph + 0x3A;
            output[1] = 0xDF;
        } else {
            u32 entry;
            for (entry = 0; D_800AA050[entry][1] != 0; entry++) {
                if (D_800AA050[entry][1] == (u8)glyph) {
                    *output = D_800AA050[entry][0];
                    break;
                }
            }
            if (D_800AA050[entry][1] == 0) {
                *output = 0x0F;
            }
        }
        output++;
        index++;
        glyphs++;
    }
}
