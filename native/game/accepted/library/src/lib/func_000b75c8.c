#include "common/types.h"
#include "common/bcopy.h"

extern u8 *D_80196AF8;
typedef struct {
    u8 prefix[0x10D4];
    u8 legions[10][14];
    u8 gap[0x117C - 0x1160];
    struct { u8 prefix[4]; u8 member[9]; u8 rest[41]; } squads[33];
} Organization;

#define ORGANIZATION ((Organization *)D_80196AF8)

u8 func_000b8600(void);
u8 func_000b8634(void);
s32 func_000bd154(s32 squad);
s32 func_000be898(u8 squad);
s32 func_000ba918(s32 squad);
u8 func_000bbb34(u16 squad);
void func_000bcee4(s32 squad);
void func_000bafa0(void);
u16 func_000baad4(void);
u16 func_000bacec(void);

void func_000b75c8(s32 selected)
{
    int squad;
    int slot;
    if (selected >= 0x80) return;
    if (selected == 30) {
        u8 *draft;
        int item;
        squad = func_000b8600();
        draft = (u8 *)&ORGANIZATION->squads[30];
        draft[0] = func_000b8634();
        draft[2] = 0xFF;
        draft[0x20] = 0;
        draft[0xD] = 0xFF;
        draft[0x1F] = 0;
        draft[0x1E] = 0;
        draft[1] = 0;
        draft[0x1D] = func_000bd154(30);
        for (item = 9; item >= 0; item--) {
            ((s16 *)(draft + item * 2))[17] = 0;
        }
        bcopy((u8 *)&ORGANIZATION->squads[30], (u8 *)&ORGANIZATION->squads[(u16)squad], 54);
        (*(s32 *)(D_80196AF8 + 0x2C0))++;
        (*(s32 *)(D_80196AF8 + 0x2C4))++;
    } else {
        squad = selected;
    }
    for (slot = 0; slot < 9; slot++) {
        u8 member = ORGANIZATION->squads[(u16)squad].member[slot];
        u8 *flags = D_80196AF8 + (0x1872 + member * 2);
        if (member != 0xFF && !(*flags & 8)) {
            *flags &= 0x7F;
            if (*flags & 0x40) {
                *flags |= 0x48;
            } else {
                *flags |= 8;
                (*(s32 *)(D_80196AF8 + 0x5D4))--;
            }
            if (ORGANIZATION->squads[(u16)squad].prefix[2] != 0xFF) {
                *flags |= 0x20;
            }
        }
    }
    if (selected != 30 && (u8)func_000be898(selected)) {
        int legion = func_000ba918((u8)selected);
        ORGANIZATION->legions[(u8)legion][9] = func_000bbb34(selected) + 1;
    }
    func_000bcee4((u16)squad);
    func_000bafa0();
    func_000baad4();
    func_000bacec();
}
