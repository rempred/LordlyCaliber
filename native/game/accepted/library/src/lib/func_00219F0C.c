#include "common/types.h"
#include "game/battle_predicates.h"
#include "game/battle_record_flag.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"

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
extern int func_00219730(u8 *);
extern void func_001F0F90(void *);
extern void func_001F1050(void *);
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

void func_00219F0C(void)
{
    char message[128];
    int index;
    switch (SCENE->phase) {
    case 0:
        SCENE->slot = 0;
        SCENE->phase = 1;
        for (index = 0; index < 20; index++) {
            BattleRosterRecord *entry = battle_roster_lookup_actor(index);
            if (!battle_actor_is_absent_or_has_flag_0(entry)) SLOT_MARK(entry) = 0;
        }
        break;
    case 1:
        while (SCENE->slot < 20) {
            BattleRosterRecord *actor = battle_roster_lookup_actor(SCENE->slot);
            int new_class = func_00219730((u8 *)actor);
            if (!battle_actor_is_absent_or_has_flag_0(actor) && !battle_actor_is_side_one(actor) &&
                !battle_actor_has_flag_12(actor) && !battle_actor_has_flag_1(actor) &&
                !battle_actor_secondary_class_is_one(actor) && new_class && !SLOT_MARK(actor)) {
                unsigned slot;
                const u8 *class_name = class_get_name((u8)new_class, (u8)new_class);
                sprintf(message, CLASS_CHANGE_FORMAT, g_player_character_records[actor->member_index].record.name, class_name);
                func_001F2E48((s8 *)message, 0);
                SCENE->ticks = 0;
                SCENE->phase = 2;
                for (slot = 0; (int)slot < 20; slot++) {
                    BattleRosterRecord *replacement = (BattleRosterRecord *)(g_battle_scene_context + (slot * 0xF8 + 0x1C4));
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
                    func_0020CBDC(replacement, 0);
                    COPY_CHILD(int, 4);
                    COPY_CHILD(int, 8);
                    COPY_CHILD(int, 12);
                    COPY_CHILD(u16, 0x1C);
                    COPY_CHILD(u16, 0x1E);
                    COPY_CHILD(u16, 0x20);
                    COPY_CHILD(u16, 0x28);
                    COPY_CHILD(u16, 0x2A);
                    COPY_CHILD(u16, 0x2C);
                    func_002248B0((u8 *)replacement, replacement->secondary_class_id.word);
                    func_001F0F6C(replacement->primary_children[0]);
                    func_001F102C(replacement->secondary_children[0]);
                    {
                        void *primary;
                        void *secondary;
                        BattleScene *scene;
                        actor->battle_flags |= 0x800;
                        replacement->battle_flags |= 0x800;
                        primary = replacement->primary_children[0];
                        secondary = replacement->secondary_children[0];
                        scene = SCENE;
                        LEVEL(primary) = LEVEL(secondary) = 0;
                        scene->actor = actor;
                        scene->field_605C.replacement = replacement;
                    }
                    break;
                }
                break;
            }
            SCENE->slot++;
        }
        if (SCENE->slot >= 20) func_0020BD5C(12);
        break;
    case 2:
        if (SCENE->ticks >= 10) {
            if (SCENE->ticks < 50) {
                BattleRosterRecord *replacement = SCENE->field_605C.replacement;
                BattleRosterRecord *actor = SCENE->actor;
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
                BattleRosterRecord *old = SCENE->actor;
                func_001F0F90(old->primary_children[0]);
                func_001F1050(old->secondary_children[0]);
                memset_00023780(old, sizeof(*old));
                SCENE->phase = 1;
                SCENE->slot++;
            }
        }
        SCENE->ticks++;
    }
}
