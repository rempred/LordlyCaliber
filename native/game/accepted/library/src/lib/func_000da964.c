#include "common/types.h"

extern u8 *D_80196AF8;
typedef struct {
    u8 prefix[0x10D4];
    u8 legions[10][14];
    u8 gap[0x117C - 0x1160];
    u8 squads[33][54];
} Organization;

#define ORGANIZATION ((Organization *)D_80196AF8)
void func_000c43d8(u8 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void func_000bb0cc(void);
void func_000bafa0(void);
void func_000badd4(void);
u16 func_000bacec(void);

void func_000da964(u16 legion)
{
    int slot;
    u8 *row = ORGANIZATION->legions[legion];
    for (slot = 0; slot < 5; slot++) {
        u8 squad = (row + slot)[2];
        if (squad != 0xFF) {
            ORGANIZATION->squads[squad][2] = legion;
            if (!(ORGANIZATION->squads[squad][1] & 8)) {
                (*(s32 *)(D_80196AF8 + 0x2C0))--;
            }
            ORGANIZATION->squads[squad][1] |= 8;
            func_000c43d8(squad);
        }
    }
    row[10] = func_000bd26c(legion);
    row[11] = func_000bd318(legion);
    func_000bafa0();
    func_000bb0cc();
    func_000badd4();
    func_000bacec();
}
