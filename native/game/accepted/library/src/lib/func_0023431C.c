#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/class_field_lookups.h"

typedef struct BattleChild {
    u8 unknown00[0x18];
    s32 resource_18;
    u8 unknown1C[0x28];
    s32 resource_44;
} BattleChild;

extern u8 *g_battle_scene_context;
extern s32 func_0022257C(void *resource, s32 command, s32 *out);
extern void func_0021D25C(s32, s32, void *, s32, s32);
extern void func_0021D230(s32, s32, void *, s32);
extern u8 func_0020D434(s32);
extern s32 battle_actor_has_flag_10(void *);
extern s32 func_002015C8(s32, s32, s32, s32);
extern void func_002248B0(u8 *, s32);

static inline void change_secondary_class(BattleRosterRecord *actor, int new_class)
{
    BattleChild *child;
    int resource_flag;
    int resource_key;

    if (actor->secondary_class_id.word == actor->primary_class_id.word) {
        actor->primary_class_id.word = new_class;
    }
    actor->secondary_class_id.word = new_class;
    actor->equipment_slot_0 = D_8016DF88(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_1 = D_8016DFDC(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_2 = D_8016E030(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->equipment_slot_3 = D_8016E084(actor->primary_class_id.bytes.low, (u8)new_class);
    actor->action_limit = (u8)D_8016E338(actor->primary_class_id.bytes.low,
                                          actor->secondary_class_id.bytes.low,
                                          func_0020D434(actor->formation_row));
    resource_flag = battle_actor_is_side_one(actor);
    resource_key = func_002015C8(actor->primary_class_id.word, new_class,
                              resource_flag, battle_actor_has_flag_10(actor));
    child = actor->primary_children[0];
    actor->body_resource_key = resource_key;
    child->resource_44 = resource_key;
    child->resource_18 = resource_key;
    func_002248B0((u8 *)actor, new_class);
}

void func_0023431C(BattleRosterRecord *actor, int time, int new_class)
{
    int slot;
    u8 *resource = (u8 *)actor->primary_children[0] + 0x44;

    time += func_0022257C(resource, 0x11, 0);
    time += func_0022257C(resource, 0x12, 0);
    for (slot = 0; slot < 20; ++slot) {
        int offset = slot * sizeof(BattleRosterRecord) + 0x1C4;
        BattleRosterRecord *row = (BattleRosterRecord *)(g_battle_scene_context + offset);
        if (row->primary_class_id.word == 0) {
            break;
        }
    }
    func_0021D25C(0x39, time, actor, new_class, slot);
    func_0021D230(0x3A, time + 35, actor, slot);
    change_secondary_class(actor, new_class);
    actor->scheduled_time = time + 35;
}
