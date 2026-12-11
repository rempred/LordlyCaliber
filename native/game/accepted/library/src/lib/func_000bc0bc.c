#include "game/army_org.h"

extern u16 g_class_change_table[];
extern u8 g_unlocked_class_flags[], D_801EF370[];
void bzero(void *dest, s32 size);

static inline int first_set_bit(u16 bits)
{
    int bit = 0;
    if (bits) {
        do {
            if ((bits >> bit) & 1)
                break;
            bit++;
        } while (1);
        bit++;
    }
    return bit - 1;
}

static inline u16 category_mask(u16 *rows, u8 index)
{
    u8 *row;
    if (index >= 0x51)
        return 0;
    row = (u8 *)(index * 2 + (u32)rows);
    return row[1];
}

u16 func_000bc0bc(void)
{
    u8 seen[8];
    u32 category_cursor;
    u16 *entry;
    int index, category, count;
    u16 *table;
    bzero(seen, 8);
    table = g_class_change_table;
    index = 1;
    count = 0;
    entry = &table[index];
    if (*entry != 0xFFFF) {
        u16 *rows;
        int combined_mask, end_marker;
        rows = table;
        combined_mask = 3;
        category_cursor = (u32)seen;
        end_marker = 0xFFFF;
        do {
            if (g_unlocked_class_flags[index / 8] & D_801EF370[index % 8]) {
                u16 mask = category_mask((u16 *)rows, index);
                if (mask != 0) {
                    if (mask == combined_mask) {
                        category = first_set_bit(1);
                        if (category >= 0 && !((u8 *)category_cursor)[category]) {
                            ((u8 *)category_cursor)[category]++;
                            count++;
                        }
                        category = first_set_bit(2);
                    } else {
                        category = first_set_bit(mask);
                    }
                    if (category >= 0 && !((u8 *)category_cursor)[category]) {
                        ((u8 *)category_cursor)[category]++;
                        count++;
                    }
                }
            }
            entry++;
            index++;
        } while (*entry != end_marker);
    }
    {
        u32 frame_byte;
        /* KMC reuses the table-address temporary as the packed output index. */
        category_cursor = 0;
        for (index = 0, frame_byte = (u32)seen; index < 9; index++, frame_byte++) {
            /* The ninth byte is the high byte of the return address saved in this frame. */
            if (*(u8 *)frame_byte) {
                (g_army_org_workspace + category_cursor++)[0x1E00] = index + 1;
            }
        }
    }
    return count;
}
