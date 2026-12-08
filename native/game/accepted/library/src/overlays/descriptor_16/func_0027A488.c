#include "game/battle_record_flag.h"
#include "game/battle_roster_record.h"
#include "game/ovl16_members.h"

typedef struct { u8 index, flags; u8 pad[2]; float angle, distance; } Side;
typedef struct { u8 flags, terrain, hour, pad; Side first, second; } Clash;

extern Clash g_battle_clash_descriptor;

typedef BattleRosterRecord RosterRow;
typedef struct { u8 prefix[0x1C4]; RosterRow rows[20]; } SceneRoster;
extern SceneRoster *g_battle_scene_context;
extern RosterRow *D_8022D130[];
extern u8 D_801CA534[], g_player_character_records[], g_player_soldier_pool[];
extern u8 class_get_leadership(int, int);
extern void memset_00023780(void *, int);
extern void func_001F0F6C(void *);
extern void func_001F102C(void *);
extern void func_001F114C(void *);
typedef struct {
    u8 unk00[0x36];
    u16 items[4];
    u8 unk3E[2];
    u32 flags;
    u8 unk44[4];
    s32 unk48;
    s32 cls;
    u8 unk50[4];
    s32 unk54;
    s32 unk58;
    u8 unk5C[0x14];
    s32 actsMax;
} BattleUnit;

extern void func_0020CB64(BattleUnit *, BattleUnit *);
extern u16 func_0020C448(void *);
extern int battle_actor_has_flag_10(void *);
extern s32 func_002015C8(s32, s32, s32, s32);
extern void func_00207658(s32 *, s32 *, s32 *, s32 *, s32 *, u32);
extern void func_002073CC(s32, s32);

static inline s16 member_part(s16 slot)
{
    SquadRec *squad = &g_squad_records[g_battle_side0_source];
    u8 id = squad->members[(s16)slot];
    s16 part;
    if (id < 100) part = 0;
    else part = id - 99;
    return part;
}

