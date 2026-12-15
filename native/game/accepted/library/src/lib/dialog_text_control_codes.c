/*
 * Consume dialogue spacing, cursor and font commands. Advance the text
 * pointer and select the glyph resource for the next run.
 */
#include "game/dialogue_text.h"
#include "common/syncprintf.h"

extern s32 func_00051450(u8 code);
extern s32 func_00051400(u8 **text);
extern u32 func_0002E128(u32 resource);

extern u8 D_8018FC6C, D_8018FC78;
extern u32 D_80190F40;
extern s16 D_80190F58, D_80190F5A, D_80190F5C, D_80190F5E;
extern s16 D_80190F60, D_80190F62, D_80190F76, D_80190F74;
extern u8 D_80190F6D, D_80190F6E;
extern const char D_80190D00[];

u8 func_00050F98(u8 **text)
{
    u8 initialMode = D_8018FC78;
    for (;;) {
        u8 code = **text;
        if (func_00051450(code)) {
            if (D_8018FC6C == 0) {
                D_8018FC6C = 1;
                D_80190F40 = func_0002E128(0x0216E296);
            }
            break;
        } else if (code == ' ') {
            D_80190F5C += 4 + D_80190F60;
        } else if (code == 0x0E) {
            D_8018FC78 = 1;
        } else if (code == 0x0F) {
            D_8018FC78 = 0;
        } else if (code == '\n') {
            D_80190F5C = D_80190F58;
            D_80190F5E += 14 + D_80190F62;
        } else if (code == '\r') {
            D_80190F5C = D_80190F58;
        } else if (code == '\f') {
            D_80190F5C = D_80190F58;
            D_80190F5E = D_80190F5A;
        } else if (code == '\t') {
            s16 column = (D_80190F5C - D_80190F58) / (D_80190F60 + 11) + 1;
            D_80190F5C = D_80190F58 + ((column + 3) & ~3) * (D_80190F60 + 11);
        } else if (code == '\b') {
            D_80190F5C -= D_80190F76 + D_80190F60;
        } else if (code == '{') {
            switch (*++*text) {
            case 'P': case 'p':
                D_80190F5C = D_80190F58 = func_00051400(text);
                D_80190F5E = D_80190F5A = func_00051400(text);
                break;
            case 'H': case 'h':
                D_80190F60 = func_00051400(text);
                break;
            case 'V': case 'v':
                D_80190F62 = func_00051400(text);
                break;
            case 'S': case 's':
                if (D_80190F5C == D_80190F58)
                    D_80190F5C = D_80190F58 = func_00051400(text);
                else
                    D_80190F58 = func_00051400(text);
                break;
            case 'X': case 'x':
                D_80190F5C = D_80190F58 + func_00051400(text);
                break;
            case 'C': case 'c':
                D_80190F6D = func_00051400(text);
                break;
            case 'R': case 'r':
                D_80190F76 = 0;
                D_80190F62 = 0;
                D_80190F60 = 0;
                D_80190F5A = 0;
                D_80190F58 = 0;
                D_80190F5E = 0;
                D_80190F5C = 0;
                D_80190F6E = 0;
                D_80190F6D = 0;
                D_80190F74 = -1;
                break;
            case 'T': case 't':
                D_80190F74 = func_00051400(text) - 1;
                ++*text;
                return 0xFF;
            default:
                func_00023940(D_80190D00, text);
                for (;;) {}
            }
        } else {
            if (code != 0) {
                if (D_8018FC6C == 1) {
                    D_8018FC6C = 0;
                    if (D_8018FC78)
                        D_80190F40 = func_0002E128(0x0218DEF2);
                    else
                        D_80190F40 = func_0002E128(0x0218C4FA);
                } else {
                    if (D_8018FC78)
                        D_80190F40 = func_0002E128(0x0218DEF2);
                    else
                        D_80190F40 = func_0002E128(0x0218C4FA);
                }
            }
            if (initialMode == 0 && D_8018FC78 == 1) return 0x0E;
            break;
        }
        ++*text;
    }
    return **text;
}
