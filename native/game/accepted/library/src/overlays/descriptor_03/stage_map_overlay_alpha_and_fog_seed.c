/*
 * Cycle the map overlay alpha through random holds and fades.
 * func_000F16FC also seeds the fog range and timer from the stage ID.
 */
#include "common/types.h"

extern int rand(void);
extern void *D_801ABA58;
#define D_801ABA58 ((u8 *)D_801ABA58)
extern u8 D_8018F55A, D_8018F55B;
extern u16 D_8018F55C, D_8018F55E;
extern u8 D_8018F481, D_8018F540;
extern u16 D_8018F542, D_8018F544, D_8018F546;
extern u16 D_801ABA70[][2];

#define RANDOM_WORD() ((((u32)rand() << 18) & 0x0C000000) | ((u32)rand() << 15) | (u32)rand())
#define PICK_DURATION() do { \
    D_8018F55C = RANDOM_WORD() & 0x7FF; \
} while (D_8018F55C < 0x100 || D_8018F55C > 0x600)

void func_000F1354(void)
{
    if (D_8018F55C >= 0x800 || D_8018F55E >= 0x800) {
        D_8018F55A = 0;
        D_8018F55B = 255;
    }
    if (D_801ABA58[0x139]) return;
    switch (D_8018F55B) {
    case 0:
        D_8018F55A = 0;
        if (D_8018F55C) D_8018F55C--;
        else D_8018F55B++;
        break;
    case 1:
        D_8018F55A = 0;
        PICK_DURATION();
        if (RANDOM_WORD() & 4) {
            D_8018F55B--;
        } else {
            D_8018F55B++;
            D_8018F55E = D_8018F55C;
            D_8018F55C = 0;
        }
        break;
    case 2:
        if (D_8018F55C < D_8018F55E) {
            D_8018F55C++;
            D_8018F55A = D_8018F55C * 255 / D_8018F55E;
        } else {
            PICK_DURATION();
            D_8018F55A = 255;
            D_8018F55B++;
        }
        break;
    case 3:
        D_8018F55A = 255;
        if (D_8018F55C) D_8018F55C--;
        else D_8018F55B++;
        break;
    case 4:
        D_8018F55A = 255;
        PICK_DURATION();
        if (RANDOM_WORD() & 8) {
            D_8018F55B--;
        } else {
            u16 duration = D_8018F55C;
            D_8018F55B++;
            D_8018F55C = duration;
            D_8018F55E = duration;
        }
        break;
    case 5:
        if (D_8018F55C) {
            D_8018F55C--;
            D_8018F55A = D_8018F55C * 255 / D_8018F55E;
        } else {
            PICK_DURATION();
            D_8018F55A = 0;
            D_8018F55B = 0;
        }
        break;
    default:
        D_8018F55A = 0;
        D_8018F55B = 0;
        D_8018F55C = 0;
        D_8018F55E = 0;
        break;
    }
}

void func_000F16FC(void)
{
    u8 selector = D_8018F481;
    u8 index = (selector + 1) & 7;
    D_8018F540 = index;
    D_8018F542 = D_801ABA70[index][0];
    D_8018F544 = D_801ABA70[index][1];
    D_8018F546 = (selector * 20) % 5400;
}
