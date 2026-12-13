#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

extern s32 D_801CE8FC;
#define SCENE_PHASE (g_battle_scene_context->phase_timer)
#define SCENE_SLOT (g_battle_scene_context->slot_6050.phase_ticks)
#define SCENE_TICKS (*(s32 *)&g_battle_scene_context->promoted_replacement)
#define SCENE_ACTOR (*(BattleRosterRecord **)&g_battle_scene_context->field_6058[0])
#define SCENE_REPLACEMENT (*(BattleRosterRecord **)&g_battle_scene_context->field_6058[4])
#define CHILD_FIELD(child,type,offset) (*(type *)((u8 *)(child) + (offset)))
#define LEVEL(child) CHILD_FIELD(child, s16, 0x34)
extern void *battle_roster_lookup_actor(unsigned index);
extern void battle_dispatch_state_selector(int);
extern void battle_actor_prepare_class_poses(u8 *, int);
extern void battle_scene_append_primary_node(void *);
extern void battle_scene_append_secondary_node(void *);
extern void battle_show_message(s8 *, int);
extern int sprintf(char *, const char *, ...);
extern int battle_find_post_battle_class_change(u8 *);
extern void func_001F0F90(void *);
extern void battle_scene_remove_secondary_node(void *);
extern void memset_00023780(void *, int);
extern char D_801E675C[];
#define CLASS_CHANGE_FORMAT (D_801E675C + 0x0)
#define SLOT_MARK(record) (*(s32 *)((record)->target_actor_index_bytes))
typedef struct { u32 fields[10]; } ActorStats;
#define STATS(record) (*(ActorStats *)&(record)->hp)
#define COPY_CHILD(type, off) \
    CHILD_FIELD(replacement->primary_children[0], type, off) = \
    CHILD_FIELD(replacement->secondary_children[0], type, off) = \
    CHILD_FIELD(actor->primary_children[0], type, off)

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
                sprintf(message, CLASS_CHANGE_FORMAT, g_player_character_records[actor->member_index].record.name, class_name);
                battle_show_message((s8 *)message, 0);
                SCENE_TICKS = 0;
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
                    COPY_CHILD(int, 4);
                    COPY_CHILD(int, 8);
                    COPY_CHILD(int, 12);
                    COPY_CHILD(u16, 0x1C);
                    COPY_CHILD(u16, 0x1E);
                    COPY_CHILD(u16, 0x20);
                    COPY_CHILD(u16, 0x28);
                    COPY_CHILD(u16, 0x2A);
                    COPY_CHILD(u16, 0x2C);
                    battle_actor_prepare_class_poses((u8 *)replacement, replacement->secondary_class_id.word);
                    battle_scene_append_primary_node(replacement->primary_children[0]);
                    battle_scene_append_secondary_node(replacement->secondary_children[0]);
                    {
                        void *primary;
                        void *secondary;
                        BattleSceneContext *scene;
                        actor->battle_flags |= 0x800;
                        replacement->battle_flags |= 0x800;
                        primary = replacement->primary_children[0];
                        secondary = replacement->secondary_children[0];
                        scene = g_battle_scene_context;
                        LEVEL(primary) = LEVEL(secondary) = 0;
                        *(BattleRosterRecord **)&scene->field_6058[0] = actor;
                        *(BattleRosterRecord **)&scene->field_6058[4] = replacement;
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
        if (SCENE_TICKS >= 10) {
            if (SCENE_TICKS < 50) {
                BattleRosterRecord *replacement = SCENE_REPLACEMENT;
                BattleRosterRecord *actor = SCENE_ACTOR;
                int level = LEVEL(replacement->primary_children[0]) + 8;
                u32 secondary;
                u32 maximum;
                if (level > 255) level = 255;
                maximum = D_801CE8FC;
                LEVEL(replacement->primary_children[0]) = level;
                secondary = LEVEL(replacement->secondary_children[0]) + maximum / 30;
                if (secondary > maximum) secondary = maximum;
                LEVEL(replacement->secondary_children[0]) = secondary;
                level = LEVEL(actor->primary_children[0]) - 8;
                if (level < 0) level = 0;
                LEVEL(actor->primary_children[0]) = level;
                {
                    int remaining = LEVEL(actor->secondary_children[0]) - D_801CE8FC / 30;
                    if (remaining < 0) remaining = 0;
                    LEVEL(actor->secondary_children[0]) = remaining;
                }
            } else {
                BattleRosterRecord *old = SCENE_ACTOR;
                func_001F0F90(old->primary_children[0]);
                battle_scene_remove_secondary_node(old->secondary_children[0]);
                memset_00023780(old, sizeof(*old));
                SCENE_PHASE = 1;
                SCENE_SLOT++;
            }
        }
        SCENE_TICKS++;
    }
}
