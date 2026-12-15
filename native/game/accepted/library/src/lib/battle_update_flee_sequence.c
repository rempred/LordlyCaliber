/*
 * Show the fleeing actor's class name, move and fade its child sprites,
 * then rebuild the battle commands and write the roster back.
 */
#include "common/bcopy.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_scene.h"
#include "game/class_field_lookups.h"
#include "game/combat_selector.h"
#include "game/cutscene_panels.h"

typedef struct TerminalBridgeState TerminalBridgeState;

typedef struct BattleChild {
    u8 prefix[0x1C];
    s16 current_x;
    s16 current_y;
    s16 current_z;
    u8 field_22[0x22];
    Func001F0E64Record pose;
} BattleChild;

/* Each primary slot's corresponding secondary slot is three pointers later. */
typedef struct BattleChildSlotPair {
    void *primary;
    void *intervening_slots[2];
    void *secondary;
} BattleChildSlotPair;

extern s32 D_801CE8C4;
extern const char D_801E675C[];
#define FLEE_FORMAT (D_801E675C + 0x10)

extern void func_0021EAF0(TerminalBridgeState *state);
extern void battle_show_message(s8 *text, s32 side);
extern float func_001FF7EC(s16 x, s16 z);
extern float battle_art_get_movement_speed_1(s32 source_art, s32 owner_context);
extern void battle_build_command_stream(void);
extern void battle_dispatch_state_selector(s32 selector);
extern void battle_roster_write_back_members(void);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *resource);
extern s32 sprintf(char *buffer, const char *format, ...);
extern s32 rand(void);

#define SCENE g_battle_scene_context

void func_0021A5C8(void)
{
    s8 message[0x80];
    BattleRosterRecord *actor;
    BattleSceneContext *snapshot;
    u8 saved_resolution_byte;
    s32 phase = SCENE->phase_timer;
    switch (phase) {
    case 0: {
        BattleRosterRecord *lead = (BattleRosterRecord *)battle_roster_find_first_side_one();
        sprintf((char *)message, FLEE_FORMAT, class_get_name(lead->primary_class_id.bytes.low,
                                                           lead->secondary_class_id.bytes.low));
        battle_show_message(message, 0);
        SCENE->slot_6050.phase_ticks = 60;
        SCENE->phase_timer++;
        break;
    }
    case 1:
        if (--SCENE->slot_6050.phase_ticks) {
            s32 child_index;
            void **child_slot;
            actor = (BattleRosterRecord *)battle_roster_find_first_side_one();
            func_0021EAF0((TerminalBridgeState *)actor);
            child_index = 0;
            for (; child_index < 3; child_index++) {
                BattleChild *child = actor->primary_children[child_index];

                if (child != 0) {
                    s32 selector = (s16)child->pose.field_04;
                    if (selector == 0x20) {
                        func_001F0E64(&child->pose, 0x21);
                        child = actor->primary_children[child_index];
                        selector = (s16)child->pose.field_04;
                    }
                    if (selector == 0x22) {
                        func_001F0E64(&child->pose, 0x23);
                    }
                }
            }

            {
                u32 random_index = 0;
                do {
                    BattleChild *child = actor->primary_children[random_index];

                    if (child != 0) {
                        s16 selector = child->pose.field_04;
                        s32 start_pose = 0;

                        if (selector < 5 || (u16)(selector - 0x32) < 5U) {
                            start_pose = 1;
                        }
                        if (start_pose) {
                            u32 first, second, third;
                            u32 quotient;
                            BattleChild *offset_child;

                            func_001F0E64(&((BattleChild *)actor->primary_children[random_index])->pose, 11);
                            first = rand();
                            second = rand();
                            third = rand();
                            first <<= 18;
                            first &= 0x0C000000u;
                            second <<= 15;
                            first |= second;
                            first |= third;
                            offset_child = actor->primary_children[random_index];
                            /* Keep the random word live while computing the offset. */
                            quotient = first / 20U;
                            first -= quotient * 20U;
                            offset_child->pose.field_08 = first;
                        }
                    }
                    random_index++;
                } while (random_index < 3);

            }
            if ((s16)((BattleChild *)actor->primary_children[0])->pose.field_04 == 11) {
                u32 moved_count = 0;
                s32 distance = (s32)(battle_art_get_movement_speed_1(actor->primary_class_id.word,
                                                    actor->secondary_class_id.word) / 2.0f);

                child_slot = actor->primary_children;
                /* Use one cursor for the paired primary and secondary slots. */
move_child:
                {
                    BattleChild *child = *child_slot;
                    s32 height;

                    moved_count++;
                    if (child != 0) {
                        child->current_x = (u16)child->current_x - distance;
                        {
                            BattleChild *positioned_child = *child_slot;
                            height = (s32)func_001FF7EC(positioned_child->current_x, positioned_child->current_z);
                        }
                        ((BattleChild *)*child_slot)->current_y = height;
                        ((BattleChild *)((BattleChildSlotPair *)child_slot)->secondary)->current_x =
                            ((BattleChild *)*child_slot)->current_x;
                        ((BattleChild *)((BattleChildSlotPair *)child_slot)->secondary)->current_y =
                            ((BattleChild *)*child_slot)->current_y;
                    }
                    child_slot++;
                }
                if (moved_count < 3) {
                    goto move_child;
                }
            }
            ((u8 *)actor)[0xAB] = ((u8 *)actor)[0xAC] = SCENE->slot_6050.phase_ticks * 255 / 60;
            break;
        }
        ((u8 *)battle_roster_find_first_side_one())[0xAB] = 0;
        SCENE->field_6088 = 0;
        SCENE->forced_result_mode = 2;
        D_801CE8C4 = phase;
        snapshot = resource_alloc(sizeof(*snapshot));
        g_battle_command_stream->length = 0;
        bcopy(SCENE, snapshot, sizeof(*snapshot));
        saved_resolution_byte = g_battle_command_stream->resolution_byte;
        battle_build_command_stream();
        g_battle_command_stream->resolution_byte = saved_resolution_byte;

        bcopy(snapshot->roster, SCENE->roster, sizeof(snapshot->roster));
        bcopy(snapshot->field_1524, SCENE->field_1524, sizeof(snapshot->field_1524));
        bcopy(&snapshot->root_node, &SCENE->root_node,
               sizeof(snapshot->root_node) + sizeof(snapshot->field_5134));
        bcopy(snapshot->field_52C0, SCENE->field_52C0, sizeof(snapshot->field_52C0));
        SCENE->field_56C0 = snapshot->field_56C0;
        resource_free(snapshot);
        battle_roster_write_back_members();
        battle_dispatch_state_selector(1);
    }
}
