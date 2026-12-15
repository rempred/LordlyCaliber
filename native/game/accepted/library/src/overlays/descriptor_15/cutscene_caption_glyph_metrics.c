/*
 * Build the caption font's width and offset pairs in D_801BA568.
 * Adjust individual letters after measuring each packed glyph.
 */
#include "game/descriptor_15_tasks.h"

extern u8 D_801B93F0[];
extern u8 D_801BA568[][2];
void func_001E0E58(u8 *pixels, s16 *width, s16 *offset);

void func_001E0FC8(void)
{
    u8 **records = &D_801B94B8->records;
    u8 *widths = &D_801BA568[0][0];
    s16 width = 0, offset = 0;
    s16 index = 0;
    u8 *offsets = &D_801BA568[0][1];

    for (; index < 53; index++) {
        func_001E0E58(*records + index * 0x70, &width, &offset);
        if (D_801B93F0[index] == 'I') offset += 2;
        if (D_801B93F0[index] == 'c') {
            offset++;
            width++;
        }
        if (D_801B93F0[index] == 'h') width++;
        if (D_801B93F0[index] == 'k') width++;
        if (D_801B93F0[index] == 'b') width++;
        if (D_801B93F0[index] == 'S') offset++;
        if (D_801B93F0[index] == 'U') offset++;
        if (D_801B93F0[index] == 'O') offset++;
        if (D_801B93F0[index] == 'F') offset++;
        if (D_801B93F0[index] == 'Y') offset++;
        widths[index * 2] = width;
        offsets[index * 2] = offset;
        if (index < 26) widths[index * 2]++;
    }
}
