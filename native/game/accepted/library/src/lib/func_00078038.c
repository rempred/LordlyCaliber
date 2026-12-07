#include "game/cold_boot_071280.h"
#include "common/types.h"

extern int func_000238B0(char *, const char *, ...);
extern void D_80179034(void *, int, int);
extern const char D_801A26A0[], D_801A264C[], D_801A2C24[], D_801A2C34[];
extern char D_801A2C44[];
extern char *D_801A1A20[], *cold_071280_labels_801a1a0c[];

void func_00078038(u8 *record, s32 x, s32 y, s32 slot)
{
    char text[64];
    s32 label = record[0] + (record[2] == 0x35);

    func_000238B0(text, D_801A26A0, D_801A1A20[slot]);
    D_80179034(text, x, y);
    if (record[0] != 0xFF) {
        func_000238B0(text, D_801A264C, record + 8);
        D_80179034(text, x, y);
        y += 16;
        func_000238B0(text, D_801A2C24, cold_071280_labels_801a1a0c[label], record[1]);
        D_80179034(text, x, y);
        y += 16;
        func_000238B0(text, D_801A2C34, *(u16 *)(record + 4), record[6], record[7]);
        D_80179034(text, x, y);
        y += 16;
    } else {
        D_80179034(D_801A2C44, x, y);
    }
    func_000238B0(text, D_801A26A0, D_801A1A20[0]);
    D_80179034(text, x, y);
}
