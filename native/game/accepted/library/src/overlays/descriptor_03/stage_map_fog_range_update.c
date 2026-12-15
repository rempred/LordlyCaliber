/*
 * Move the map fog planes toward a randomly chosen D_801ABA70 pair.
 * Keep at least 20 units between the near and far values while the map runs.
 */
#include "common/types.h"
#include "game/stage_map_resources.h"

extern int rand(void);
extern void *D_801ABA58;
#define D_801ABA58 ((u8 *)D_801ABA58)
extern u8 D_800E7AB8, D_8018F540;
extern u16 D_8018F542, D_8018F544, D_8018F546;
extern u16 D_801ABA70[][2];
extern u32 D_801ABA90, D_801ABA94;

#define RANDOM_WORD() ((((u32)rand() << 18) & 0x0C000000) | ((u32)rand() << 15) | (u32)rand())

void func_000F1798(void)
{
    if (D_801ABA58[0x139] || !(D_8018F810[D_800E7AB8].flags & 0x400)) return;
    D_8018F540 &= 7;
    D_8018F546 %= 5400U;
    if (D_8018F546 == 0) {
        D_8018F546 = RANDOM_WORD() % 5400U + 1;
        do {
            D_8018F540 = RANDOM_WORD() & 7;
        } while (D_8018F540 == 7 && (RANDOM_WORD() & 6));
    }
    D_801ABA90 = (u16)D_801ABA90 | ((u32)D_8018F542 << 16);
    D_801ABA94 = (u16)D_801ABA94 | ((u32)D_8018F544 << 16);
    if (D_8018F542 < D_801ABA70[D_8018F540][0]) D_801ABA90 += 0x2321;
    else if (D_8018F542 > D_801ABA70[D_8018F540][0]) D_801ABA90 -= 0x2321;
    if (D_8018F544 < D_801ABA70[D_8018F540][1]) D_801ABA94 += 0x2321;
    else if (D_8018F544 > D_801ABA70[D_8018F540][1]) D_801ABA94 -= 0x2321;
    D_8018F542 = *(u16 *)&D_801ABA90;
    D_8018F544 = *(u16 *)&D_801ABA94;
    if (D_8018F542 > D_8018F544 - 20) D_8018F542 = D_8018F544 - 20;
    D_8018F546--;
}
