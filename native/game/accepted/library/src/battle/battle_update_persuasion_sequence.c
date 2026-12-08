#include "common/bcopy.h"
#include "game/battle_recruitment.h"
#include "game/battle_roster_side_one.h"
#include "game/battle_roster_types.h"
#include "game/class_field_lookups.h"
#include "game/combat_selector.h"
#include "game/cutscene_panels.h"

typedef struct TerminalBridgeState TerminalBridgeState;

typedef struct PersuasionChild {
    u8 prefix[0x1C];
    s16 current_x;
    s16 current_y;
    s16 current_z;
    u8 field_22[0x22];
    Func001F0E64Record pose;
} PersuasionChild;

typedef struct PersuasionScene {
    u8 prefix[0x1C4];
    BattleRosterRecord roster[20];
    u8 field_1524[0x3C00];
    u8 field_5124[0x19C];
    u8 field_52C0[0x400];
    s32 field_56C0;
    u8 field_56C4[0x110];
    Panel *message_panel;
    u8 field_57D8[0x870];
    s32 persuasion_state;
    u8 field_604C[4];
    s32 phase_ticks;
    u8 field_6054[0x20];
    u8 field_6074;
    u8 field_6075[0x12];
    u8 field_6087;
    u8 field_6088[0x0C];
} PersuasionScene;

typedef struct PersuasionCommandStream {
    u8 field_00[0x814];
    s32 cursor;
    u8 field_818[0x16];
    u8 resolution_byte;
} PersuasionCommandStream;

/* The native scene pointer is reread after calls and indirect writes. */
extern PersuasionScene *g_battle_scene_context;
extern PersuasionCommandStream *g_battle_command_stream;
extern s32 D_801CE8C4;
extern const char rodata_002299c8[];

extern s32 func_0021495C(void);
extern void func_0021EAF0(TerminalBridgeState *state);
extern void func_001F2E48(s8 *text, s32 side);
extern float func_001FF7EC(s16 x, s16 z);
extern float func_002016F4(s32 source_art, s32 owner_context);
extern void func_00232D7C(void);
extern void func_0020BD5C(s32 selector);
extern void battle_roster_write_back_members(void);
extern void *resource_alloc(u32 bytes);
extern void *resource_free(void *resource);
extern s32 sprintf(char *buffer, const char *format, ...);
extern s32 rand(void);

enum {
    PERSUASION_CHILD_COUNT = 3,
    PERSUASION_CONFIRM_TICK = 60,
    NOT_PERSUADED_FORMAT_OFFSET = 0x1C
};

