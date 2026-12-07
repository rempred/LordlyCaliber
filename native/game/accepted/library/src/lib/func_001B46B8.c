#include "game/scenario_1b_scene.h"

extern u8 D_8018F550;
extern u8 D_8018F551;
extern u8 D_8018F552;
extern s32 D_8018F54C;
extern s32 D_8018F548;
extern u8 D_8018F553;
extern u8 D_8018F554;
extern u8 D_8018F555;
extern u8 D_8018F556;
extern s32 D_8021C964, D_8021C968, D_8021C96C, D_8021C970, D_8021C974, D_8021C978, D_8021C97C,
    D_8021C980, D_8021C984;
extern u8 D_8021C7F9;

u8 func_001B46B8(u8 red, u8 green, u8 blue, s32 distance, s32 range, u8 light_red, u8 light_green,
                 u8 light_blue, u8 intensity, u8 duration)
{
    u8 remaining;
    if (D_8021C7F9 == 0) {
        D_8021C964 = D_8018F550 - red;
        D_8021C968 = D_8018F551 - green;
        D_8021C96C = D_8018F552 - blue;
        D_8021C970 = D_8018F54C - distance;
        D_8021C974 = D_8018F548 - range;
        D_8021C978 = D_8018F553 - light_red;
        D_8021C97C = D_8018F554 - light_green;
        D_8021C980 = D_8018F555 - light_blue;
        D_8021C984 = D_8018F556 - intensity;
    }
    D_8021C7F9++;
    remaining = duration - D_8021C7F9;
    D_8018F550 = red + D_8021C964 * remaining / duration;
    D_8018F551 = green + D_8021C968 * remaining / duration;
    D_8018F552 = blue + D_8021C96C * remaining / duration;
    D_8018F54C = distance + D_8021C970 * remaining / duration;
    D_8018F548 = range + D_8021C974 * remaining / duration;
    D_8018F553 = light_red + D_8021C978 * remaining / duration;
    D_8018F554 = light_green + D_8021C97C * remaining / duration;
    D_8018F555 = light_blue + D_8021C980 * remaining / duration;
    D_8018F556 = intensity + D_8021C984 * remaining / duration;
    if (D_8021C7F9 == duration) {
        D_8018F550 = red;
        D_8018F551 = green;
        D_8018F552 = blue;
        D_8018F54C = distance;
        D_8018F548 = range;
        D_8018F553 = light_red;
        D_8018F554 = light_green;
        D_8018F555 = light_blue;
        D_8018F556 = intensity;
        D_8021C7F9 = 0;
        return 1;
    }
    return 0;
}
