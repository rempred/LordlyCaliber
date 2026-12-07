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

void func_001A2CA0(u8 red, u8 green, u8 blue, s32 frames)
{
    D_80216BE8 = 0;
    D_80216F74 = 640;
    D_80216F78 = 200;
    D_80216F7C = red;
    D_80216F7D = green;
    D_80216F7E = blue;
    if (frames < 0)
        frames = -frames;
    if (frames > 300)
        frames = 300;
    D_8018F548 = (D_80216F74 - D_8018F548) / frames;
    if (D_80216F74 != D_8018F548 && !D_80216F80) {
        if (D_8018F548 < D_80216F74)
            D_80216F80 = 1;
        else
            D_80216F80 = -1;
    }
    D_80216F84 = (D_80216F78 - D_8018F54C) / frames;
    if (D_80216F78 != D_8018F54C && !D_80216F84) {
        if (D_8018F54C < D_80216F78)
            D_80216F84 = 1;
        else
            D_80216F84 = -1;
    }
    D_80216F88 = ((s8)D_80216F7C - (s8)D_8018F550) / (frames + 10);
    if (D_80216F7C != D_8018F550 && !D_80216F88) {
        if (D_8018F550 < D_80216F7C)
            D_80216F88 = 1;
        else
            D_80216F88 = -1;
    }
    D_80216F89 = ((s8)D_80216F7D - (s8)D_8018F551) / frames;
    if (D_80216F7D != D_8018F551 && !D_80216F89) {
        if (D_8018F551 < D_80216F7D)
            D_80216F89 = 1;
        else
            D_80216F89 = -1;
    }
    D_80216F8A = ((s8)D_80216F7E - (s8)D_8018F552) / frames;
    if (D_80216F7E != D_8018F552 && !D_80216F8A) {
        if (D_8018F552 < D_80216F7E)
            D_80216F8A = 1;
        else
            D_80216F8A = -1;
    }
    D_8018F53C = 1;
}
