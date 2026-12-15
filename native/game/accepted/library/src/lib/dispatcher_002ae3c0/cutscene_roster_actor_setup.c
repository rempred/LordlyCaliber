/*
 * Prepare the battle roster and bind a qualifying row to an anchor actor.
 * Clone the anchor for additional children and use the row's class and
 * equipment to prepare each cutscene pose.
 */
#include "common/bcopy.h"
#include "common/types.h"
#include "game/battle_record_flag.h"
#include "game/battle_scene.h"
#include "game/cutscene_scene.h"
#include "game/equipment_data.h"

typedef union AnimationSeedWord {
    u32 bits;
    float copyView;
} AnimationSeedWord;

typedef struct BriefingActor {
    u8 pad000[0xE4];
    s32 slot;
    s32 field0E8;
    s32 field0EC;
    s32 field0F0;
    s32 sequenceTimer;
    s32 sequenceFlags;
    u8 pad0FC[0x20];
    float x;
    float y;
    float z;
    u8 pad128[0x0C];
    u16 state;
    u8 pad136[2];
    u16 animation;
    u16 field13A;
    u8 pad13C;
    u8 active;
    u8 pad13E[7];
    u8 field145;
    u8 field146;
    u8 rowIndex;
    u8 pad148;
    u8 sourceIndex;
    u8 pad14A[6];
} BriefingActor;

extern u8 D_8022A7F0;

void battle_art_load_scene_tables(void);
void func_00205220(void);
void func_00204F24(void);
void func_002057A0(void);
void battle_scene_prepare_roster(int selector);
s32 battle_actor_secondary_class_is_10_25_or_123(void *row);
void *resource_alloc(u32 size);
void func_00207658(s32 *, s32 *, s32 *, s32 *, s32 *, u32);
struct PoseActor;
u8 func_0029E218(struct PoseActor *actor);

void func_002B8610(void) {
    BattleSceneContext *context;
    battle_art_load_scene_tables();
    context = resource_alloc(sizeof(*context));
    g_battle_scene_context = context;
    bzero(context, sizeof(*context));
    g_battle_command_stream = (BattleCommandStream *)g_battle_scene_context->field_57E0;
    func_00205220();
    func_00204F24();
    func_002057A0();
    battle_scene_prepare_roster(D_8022A7F0);
}

static void func_002B867C(BattleRosterRecord *row, s32 rowIndex, s32 mode, s32 primary_class,
                  s32 secondary_class, u8 anchor, s16 initialAnimation)
{
    s32 slots[3];
    s32 tag;
    u32 anchorSlot;
    u32 anchorOffset;
    AnimationSeedWord seed;
    AnimationSeedWord animationWord;
    u16 animation;
    s32 cloneSlot = 0;
    BriefingActor *actor = 0;
    BriefingActor *previous = 0;
    s32 ordinal;

    seed.bits = (u16)initialAnimation;
    if (battle_actor_secondary_class_is_10_25_or_123(row) == 1) {
        CutsceneSceneManager *scene = g_cutscene_scene_manager;

        for (cloneSlot = 0; cloneSlot < 28; cloneSlot++) {
            if (scene->actors[cloneSlot] == 0) {
                break;
            }
        }
    }

    ordinal = 0;
    anchorSlot = (u8)anchor;
    anchorOffset = anchorSlot * sizeof(BriefingActor *);
    /* Preserve the seed bits while giving KMC the retail setup order. */
    animationWord.copyView = seed.copyView;
    animation = (u16)animationWord.bits;
    do {
        if (row->primary_children[ordinal] != 0) {
            s32 actorSlot, actor_primary_class, actor_secondary_class;
            u16 modeHalf;
            u8 modeByte, actorRow;

            if (ordinal == 0) {
                slots[ordinal] = anchorSlot;
                actor = *(BriefingActor **)((u8 *)g_cutscene_scene_manager->actors + anchorOffset);
            } else {
                float x, z;

                slots[ordinal] = cloneSlot;
                actor = resource_alloc(sizeof(*actor));
                /* The retail write uses the scan result even when it reaches 28. */
                g_cutscene_scene_manager->actors[cloneSlot] = actor;
                bzero(actor, sizeof(*actor));
                *actor = *previous;
                x = actor->x - 8.0f;
                z = actor->z + 8.0f;
                actor->x = x;
                actor->z = z;
            }

            actorSlot = slots[ordinal];
            actor_primary_class = primary_class;
            actor_secondary_class = secondary_class;
            actor->field145 = 1;
            actor->active = 1;
            modeHalf = (u16)mode;
            modeByte = (u8)mode;
            actorRow = (u8)rowIndex;
            actor->animation = animation;
            actor->state = animation;
            actor->rowIndex = actorRow;
            actor->sourceIndex = ordinal;
            actor->sequenceFlags = 0;
            actor->sequenceTimer = 0;
            actor->slot = actorSlot;
            actor->field0E8 = actor_primary_class;
            actor->field0EC = actor_secondary_class;
            actor->field13A = modeHalf;
            actor->field146 = modeByte;
            tag = (u16)equipment_find_weapon(row->equipment_slot_0, row->equipment_slot_1,
                                    row->equipment_slot_2, row->equipment_slot_3);
            func_00207658(&primary_class, &secondary_class, &mode, &mode, &tag, 1);
            func_0029E218((struct PoseActor *)actor);
            previous = actor;
        }

        animation += 0x32;
        ordinal++;
    } while (ordinal < 3);
}

s32 func_002B88C8(s16 anchor, s16 animation)
{
    s32 rowIndex = 0;
    u8 anchorByte = (u8)anchor;

    do {
        BattleRosterRecord *row = &g_battle_scene_context->roster[rowIndex];

        if (row->primary_class_id.word != 0 && battle_actor_is_side_one(row) == 0 &&
            battle_actor_has_flag_9(row) != 0 &&
            g_cutscene_scene_manager->actors[anchor] != 0) {
            func_002B867C(row, rowIndex, row->formation_row < 4, row->primary_class_id.word,
                          row->secondary_class_id.word, anchorByte, animation);
            return 0;
        }
        rowIndex++;
    } while (rowIndex < 20);

    return 0;
}

static const u32 s_tail_padding[2] = { 0 };