void func_0027A488(void)
{
    s32 classes[18];
    s32 variants[18];
    u32 keys[18];
    s32 tags[18];
    s32 flagsA[18];
    s32 flagsB[18];
    s32 member_slot;
    u32 actorIndex = 0;
    s32 final_actor_index;
    s32 child_index;
    s32 special;
    SquadRec *squad;
    RosterRow *actor;
    RosterRow *candidate;
    RosterRow *current;
    u32 count;
    u32 actor_or_resource_index;
    u32 index;
    u32 shift;
    u32 key;
    s32 tag;
    s32 resource_flag_a;
    s32 resource_flag_b;
    u32 run;

    u8 *scene = (u8 *)g_battle_scene_context;
    SceneRoster *rosterBase;
    *(u8 **)(scene + 0x5124) = D_801CA534;
    *(s32 *)(scene + 0x5128) = -4560;
    *(s32 *)(scene + 0x512C) = -4560;
    *(s32 *)(scene + 0x5130) = -4560;
    func_001F0F6C(scene + 0x5124);
    rosterBase = g_battle_scene_context;
    actor = D_8022D130[actorIndex] = rosterBase->rows;
    memset_00023780(actor, sizeof(*actor));
    actor->member_index = 0;
    actor->primary_class_id.word = 77;
    actor->level = 1;
    actor->secondary_class_id.word = 77;
    actor->max_hp = 1;
    actor->hp = 1;
    actor->strength = 1;
    actor->vitality = 1;
    actor->intelligence = 1;
    actor->mentality = 1;
    actor->agility = 1;
    actor->dexterity = 1;
    actor->element = 1;
    actor->luck = 1;
    actor->alignment = 1;
    actor->equipment_slot_0 = 123;
    actor->equipment_slot_1 = 0;
    actor->equipment_slot_2 = 0;
    actor->equipment_slot_3 = 0;
    actor->experience = 0;
    actor->battle_flags |= 0x200;
    D_8022D130[actorIndex]->battle_flags |= 0x100;
    D_8022D130[actorIndex]->formation_column = 0;
    D_8022D130[actorIndex]->formation_row = 0;
    func_0020CBDC(D_8022D130[actorIndex], 0);
    for (child_index = 0; child_index < 3; child_index++) {
        if (D_8022D130[actorIndex]->primary_children[child_index]) func_001F0F6C(D_8022D130[actorIndex]->primary_children[child_index]);
        if (D_8022D130[actorIndex]->secondary_children[child_index]) func_001F102C(D_8022D130[actorIndex]->secondary_children[child_index]);
    }
    special = 0;
    actorIndex++;
    for (member_slot = 0; member_slot < 5; member_slot++, actorIndex++) {
        u8 position;
        s16 part;
        squad = &g_squad_records[g_battle_side0_source];
        if (squad->members[member_slot] == 0) {
            D_8022D150[member_slot] = 0;
            D_8022D130[actorIndex] = 0;
            continue;
        }
        *(RosterRow *volatile *)&D_8022D130[actorIndex] = &g_battle_scene_context->rows[actorIndex];
        /* The first side's index overlaps the squad selector at 0x801976DC. */
        /* The first side's index overlaps the squad selector at 0x801976DC. */
        if (g_battle_clash_descriptor.first.index < 30) {
            part = member_part(member_slot);
            D_8022D150[member_slot] = part == 0 ?
                g_player_character_records + squad->members[member_slot] * 0x38 : g_player_soldier_pool;
        }
        position = squad->unk07[member_slot];
        if (member_slot == 0) position = 7;
        part = member_part(member_slot);
        if (part == 0) {
            if (g_battle_side0_source < 30) battle_roster_init_actor_from_army_member(D_8022D130[actorIndex], squad->members[member_slot]);
            D_8022D130[actorIndex]->battle_flags &= ~0x500;
            D_8022D130[actorIndex]->formation_column = 2 - (u8)(position % 3);
            D_8022D130[actorIndex]->formation_row = 8 - (u8)(position / 3);
            func_0020CBDC(D_8022D130[actorIndex], 0);
            if (battle_actor_has_flag_9(D_8022D130[actorIndex]) &&
                class_get_leadership(D_8022D130[actorIndex]->primary_class_id.bytes.low,
                               D_8022D130[actorIndex]->secondary_class_id.bytes.low) == 2) special = 1;
        } else {
            u8 *member;
            if (g_battle_side0_source < 30) battle_roster_init_actor_from_army_member(D_8022D130[actorIndex], 0);
            member = D_8022D150[member_slot];
            D_8022D130[actorIndex]->battle_flags &= ~0x500;
            D_8022D130[actorIndex]->formation_column = 2 - (u8)(position % 3);
            D_8022D130[actorIndex]->formation_row = 8 - (u8)(position / 3);
            D_8022D130[actorIndex]->member_index = squad->members[member_slot];
            D_8022D130[actorIndex]->hp = *(u16 *)((s32)member + ((s32)part << 1) + 2);
            D_8022D130[actorIndex]->max_hp = *(u16 *)(member + 2);
            if ((member + part)[0xF3] & 4) D_8022D130[actorIndex]->battle_flags |= 2;
            func_0020CBDC(D_8022D130[actorIndex], special);
            func_0020CB64((BattleUnit *)D_8022D130[actorIndex],
                          (BattleUnit *)battle_roster_find_first_side_zero_with_flag_9());
        }
        for (child_index = 0; child_index < 3; child_index++) {
            if (D_8022D130[actorIndex]->primary_children[child_index]) func_001F0F6C(D_8022D130[actorIndex]->primary_children[child_index]);
            if (D_8022D130[actorIndex]->secondary_children[child_index]) func_001F102C(D_8022D130[actorIndex]->secondary_children[child_index]);
        }
    }
    count = 0;
    for (actor_or_resource_index = 0; actor_or_resource_index < 6; actor_or_resource_index++) {
        candidate = D_8022D130[actor_or_resource_index];
        if (!candidate) continue;
        tag = func_0020C448(candidate);
        resource_flag_b = battle_actor_is_side_one(D_8022D130[actor_or_resource_index]);
        resource_flag_a = battle_actor_has_flag_10(D_8022D130[actor_or_resource_index]);
        for (index = 0; index < count; index++) {
            if (D_8022D130[actor_or_resource_index]->primary_class_id.word == classes[index] && tag == tags[index] &&
                resource_flag_a == flagsA[index] && resource_flag_b == flagsB[index]) break;
        }
        if (index < count) continue;
        index = 0;
        key = func_002015C8(D_8022D130[actor_or_resource_index]->primary_class_id.word, D_8022D130[actor_or_resource_index]->secondary_class_id.word, resource_flag_a, resource_flag_b);
        for (; index < count; index++) {
            if (key < keys[index]) break;
        }
        for (shift = count; shift > index; shift--) {
            classes[shift] = classes[shift - 1];
            variants[shift] = variants[shift - 1];
            keys[shift] = keys[shift - 1];
            tags[shift] = tags[shift - 1];
            flagsA[shift] = flagsA[shift - 1];
            flagsB[shift] = flagsB[shift - 1];
        }
        classes[shift] = D_8022D130[actor_or_resource_index]->primary_class_id.word;
        variants[shift] = D_8022D130[actor_or_resource_index]->secondary_class_id.word;
        keys[shift] = key;
        tags[shift] = tag;
        flagsA[shift] = resource_flag_a;
        flagsB[shift] = resource_flag_b;
        count++;
    }

    if (count) {
        for (actor_or_resource_index = 0; actor_or_resource_index < count; actor_or_resource_index += run) {
            for (run = 1; run < count; run++) {
                if (keys[actor_or_resource_index + run] != keys[actor_or_resource_index]) break;
            }
            func_00207658(&classes[actor_or_resource_index], &variants[actor_or_resource_index],
                &flagsB[actor_or_resource_index], &flagsA[actor_or_resource_index], &tags[actor_or_resource_index], run);
        }
        func_002073CC(5, 0);
        for (final_actor_index = 0; final_actor_index < 6; final_actor_index++) {
            current = D_8022D130[final_actor_index];
            if (current) func_001F114C(current);
        }
    }
}
