#include "common/types.h"

extern u8 D_8018FC6C, D_8018FC78;
extern u32 D_80190F40, D_80190F44;
extern u16 *D_80190F54;
extern s16 D_80190F74;
extern s32 func_00051450(u8 byte);
extern u32 D_8009DD28(u32 key);

static __inline__ s16 glyph_index(u16 code)
{
    s32 low, high;
    if (code == 0x8140) return -1;
    low = 0;
    high = D_80190F44 >> 1;
    while (low < high) {
        s32 mid = (low + high) >> 1;
        if (D_80190F54[mid] < code) low = mid + 1;
        else high = mid;
    }
    if (D_80190F54[low] == code) return low + 0x200;
    return -1;
}

static __inline__ void select_single_byte_bank(void)
{
    if (D_8018FC78) {
        D_80190F40 = D_8009DD28(0x0218def2);
    } else {
        D_80190F40 = D_8009DD28(0x0218c4fa);
    }
}

s32 func_00050620(u8 **cursor)
{
    s16 glyph;

    if (func_00051450(**cursor)) {
        u16 code;
        if (!D_8018FC6C) {
            D_8018FC6C = 1;
            D_80190F40 = D_8009DD28(0x0216e296);
        }
        code = *(*cursor)++ << 8;
        code |= *(*cursor)++;
        return (s16)glyph_index(code);
    } else {
        if (D_8018FC6C == 1) {
            D_8018FC6C = 0;
            select_single_byte_bank();
        } else {
            select_single_byte_bank();
        }
        if (D_80190F74 != -1) {
            glyph = D_80190F74;
            D_80190F74 = -1;
        } else {
            u8 byte = *(*cursor)++;
            if (byte >= 128) {
                glyph = byte;
            } else {
                glyph = byte + 16;
            }
        }
        if (D_8018FC78) {
            glyph += 0x100;
        }
    }
    return (s16)glyph;
}
