#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/combat_selector.h"

typedef struct {
    u8 padding[0x6048];
    int phase, field_604C, slot, ticks;
    BattleRosterRecord *actor;
    union { BattleRosterRecord *replacement; int empty_sides; } field_605C;
} BattleScene;
extern u8 *g_battle_scene_context;
extern s32 D_801CE8FC;
#define SCENE ((BattleScene *)g_battle_scene_context)
#define CHILD_FIELD(child,type,offset) (*(type *)((u8 *)(child) + (offset)))
#define LEVEL(child) CHILD_FIELD(child, s16, 0x34)
extern void *battle_roster_lookup_actor(unsigned index);
extern void func_0020BD5C(int);
extern void func_002248B0(u8 *, int);
extern void func_001F0F6C(void *);
extern void func_001F102C(void *);
extern void func_001F2E48(s8 *, int);
extern int sprintf(char *, const char *, ...);
#define SLOT_MARK(record) (*(s32 *)((record)->target_actor_index_bytes))
extern int func_00213B50(void);
extern void func_00214D30(void);
extern int func_00215134(u8 *);
extern int func_002015C8(int, int, int, int);
extern void func_0020CA68(u8 *, int, int, int, int);
extern char D_801E675C[];
#define REGENERATION_FORMAT (D_801E675C + 0x1C)

void func_0021A9B4(void)
{
    char message[128];
    BattleRosterRecord *actor;
    int index, side_one_count, side_zero_count, empty_sides;
    switch (SCENE->phase) {
    case 0: {
        BattleRosterRecord *lead;
        if (func_00213B50() &&
            (!(lead = battle_roster_find_first_side_one_with_flag_9()) ||
             !lead->hp || battle_actor_has_flag_1(lead))) {
            func_0020BD5C(3);
            break;
        }
        empty_sides = 0;
        side_zero_count = side_one_count = 0;
        SCENE->slot = 0;
        SCENE->phase = 1;
        for (index = 0; index < 20; index++) {
            BattleRosterRecord *entry = battle_roster_lookup_actor(index);
            if (!battle_actor_is_absent_or_has_flag_0(entry) && !battle_actor_has_flag_12(entry) &&
                !battle_actor_has_flag_1(entry)) {
                if (battle_actor_is_side_zero(entry)) side_zero_count++;
                else side_one_count++;
            }
        }
        if (!side_zero_count) empty_sides |= 1;
        if (!side_one_count) empty_sides |= 2;
        SCENE->field_605C.empty_sides = empty_sides;
        func_00214D30();
        {
            int slot;
            for (slot = 0; slot < 20; slot++) {
                BattleRosterRecord *entry = battle_roster_lookup_actor(slot);
                if (entry) SLOT_MARK(entry) = 0;
            }
        }
        break;
    }
    case 1:
        if (SCENE->slot < 20) {
            do {
                const u8 *name;
                actor = battle_roster_lookup_actor(SCENE->slot);
                if (actor && battle_actor_is_absent_or_has_flag_0(actor) &&
                    battle_actor_secondary_class_is_45_to_48(actor) && !battle_actor_has_flag_1(actor) &&
                    !SLOT_MARK(actor) &&
                    (!(SCENE->field_605C.empty_sides & 1) || !battle_actor_is_side_zero(actor)) &&
                    (!(SCENE->field_605C.empty_sides & 2) || !battle_actor_is_side_one(actor)) &&
                    !func_00215134((u8 *)actor)) {
                    if (battle_actor_is_side_zero(actor)) name = g_player_character_records[actor->member_index].record.name;
                    else name = g_scenario_character_records[actor->member_index].name;
                    sprintf(message, REGENERATION_FORMAT, name);
                    func_001F2E48((s8 *)message, battle_actor_is_side_zero(actor));
                    SLOT_MARK(actor) = 1;
                    actor->body_resource_key = func_002015C8(actor->primary_class_id.word, actor->secondary_class_id.word,
                                                              battle_actor_is_side_one(actor), battle_actor_is_side_one(actor));
                    func_0020CA68((u8 *)actor, 0, 0, 0, 0);
                    func_002248B0((u8 *)actor, actor->secondary_class_id.word);
                    func_001F0E64((Func001F0E64Record *)((u8 *)actor->primary_children[0] + 0x44), 0);
                    LEVEL(actor->primary_children[0]) = LEVEL(actor->secondary_children[0]) = 0;
                    actor->battle_flags &= ~1u;
                    func_001F0F6C(actor->primary_children[0]);
                    func_001F102C(actor->secondary_children[0]);
                    SCENE->ticks = 0;
                    SCENE->phase = 2;
                    SCENE->actor = actor;
                    break;
                }
                /* The loop rereads the scene pointer after publishing the slot. */
                *(s32 *)(g_battle_scene_context + 0x6050) = SCENE->slot + 1;
            } while (((BattleScene *)*(u8 **)0x801CE8BC)->slot < 20);
        }
        if (SCENE->slot >= 20) {
            func_0020BD5C(3);
        }
        break;
    case 2:
        if (SCENE->ticks >= 10) {
            if (SCENE->ticks < 50) {
                BattleRosterRecord *fading = SCENE->actor;
                int level = LEVEL(fading->primary_children[0]) + 8;
                u32 secondary;
                int hp;
                u32 maximum;
                if (level > 255) level = 255;
                maximum = D_801CE8FC;
                LEVEL(fading->primary_children[0]) = level;
                secondary = LEVEL(fading->secondary_children[0]) + maximum / 30;
                if (secondary > maximum) secondary = maximum;
                LEVEL(fading->secondary_children[0]) = secondary;
                hp = fading->hp + (u16)((u32)fading->max_hp / 30);
                if (hp > fading->max_hp) hp = fading->max_hp;
                fading->hp = hp;
            } else {
                BattleRosterRecord *fading = SCENE->actor;
                LEVEL(fading->primary_children[0]) = 255;
                LEVEL(fading->secondary_children[0]) = D_801CE8FC;
                fading->hp = fading->max_hp;
                SCENE->phase = 1;
                SCENE->slot++;
            }
        }
        SCENE->ticks++;
    }
}
