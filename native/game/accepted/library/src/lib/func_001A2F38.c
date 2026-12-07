#include "game/scenario_fade.h"

extern s32 D_80216BE8;
extern u8 D_8018F53C;
extern s32 D_8018F548, D_80216F74;
extern s32 D_80216F80;
extern s32 D_8018F54C, D_80216F78;
extern s32 D_80216F84;
extern u8 D_8018F550, D_80216F7C;
extern s8 D_80216F88;
extern u8 D_8018F551, D_80216F7D;
extern s8 D_80216F89;
extern u8 D_8018F552, D_80216F7E;
extern s8 D_80216F8A;

s32 func_001A2F38(void)
{
    D_8018F548 += D_80216F80;
    if (D_80216F80 >= 0) {
        if (D_8018F548 >= D_80216F74) {
            D_8018F548 = D_80216F74;
            D_80216BE8++;
        }
    } else if (D_8018F548 < D_80216F74) {
        D_8018F548 = D_80216F74;
        D_80216BE8++;
    }
    D_8018F54C += D_80216F84;
    if (D_80216F84 >= 0) {
        if (D_8018F54C >= D_80216F78) {
            D_8018F54C = D_80216F78;
            D_80216BE8++;
        }
    } else if (D_8018F54C < D_80216F78) {
        D_8018F54C = D_80216F78;
        D_80216BE8++;
    }
    D_8018F550 += D_80216F88;
    if (D_80216F88 >= 0) {
        if (D_8018F550 >= D_80216F7C) {
            D_8018F550 = D_80216F7C;
            D_80216BE8++;
        }
    } else if (D_8018F550 < D_80216F7C) {
        D_8018F550 = D_80216F7C;
        D_80216BE8++;
    }
    D_8018F551 += D_80216F89;
    if (D_80216F89 >= 0) {
        if (D_8018F551 >= D_80216F7D) {
            D_8018F551 = D_80216F7D;
            D_80216BE8++;
        }
    } else if (D_8018F551 < D_80216F7D) {
        D_8018F551 = D_80216F7D;
        D_80216BE8++;
    }
    D_8018F552 += D_80216F8A;
    if (D_80216F8A >= 0) {
        if (D_8018F552 >= D_80216F7E) {
            D_8018F552 = D_80216F7E;
            D_80216BE8++;
        }
    } else if (D_8018F552 < D_80216F7E) {
        D_8018F552 = D_80216F7E;
        D_80216BE8++;
    }
    return D_80216BE8 >= 5;
}
