#include "game/army_org_draw_calls.h"
#include "game/army_org_panel_draw.h"
#include "game/character_record.h"

extern u8 D_060047A0[], D_801EE868[];
extern void func_0004ef34(void *text, s32 x, s32 y);
extern void *D_8016B070(u8 strategy);
extern void func_0008b234(s32 x, s32 y, s32 alpha);
extern void func_0008d66c(u8 index, s32 x, s32 y);
extern void func_0008d8ec(s32 x, s32 y, u16 index, s32 selected);

void func_0008ecd0(u8 index, s32 x, s32 y, s32 alpha)
{
    s32 squad_index = index;
    /* The empty-slot index can reach this point. Only populated slots are dereferenced. */
    u32 squad_address = (u32)ARMY_ORG_WORKSPACE->squads + squad_index * sizeof(ArmyOrgSquad);
    const ArmyOrgSquad *squad = (const ArmyOrgSquad *)squad_address;

    if (squad_index != ARMY_ORG_EMPTY_SLOT && (squad->flags & ARMY_ORG_FLAG_LOCKED)) {
        func_0008b234(x + 76, y + 2, alpha);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_060047A0);
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(ARMY_ORG_PANEL_ASSETS->image + 0x948));
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF3000000, 0x073FF200);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    COMBAT_DRAW_PAIR(0xF5400800, 0);
    COMBAT_DRAW_PAIR(0xF2000000, 0x000FC0FC);
    func_00087200(x + 4, y + 4, 4);
    func_00087200(x + 23, y + 4, 0);
    func_00087200(x + 4, y + 22, 5);
    if (squad_index == ARMY_ORG_EMPTY_SLOT) {
        func_0008d66c(ARMY_ORG_EMPTY_SLOT, x + 237, y + 20);
    } else {
        func_000885a8(x + 40, y + 4, squad->number & 0x7F, 2);
        func_0008d66c(squad->field_1D, x + 237, y + 20);
    }
    COMBAT_DRAW_PAIR(0xDE000000, (u32)D_801EE868);
    func_00087b30(ARMY_ORG_PANEL_ASSETS->palette + 0x420,
                  ARMY_ORG_PANEL_ASSETS->image + 0x39C8, 64, 16, 2);
    {
        CombatDrawCommand *command = g_display_list_cursor;
        u32 image = (u32)(ARMY_ORG_PANEL_ASSETS->palette + 0x440);
        g_display_list_cursor = command + 1;
        command->first = 0xFD100000;
        command->second = image;
    }

    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    func_00087200(x + 80, y + 2, 0x18);

    if (squad_index != ARMY_ORG_EMPTY_SLOT && squad->legion != ARMY_ORG_EMPTY_SLOT) {
        ArmyOrgLegion *legion = &ARMY_ORG_WORKSPACE->legions[squad->legion];
        s32 slot;
        for (slot = 0; slot < 5; slot++) {
            if (legion->squads[slot] == squad_index) {
                break;
            }
        }
        func_0008d8ec(x + 60, y + 2, legion->field_07, (u16)slot);
    }
    if (squad_index != ARMY_ORG_EMPTY_SLOT) {
        func_0008e3a4(squad_index, x + 162, y + 1);
        func_0004ef34(D_8016B070(squad->field_1E), x + 96, y + 2);
        func_0004ef34(&g_player_character_records[squad->members[squad->leader]], x + 42, y + 18);
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}
