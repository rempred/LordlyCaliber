#include "common/types.h"

#include "common/bcopy.h"

typedef struct {
    u8 number, flags;
    u8 squads[5];
    u8 rest[7];
} Legion;
extern u8 *D_80196AF8;
typedef struct {
    u8 prefix[0x10D4];
    Legion legions[10];
    u8 gap[0x117C - 0x1160];
    u8 squads[33][54];
} Organization;

#define ORGANIZATION ((Organization *)D_80196AF8)
void func_000c43d8(u8 squad);
s32 func_000bd26c(s32 legion);
s32 func_000bd318(s32 legion);
void func_000bb0cc(void);
u8 func_000da69c(void);

void func_000da514(u16 legion)
{
    int slot;
    u8 *row;
    bcopy(D_80196AF8 + 0x1160, &ORGANIZATION->legions[legion], 14);
    for (slot = 0; slot < 5; slot++) {
        u8 squad = ORGANIZATION->legions[legion].squads[slot];
        if (squad != 0xFF) {
            ORGANIZATION->squads[squad][2] = legion;
            if (!(ORGANIZATION->squads[squad][1] & 8)) {
                (*(s32 *)(D_80196AF8 + 0x2C0))--;
            }
            ORGANIZATION->squads[squad][1] |= 8;
            func_000c43d8(squad);
        }
    }
    (*(s32 *)(D_80196AF8 + 0x5DC))++;
    row = (u8 *)&ORGANIZATION->legions[legion];
    row[0] = func_000da69c();
    row[1] = 0;
    row[7] = 1;
    row[10] = func_000bd26c(legion);
    row[11] = func_000bd318(legion);
    func_000bb0cc();
}
