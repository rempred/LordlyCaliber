#include "game/scenario_1a9290.h"
#include "game/scenario_item_effect.h"

typedef struct { s16 x, y; } ScenarioPosition;
extern ScenarioPosition D_8021E330[9];
extern u8 D_801971F7[][25];
extern void *__builtin_memcpy(void *dest, const void *src, u32 count);

void func_001B1F18(u16 item, s32 group, s32 value, s32 slot, u8 member)
{
    ScenarioPosition positions[9];
    ScenarioPosition *position;
    u8 *members;
    s16 x, y;
    s32 index;
    __builtin_memcpy(positions, D_8021E330, sizeof(positions));
    index = slot * 2;
    D_80214EC0[index].item = item;
    D_80214EC0[index + 1].item = item;

    if (member == 0xFF) {
        D_80214EC0[index].value = 0x7FFF;
        D_80214EC0[index + 1].value = 0x7FFF;
        return;
    }
    members = D_801971F7[group];
    D_80214EC0[index].frame = 0;
    D_80214EC0[index].intensity = 0;
    D_80214EC0[index].tick = 0;
    D_80214EC0[index].enabled = 0;
    D_80214EC0[index].value = 0;
    D_80214EC0[index + 1].frame = 10;
    D_80214EC0[index + 1].intensity = 0;
    D_80214EC0[index + 1].tick = 0;
    D_80214EC0[index + 1].enabled = 0;
    D_80214EC0[index + 1].value = value;
    position = (ScenarioPosition *)((u32)members[member] * sizeof(*positions) + (u32)positions);
    x = position->x + 93;
    if (func_00045440(item) == 2)
        y = position->y + 68;
    else
        y = position->y + 57;
    D_80214EC0[index].x = x;
    D_80214EC0[index].y = y;
    D_80214EC0[index + 1].x = x + 8;
    D_80214EC0[index + 1].y = value > 0 ? y + 10 : y + 4;
    if (item < 4U) {
        if (value >= 100) D_80214EC0[index + 1].x -= 2;
        else if (value >= 10) D_80214EC0[index + 1].x += 2;
        else D_80214EC0[index + 1].x += 5;
        D_80214EC0[index + 1].y = y + 18;
    }
    D_80214F68 = 1;
}
