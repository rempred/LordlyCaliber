#include "common/types.h"

extern u8 *D_80196AF8;
typedef struct {
    u8 prefix[0x10D4];
    u8 legions[10][14];
    u8 gap[0x117C - 0x1160];
    u8 squads[33][54];
} Organization;

#define ORGANIZATION ((Organization *)D_80196AF8)
s32 func_000bd154(s32 squad);
s32 func_000ba918(s32 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
s32 func_000be898(u8 squad);
u8 func_000bbb34(u16 squad);
void func_000bcee4(s32 squad);
void func_000b3210(s32 squad);

void func_000b8300(u16 squad)
{
    u8 *row = ORGANIZATION->squads[squad];
    int slot;
    row[0x1D] = func_000bd154(squad);
    if (row[1] & 8) {
        u8 legion = func_000ba918((u8)squad);
        ORGANIZATION->legions[legion][10] = func_000bd26c(legion);
        ORGANIZATION->legions[legion][11] = func_000bd318(legion);
        if ((u8)func_000be898(squad)) {
            int commander_legion = func_000ba918((u8)squad);
            ORGANIZATION->legions[(u8)commander_legion][9] = func_000bbb34(squad) + 1;
        }
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = (row + slot)[4];
        if (member != 0xFF) {
            u8 *flags = D_80196AF8 + (0x1872 + member * 2);
            if (row[1] & 8) {
                *flags |= 0x20;
            } else {
                *flags &= ~0x20;
            }
        }
    }
    func_000bcee4(squad);
    func_000b3210(squad);
}

