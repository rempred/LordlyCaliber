#include "common/types.h"
#include "game/battle_roster_types.h"
#include "game/combat_draw_commands.h"
#include "game/image_1f_view.h"

typedef struct {
    u32 image_key;
    s32 timer;
    u8 alpha;
} StrikeDrawState;

typedef struct {
    u8 prefix[0x0C];
    BattleRosterRecord *actor;
    u8 gap10[0x14];
    StrikeDrawState draw;
} StrikeEffect;

extern u8 attack_get_effective_element(s32, s32, s32, s32, u16);
extern s32 func_00201B18(u32);
extern u8 *func_001F0C24(u32);
extern void func_001F913C(Size1F *, s32, s32);
extern u8 *D_801D0830;
extern s32 D_801D06F8;
extern CombatDrawCommand D_801E6518[];

void func_00227E64(u8 *effect, s32 x, s32 y)
{
    StrikeEffect *entry = (StrikeEffect *)effect;
    StrikeDrawState *state = &entry->draw;
    u16 equipment = entry->actor->equipment_slot_0;
    u8 palette;

    x -= 60;
    palette = attack_get_effective_element((u8)state->image_key, equipment, equipment, equipment, equipment);
    switch (palette) {
    case 0: case 1: case 2: case 3:
    case 4: case 5: case 6: case 7:
        break;
    case 11:
        palette = 3;
        break;
    case 12:
        palette = 4;
        break;
    case 9: case 13:
        palette = 1;
        break;
    case 10: case 14:
        palette = 2;
        break;
    default:
        palette = 8;
        break;
    }

    COMBAT_DRAW_PAIR(0xFA000000, 0xFFFFFF00 | state->alpha);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    COMBAT_DRAW_PAIR(0xE3001201, 0x2000);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)(D_801D0830 + palette * 8));
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_001F913C((Size1F *)func_001F0C24(func_00201B18(state->image_key)), x, y);
    D_801D06F8 = 0;
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801E6518);
}