static inline void advance_persuasion_actor_children(BattleRosterRecord *actor)
{
    u32 random_index;
    s32 child_index;

    func_0021EAF0((TerminalBridgeState *)actor);

    for (child_index = 0; child_index < PERSUASION_CHILD_COUNT; child_index++) {
        PersuasionChild *child = actor->primary_children[child_index];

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

    random_index = 0;
    do {
        PersuasionChild *child = actor->primary_children[random_index];

        if (child != 0) {
            s16 selector = child->pose.field_04;
            s32 start_pose = 0;

            if (selector < 5 || (u16)(selector - 0x32) < 5U) {
                start_pose = 1;
            }
            if (start_pose) {
                u32 first;
                u32 second;
                u32 third;
                u32 quotient;
                PersuasionChild *offset_child;

                func_001F0E64(&((PersuasionChild *)actor->primary_children[random_index])->pose, 5);
                first = rand();
                second = rand();
                third = rand();
                first <<= 18;
                first &= 0x0C000000U;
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
    } while (random_index < PERSUASION_CHILD_COUNT);

    if ((s16)((PersuasionChild *)actor->primary_children[0])->pose.field_04 == 5) {
        u32 moved_count = 0;
        s32 distance = (s32)(func_002016F4(actor->primary_class_id.word,
                                           actor->secondary_class_id.word) / 2.0f);

        do {
            PersuasionChild *child = actor->primary_children[moved_count];
            s32 height;

            if (child != 0) {
                child->current_x = (u16)child->current_x + distance;
                {
                    PersuasionChild *positioned_child = actor->primary_children[moved_count];
                    height = (s32)func_001FF7EC(positioned_child->current_x, positioned_child->current_z);
                }
                ((PersuasionChild *)actor->primary_children[moved_count])->current_y = height;
                ((PersuasionChild *)actor->secondary_children[moved_count])->current_x =
                    ((PersuasionChild *)actor->primary_children[moved_count])->current_x;
                ((PersuasionChild *)actor->secondary_children[moved_count])->current_y =
                    ((PersuasionChild *)actor->primary_children[moved_count])->current_y;
            }
            moved_count++;
        } while (moved_count < PERSUASION_CHILD_COUNT);
    }
}

static inline void finish_persuasion_sequence(void)
{
    PersuasionScene *snapshot;
    u8 saved_resolution_byte;

    D_801CE8C4 = 1;
    snapshot = resource_alloc(sizeof(*snapshot));
    g_battle_command_stream->cursor = 0;
    bcopy(g_battle_scene_context, snapshot, sizeof(*snapshot));
    saved_resolution_byte = g_battle_command_stream->resolution_byte;
    func_00232D7C();
    g_battle_command_stream->resolution_byte = saved_resolution_byte;

    bcopy(snapshot->roster, g_battle_scene_context->roster, sizeof(snapshot->roster));
    bcopy(snapshot->field_1524, g_battle_scene_context->field_1524, sizeof(snapshot->field_1524));
    bcopy(snapshot->field_5124, g_battle_scene_context->field_5124, sizeof(snapshot->field_5124));
    bcopy(snapshot->field_52C0, g_battle_scene_context->field_52C0, sizeof(snapshot->field_52C0));
    g_battle_scene_context->field_56C0 = snapshot->field_56C0;
    resource_free(snapshot);
    battle_roster_write_back_members();
    func_0020BD5C(1);
}

/* Advance the battle's persuasion sequence and transfer a recruited actor. */
void battle_update_persuasion_sequence(void)
{
    s8 message[0x80];
    PersuasionScene *scene;
    s32 ticks;

    switch (g_battle_scene_context->persuasion_state) {
    case 0: {
        s32 result = func_0021495C();

        if (result == 0) {
            g_battle_scene_context->persuasion_state = 1;
        } else if (result == 1) {
            func_0020BD5C(11);
            return;
        } else if (result == 2) {
            g_battle_scene_context->field_6074 = 1;
            g_battle_scene_context->persuasion_state = 3;
        } else {
            g_battle_scene_context->persuasion_state = 2;
        }
        g_battle_scene_context->phase_ticks = 0;
        return;
    }

    case 1: {
        BattleRosterRecord *actor = (BattleRosterRecord *)battle_roster_find_first_side_one();

        ticks = g_battle_scene_context->phase_ticks;
        if (ticks == 0) {
            const u8 *actor_name = class_get_name(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low);
            sprintf((char *)message, rodata_002299c8, (const char *)actor_name);
            func_001F2E48(message, 0);
        } else if (ticks < PERSUASION_CONFIRM_TICK) {
            advance_persuasion_actor_children(actor);
        } else if (ticks != PERSUASION_CONFIRM_TICK) {
            battle_recruit_side_one_member();
            g_battle_scene_context->field_6087 = 3;
            finish_persuasion_sequence();
            return;
        } else {
            func_001F0E64(&((PersuasionChild *)actor->primary_children[0])->pose, 6);
        }
        g_battle_scene_context->phase_ticks++;
        return;
    }

    case 2: {
        BattleRosterRecord *actor = (BattleRosterRecord *)battle_roster_find_first_side_one();

        scene = g_battle_scene_context;
        ticks = scene->phase_ticks;
        if (ticks == 0) {
            const u8 *actor_name = class_get_name(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low);
            sprintf((char *)message, rodata_002299c8 + NOT_PERSUADED_FORMAT_OFFSET, (const char *)actor_name);
            func_001F2E48(message, 0);
        } else if (ticks >= 30) {
            Panel *panel = scene->message_panel;
            if (panel != 0) {
                func_000521fc(panel);
                g_battle_scene_context->message_panel = 0;
            }
            g_battle_scene_context->persuasion_state = 10;
        }
        g_battle_scene_context->phase_ticks++;
        return;
    }

    case 3: {
        BattleRosterRecord *actor = (BattleRosterRecord *)battle_roster_find_first_side_one();

        scene = g_battle_scene_context;
        ticks = scene->phase_ticks;
        if (ticks == 0) {
            const u8 *actor_name = class_get_name(actor->primary_class_id.bytes.low,
                                                  actor->secondary_class_id.bytes.low);
            sprintf((char *)message, rodata_002299c8 + NOT_PERSUADED_FORMAT_OFFSET, (const char *)actor_name);
            func_001F2E48(message, 0);
        } else if (ticks >= 20) {
            scene->persuasion_state = 10;
        }
        g_battle_scene_context->phase_ticks++;
        return;
    }

    case 10:
        finish_persuasion_sequence();
        return;
    }
}
