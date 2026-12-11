#include "game/battle_roster_record.h"
#include "game/battle_record_flag.h"
#include "game/class_field_lookups.h"

#include "game/cold_boot_task.h"
#include "game/combat_selector.h"
void func_0020CA68(u8 *, int, int, int, int);
int func_0020C120(void *);
int battle_roster_find_actor_index(void *);
s32 func_002015C8(s32, s32, s32, s32);
s32 battle_formation_column_to_world_z(s32);
s32 battle_formation_row_to_world_x(s32);
int rand(void);
extern int D_801CEDFC[][2];

void func_002418A8(BattleRosterRecord *actor, u8 mode)
{
    s32 primary = actor->primary_class_id.word;
    s32 secondary = actor->secondary_class_id.word;
    u32 index;
    actor->element = rand() % 4 + 1;
    switch (battle_roster_find_actor_index(actor)) {
    case 0:
        actor->formation_row = 1;
        actor->formation_column = -1;
        actor->world_x = battle_formation_row_to_world_x(actor->formation_row);
        actor->world_z = battle_formation_column_to_world_z(actor->formation_column);
        actor->battle_flags |= 0x100;
        break;
    case 1:
        actor->formation_row = 3;
        actor->formation_column = 1;
        actor->world_x = -24;
        actor->world_z = 0;
        break;
    case 2:
        actor->formation_row = -2;
        actor->formation_column = 1;
        actor->world_x = -194;
        actor->world_z = 0;
        actor->battle_flags |= 0x100;
        if (mode) actor->battle_flags |= 0x400;
        break;
    }
    ((u8 *)actor)[0xAB] = ((u8 *)actor)[0xAC] = 0xFF;
    *(s32 *)actor->world_y_bytes = 0;
    actor->body_resource_key = func_002015C8(primary, secondary, battle_actor_is_side_one(actor), battle_actor_is_side_one(actor));
    if (!actor->equipment_slot_0) actor->equipment_slot_0 = class_get_default_equipment_slot_0(primary & 255, secondary & 255);
    if (!actor->equipment_slot_1) actor->equipment_slot_1 = class_get_default_equipment_slot_1(primary & 255, secondary & 255);
    if (!actor->equipment_slot_2) actor->equipment_slot_2 = class_get_default_equipment_slot_2(primary & 255, secondary & 255);
    if (!actor->equipment_slot_3) actor->equipment_slot_3 = class_get_default_equipment_slot_3(primary & 255, secondary & 255);
    if (actor->equipment_slot_0 == 0xF3) actor->equipment_slot_0 += actor->element;
    if (actor->equipment_slot_1 == 0xF3) actor->equipment_slot_1 += actor->element;
    if (actor->equipment_slot_2 == 0xF3) actor->equipment_slot_2 += actor->element;
    if (actor->equipment_slot_3 == 0xF3) actor->equipment_slot_3 += actor->element;
    if (battle_actor_secondary_class_is_one(actor)) {
        s32 (*off)[2];
        s32 pair;
        for (pair = 0, off = D_801CEDFC; pair < 3; pair++, off++)
            func_0020CA68((u8 *)actor, pair, (*off)[0], 0, (*off)[1]);
    } else if (func_0020C120(actor)) {
        s32 dx, dz;
        if (battle_actor_is_side_zero(actor)) { dx = -8; dz = 8; }
        else { dx = 8; dz = -8; }
        func_0020CA68((u8 *)actor, 0, 0, 0, 0);
        func_0020CA68((u8 *)actor, 1, dx, 0, dz);
        ((u8 *)actor->primary_children[1])[0x8C] = ((u8 *)actor->secondary_children[1])[0x8C] = 1;
    } else {
        func_0020CA68((u8 *)actor, 0, 0, 0, 0);
    }
    for (index = 0; index < 3; index++) {
        u8 *child = actor->primary_children[index];
        if (child) {
            child[0x37] = 1;
            func_001F0E64((Func001F0E64Record *)((u8 *)actor->primary_children[index] + 0x44), 0);
        }
    }
}
