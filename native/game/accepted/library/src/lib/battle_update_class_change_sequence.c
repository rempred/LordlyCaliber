#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/battle_scene_steps.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

typedef struct {
    u8 pad_00[4];
    s32 scaled_x, scaled_y, scaled_z;
    u8 pad_10[0xC];
    u16 x, y, z;
    u8 pad_22[6];
    u16 initial_x, initial_y, initial_z;
    u8 pad_2E[6];
    s16 fade_level;
} ClassChangeChild;

typedef struct {
    ClassChangeChild *primary[3];
    ClassChangeChild *secondary[3];
} ClassChangeChildren;

typedef struct {
    s32 ticks;
    BattleRosterRecord *actor;
    BattleRosterRecord *replacement;
} ClassChangeState;

typedef struct {
    u32 fields[10];
} ActorStats;

extern s32 D_801CE8FC;
extern void *battle_roster_lookup_actor(unsigned index);
extern void battle_dispatch_state_selector(int);
extern void battle_actor_prepare_class_poses(u8 *, int);
extern void battle_scene_append_primary_node(void *);
extern void battle_scene_append_secondary_node(void *);
extern void battle_show_message(s8 *, int);
extern int sprintf(char *, const char *, ...);
extern void battle_scene_remove_secondary_node(void *);
extern void bzero(void *, int);
extern const char D_801E675C[];

#define SCENE_PHASE (g_battle_scene_context->phase_timer)
#define SCENE_SLOT (g_battle_scene_context->slot_6050.phase_ticks)
#define CLASS_CHANGE ((ClassChangeState *)&g_battle_scene_context->promoted_replacement)
#define SLOT_MARK(record) (*(s32 *)((record)->target_actor_index_bytes))
#define STATS(record) (*(ActorStats *)&(record)->hp)

void battle_update_class_change_sequence(void)
{
    char message[128];
    int index;

    switch (SCENE_PHASE) {
    case 0:
        SCENE_SLOT = 0;
        SCENE_PHASE = 1;
        for (index = 0; index < 20; index++) {
            BattleRosterRecord *entry = battle_roster_lookup_actor(index);
            if (!battle_actor_is_absent_or_has_flag_0(entry)) SLOT_MARK(entry) = 0;
        }
        break;
    case 1:
        while (SCENE_SLOT < 20) {
            BattleRosterRecord *actor = battle_roster_lookup_actor(SCENE_SLOT);
            int new_class = battle_find_post_battle_class_change((u8 *)actor);
            if (!battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_is_side_one(actor) &&
                !battle_actor_has_flag_12(actor) && !battle_actor_has_flag_1(actor) &&
                !battle_actor_secondary_class_is_one(actor) && new_class && !SLOT_MARK(actor)) {
                unsigned slot;
                const u8 *class_name = class_get_name((u8)new_class, (u8)new_class);
                sprintf(message, D_801E675C, g_player_character_records[actor->member_index].record.name,
                        class_name);
                battle_show_message((s8 *)message, 0);
                CLASS_CHANGE->ticks = 0;
                SCENE_PHASE = 2;
                for (slot = 0; (int)slot < 20; slot++) {
                    BattleRosterRecord *replacement = &g_battle_scene_context->roster[slot];
                    if (replacement->primary_class_id.word) continue;
                    battle_roster_init_actor_from_army_member(replacement, actor->member_index);
                    STATS(replacement) = STATS(actor);
                    SLOT_MARK(replacement) = 1;
                    if (replacement->primary_class_id.word == replacement->secondary_class_id.word) {
                        g_player_character_records[replacement->member_index].record.primary_class_id = new_class;
                        replacement->primary_class_id.word = new_class;
                    }
                    replacement->secondary_class_id.word = new_class;
                    g_player_character_records[replacement->member_index].record.secondary_class_id = new_class;
                    replacement->formation_row = actor->formation_row;
                    replacement->formation_column = actor->formation_column;
                    battle_roster_setup_actor_at_formation_position(replacement, 0);
                    {
                        ClassChangeChildren *src = (ClassChangeChildren *)actor;
                        ClassChangeChildren *dst = (ClassChangeChildren *)replacement;

                        dst->primary[0]->scaled_x = dst->secondary[0]->scaled_x = src->primary[0]->scaled_x;
                        dst->primary[0]->scaled_y = dst->secondary[0]->scaled_y = src->primary[0]->scaled_y;
                        dst->primary[0]->scaled_z = dst->secondary[0]->scaled_z = src->primary[0]->scaled_z;
                        dst->primary[0]->x = dst->secondary[0]->x = src->primary[0]->x;
                        dst->primary[0]->y = dst->secondary[0]->y = src->primary[0]->y;
                        dst->primary[0]->z = dst->secondary[0]->z = src->primary[0]->z;
                        dst->primary[0]->initial_x = dst->secondary[0]->initial_x = src->primary[0]->initial_x;
                        dst->primary[0]->initial_y = dst->secondary[0]->initial_y = src->primary[0]->initial_y;
                        dst->primary[0]->initial_z = dst->secondary[0]->initial_z = src->primary[0]->initial_z;
                    }
                    battle_actor_prepare_class_poses((u8 *)replacement, replacement->secondary_class_id.word);
                    battle_scene_append_primary_node(replacement->primary_children[0]);
                    battle_scene_append_secondary_node(replacement->secondary_children[0]);
                    {
                        ClassChangeChild *primary;
                        ClassChangeChild *secondary;
                        ClassChangeState *state;

                        actor->battle_flags |= 0x800;
                        replacement->battle_flags |= 0x800;
                        primary = replacement->primary_children[0];
                        secondary = replacement->secondary_children[0];
                        state = CLASS_CHANGE;
                        primary->fade_level = secondary->fade_level = 0;
                        state->actor = actor;
                        state->replacement = replacement;
                    }
                    break;
                }
                break;
            }
            SCENE_SLOT++;
        }
        if (SCENE_SLOT >= 20) battle_dispatch_state_selector(12);
        break;
    case 2:
        if (CLASS_CHANGE->ticks >= 10) {
            if (CLASS_CHANGE->ticks < 50) {
                ClassChangeChildren *replacement = (ClassChangeChildren *)CLASS_CHANGE->replacement;
                ClassChangeChildren *actor = (ClassChangeChildren *)CLASS_CHANGE->actor;
                int level = replacement->primary[0]->fade_level + 8;
                u32 secondary;
                u32 maximum;
                if (level > 255) level = 255;
                maximum = D_801CE8FC;
                replacement->primary[0]->fade_level = level;
                secondary = replacement->secondary[0]->fade_level + maximum / 30;
                if (secondary > maximum) secondary = maximum;
                replacement->secondary[0]->fade_level = secondary;
                level = actor->primary[0]->fade_level - 8;
                if (level < 0) level = 0;
                actor->primary[0]->fade_level = level;
                {
                    int remaining = actor->secondary[0]->fade_level - D_801CE8FC / 30;
                    if (remaining < 0) remaining = 0;
                    actor->secondary[0]->fade_level = remaining;
                }
            } else {
                BattleRosterRecord *old = CLASS_CHANGE->actor;
                func_001F0F90(old->primary_children[0]);
                battle_scene_remove_secondary_node(old->secondary_children[0]);
                bzero(old, sizeof(*old));
                SCENE_PHASE = 1;
                SCENE_SLOT++;
            }
        }
        CLASS_CHANGE->ticks++;
    }
}
