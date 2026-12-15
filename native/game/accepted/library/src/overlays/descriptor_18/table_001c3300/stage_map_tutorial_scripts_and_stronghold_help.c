/*
 * Run stage map tutorials and present help for stronghold commands.
 * D_8022CF98 selects the script and text resource. D_8022D010 dispatches
 * map actions, camera moves and waits for specific map states.
 */
#include "game/tutorial_overlays.h"
#include "game/stage_map_camera_pointer.h"
#include "game/dialogue_inserts.h"
#include "game/battle_clash.h"
#include "common/bcopy.h"
#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
/* Keep the typed character records and isolate the unused byte view. */
#define g_player_character_records ovl14_character_record_bytes
#include "game/ovl14_names.h"
#undef g_player_character_records
#include "game/ovl18_map_lookup.h"
#include "game/ovl18_table_panels.h"
#include "overlays/descriptor_18_table_commands.h"
#include "game/character_display_records.h"
#include "game/runtime_unit_source.h"
#include "game/sound_channel_services.h"
#include "game/stage_map_camera.h"
#include "game/stage_map_dialog_calls.h"
#include "game/stage_map_site.h"
#include "game/stage_site.h"
#include "game/unit_cleanup.h"
#include "overlays/descriptor_18_script_records.h"

struct RuntimeUnit;

typedef struct {
    u8 bytes[16];
    s16 tail;
} ScriptSettings;

typedef struct {
    u8 opcode;
    u8 selector;
    s16 operand;
} TableModeCommand;

typedef struct {
    s32 id;
    u16 flags;
    u8 unk06[5];
    u8 bB;
} MapEntry;

/* Repeated flag reads in func_001C332C must stay separate. */
volatile u16 D_80230594;
s32 D_80230598;
s32 D_8023059C;
s32 D_802305A0;
s32 D_802305A4;
s32 D_802305A8[4];
u8 D_802305C5;
TablePanelState D_802305C6;
s32 D_802305C8;

extern s32 D_801F3658;
extern s32 D_80230590;
extern s32 D_801F0DE0;
extern volatile s32 D_801F0DE8;
extern u16 D_801E7D62;
extern u8 D_80196AEE[];
extern u8 D_801971E4[];
extern u8 D_80197AE6;
extern u8 D_801951A0;
extern u8 D_80197701;
extern void *D_801AB850;
#define D_801AB850 ((u16 *)D_801AB850)
extern ScriptSettings D_800E9C08;
extern ScriptSettings D_800ABD80;
extern u8 D_802305CD;
extern volatile s32 D_801F0DF8;
extern float D_801F3A38;
extern const double D_802304D0;
extern u8 D_80197AE7[];
extern u16 D_8022A830;
extern u16 D_8022A822;
extern u8 D_80213780;
extern u8 D_80213783;

static TablePanel D_8022D0C0[6];
static u16 s_panelDelay;
static TablePanel D_8022D124[4];
static s32 D_8022CFE8[2];
static float D_8022CFF0[4];
static s32 D_8022D000[4];

extern u8 D_80197AFC;
extern u8 D_80196AEC;
extern u8 *D_801971E8;
extern s32 D_8022A82C;
extern u8 D_8022A821;
extern SoundChannel D_800EB1F0;
extern u8 D_800E9C16;
extern u8 D_801F365D;
extern s32 D_80214F64;
extern u8 D_802305CC;
extern u16 D_802305C0;
extern u8 D_80197207[][25];
extern s16 D_801F1060[];
extern volatile u8 D_801F105E;

s32 func_0005c110(s32 flag);
void func_001BAC6C(void);
s32 func_000f7e5c(s32 slot, u8 flags);
void func_001BA5E8(void);
void map_unit_clear_opposing_pursuit_and_event_slot(struct RuntimeUnit *);
void map_unit_defeat_and_cleanup(struct RuntimeUnit *);
void func_001BA074(u16 id, u8 value);
void func_001BA860(ScriptCtx *script);
void func_0005c060(void);
void func_0005c078(void);
void func_00131A14(MapUnit *unit, s32 first, s32 second);
MapEntry *func_00147B80(s32 id);
void func_001BDB98(void);
void func_001BA37C(void);
void func_0005c1a8(void);

#define COMMAND_OPERAND(script) (((TableModeCommand *)(script)->cursor.fetched)->operand)

/* The text pool shares its last row with the first script pointer.
 * Keep the individual strings read-only within the contiguous data span. */
TutorialPanelText g_tutorial_panel_text = {
    .gatherInfo = "Stationing unit will gather information.",
    .displayReport =
        "Displays the report on the stronghold\201\227"
        "(the occupying force, population, etc.).",
    .buyItems =
        "Purchases items at a shop in the\201\227"
        "stronghold.",
    .reassignCharacter =
        "Reassigns character from one unit to\201\227"
        "another in the same stronghold.",
    .transferItem =
        "Transfers item from one unit to\201\227"
        "another in the same stronghold.",
    .endStronghold =
        "This will end the instruction on\201\227"
        "Stronghold Command. Proceed?\201\217",
    .reportHelp =
        "Type of stronghold, occupying force,\201\227"
        "presence of shop/witch den, name,\201\227"
        "population, and morality are displayed.",
    .shopHelp =
        "You can buy equipment and expendable\201\227"
        "items.\201\227"
        "Move the Control Pad or Control Stick to\201\227"
        "the left/right to change item category.",
    .reassignHelp =
        "You can reassign a character from one\201\227"
        "unit to another in the same stronghold,\201\227"
        "as long as the number of characters in a\201\227"
        "unit does not exceed the maximum.",
    .transferHelp =
        "\203\206\203j\203b\203g\223\257\216m\202\305\203A\203C\203e\203\200\202\360\214"
        "\360\212\267\202\267\202\351\216\226\202\252\217o\227\210\202\334\202\267\201B"
        "\201\227"
        "\216\363\202\257\223n\202\265\202\360\202\267\202\351\203A\203C\203e\203\200\201"
        "i\226\224\202\315\213\363\227\223\201j\202\360\221I\202\321\201A\201\227"
        "\216\237\202\311\216\363\223\374\220\346\202\314\227\223\202\360\221I\221\360"
        "\202\265\202\334\202\267\201B",
    .endUseItem =
        "This concludes the tutorial on Use Item\201\227"
        "command. Proceed?\201\217",
};

static TableScriptEntry D_8022CF98[10];

void func_001C3300(void)
{
    if (!func_0005c110(0x21)) {
        func_001BAC6C();
    }
}

void func_001C332C(void)
{
    s32 index;

    if (D_801F3658 != -1) {
        D_80230590 = D_801F3658;
    }
    if (D_80230594 & 1) {
        D_801F0DE0 = D_80230598;
    }
    if (D_80230594 & 2) {
        D_801F0DE8 = -1;
    }
    if (D_80230594 & 4) {
        for (index = 0; index < 4; index++) {
            D_80196AEE[index] = 0;
            D_801971E4[index] = 0;
        }
    }
    if (D_80230594 & 8) {
        if (D_80197AE6 != D_802305A0) {
            for (;;) {
            }
        }
        if (D_80197AE6 >= D_801951A0) {
            u16 slot = *D_801AB850;
            D_801E7D62 = 0x400;
            D_801E7D62 |= func_000f7e5c(slot, 15);
            D_801F0DE0 = 99;
        } else {
            D_80197AE6++;
            func_001BAAF0(0, (s32)D_8022CF98[D_80197AE6].script, 0);
            func_001BA3EC(D_8022CF98[D_80197AE6].resource_id);
            D_800E9C08 = D_800ABD80;
            D_800E9C08.bytes[9] = D_80197701;
        }
        D_80230594 &= ~8;
    }
    func_001BA5E8();
}

void func_001C3534(void)
{
    D_802305A4 = 0;
    bzero(D_802305A8, sizeof(D_802305A8));
    D_80230594 = 0;
    D_8023059C = 0;
    D_80230590 = -1;
    D_802305CD = 0;
}

s32 func_001C3584(TableScript *script)
{
    float *position = script->operand.position;

    stage_map_begin_camera_action(position[0], position[1], position[2], D_8018F58C,
                  (u16)COMMAND_OPERAND(script));
    D_801F0DF8 = 0;
    script->cursor.fetched += 4;
    return 0;
}

s32 func_001C35E0(TableScript *script)
{
    func_0012EA80(COMMAND_OPERAND(script), script->operand.position);
    script->cursor.fetched += 4;
    return 0;
}

static inline s32 unit_at_site(MapUnit *unit, s16 site)
{
    float position[3];
    float dx, dz;
    double radius;
    s32 reached;

    if (site == -1 || D_801F0DE0 || (unit->flags & 2))
        return 0;
    func_0012EA80(site, position);
    radius = D_801F3A38 * D_802304D0;
    dx = unit->pos[0] - position[0];
    dz = unit->pos[2] - position[2];
    reached = 0;
    if (dx * dx + dz * dz < radius * radius) {
        unit->location = site;
        reached = 1;
    }
    return reached;
}

s32 func_001C3620(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];
    s32 waiting = 1;

    if (!table_script_unit_active(unit) ||
        unit_at_site(unit, COMMAND_OPERAND(script))) {
        script->cursor.fetched += 4;
        waiting = 0;
    }
    return waiting;
}

static s32 func_001C3754(TableScript *script)
{
    u8 *command = script->cursor.fetched;
    s8 *list = *(s8 **)(command + 4);
    switch (command[1]) {
    case 0: {
        u32 index;
        for (index = 0; list[index] != -1; ++index) {
            s32 bit = list[index];
            D_80197AE7[bit / 8] |= 1u << (bit % 8);
        }
        break;
    }
    case 1: {
        u32 index;
        for (index = 0; list[index] != -1; ++index) {
            s32 bit = list[index];
            D_80197AE7[bit / 8] &= ~(1u << (bit % 8));
        }
        break;
    }
    }
    script->cursor.fetched += 8;
    return 0;
}

s32 func_001C3864(TableScript *script)
{
    s32 waiting = 1;
    MapUnit *unit;
    u16 first, second;
    u8 class_id;
    switch (script->state) {
    case 0: {
        MapUnit *unit = g_map_unit_ptrs[script->cursor.fetched[1]];
        stage_map_begin_camera_action(unit->pos[0], unit->pos[1], unit->pos[2], D_8018F58C, 48);
        D_801F0DF8 = 0;
        script->state++;
        break;
    }
    case 1:
        if (D_801F0DE0 == 44)
            script->state++;
        break;
    case 4:
        unit = g_map_unit_ptrs[script->cursor.fetched[1]];
        class_id = g_player_character_records[D_801971F2[unit->squad_index].members[0]].record.primary_class_id;
        if (!class_id) {
            for (;;) {
            }
        }
        ((DialogueInsertSlot *)&D_8018F500)->text = map_unit_get_squad_leader_or_first_member(unit);
        func_000ec838(99, *(u16 *)(script->cursor.fetched + 4), 160, 120, 160, 50, class_id,
                      script->cursor.fetched[2], script->cursor.fetched[3]);
        first = D_8022A830;
        second = D_8022A822;
        D_8022A830 &= 0x30EF;
        D_8022A822 &= 0x30EF;
        script->operand.halves[0] = first;
        script->operand.halves[1] = second;
        script->state++;
        break;
    case 5:
        if (func_000ec9ec(99) & 1) {
            D_8022A830 = script->operand.halves[0];
            D_8022A822 = script->operand.halves[1];
            script->state++;
        }
        break;
    case 2:
    case 3:
    case 6:
        script->state++;
        break;
    case 7:
        waiting = 0;
        script->state = 0;
        script->cursor.fetched += 8;
        break;
    }
    return waiting;
}

s32 func_001C3A5C(TableScript *script)
{
    s32 waiting = 1;
    MapUnit *unit;

    switch (script->state) {
    case 0: {
        MapUnit *unit;
        script->operand.words[0] = g_battle_side1_source.squad_index;
        unit = g_map_unit_ptrs[script->operand.words[0]];
        unit->flags |= 0x40000000;
        if ((unit->flags & (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) !=
            (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) {
            script->operand.halves[0] = 0;
            script->state = 10;
            break;
        }
        script->state++;
    }
        /* fall through */
    case 1:
        if (!D_801F0DE0) {
            unit = g_map_unit_ptrs[script->operand.words[0]];
            if ((unit->flags & (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) !=
                (MAP_UNIT_FLAG_ACTIVE | MAP_UNIT_FLAG_WAKEABLE)) {
                script->operand.halves[0] = 0;
                script->state = 10;
                break;
            }
            func_0010746C(unit);
            map_unit_clear_opposing_pursuit_and_event_slot((struct RuntimeUnit *)unit);
            map_unit_defeat_and_cleanup((struct RuntimeUnit *)unit);
            unit->eset_node_id = 0;
            unit->word_78 &= ~0x10;
            unit->flags &= ~0x20;
            script->state++;
        }
        break;
    case 2:
        unit = g_map_unit_ptrs[script->operand.words[0]];
        if (!func_00147D44((s32)unit) && !(unit->flags & MAP_UNIT_FLAG_NO_DORMANT)) {
            unit->flags &= ~MAP_UNIT_FLAG_WAKEABLE;
            unit->flags &= ~MAP_UNIT_FLAG_ACTIVE;
            script->operand.halves[0] = 1;
            script->state = 10;
        }
        break;
    case 10:
        waiting = 0;
        script->state = 0;
        script->cursor.value += 4;
        break;
    }
    return waiting;
}

static inline s16 state_selected(void)
{
    u32 index;
    if (D_80213783 || !D_80213780) {
        return 1;
    }
    for (index = 0; index < 4; index++) {
        if (D_801F0DE0 == D_8022D000[index]) {
            return 1;
        }
    }
    return 0;
}

static s32 func_001C3C10(TableScript *script)
{
    s32 waiting = 1;
    s32 advance = 0;

    switch (script->cursor.fetched[1]) {
    case 0:
        if (state_selected())
            advance = 1;
        break;
    case 1:
        if (!state_selected())
            advance = 1;
        break;
    }
    if (advance) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}

s32 func_001C3D14(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->cursor.fetched[1]];

    if (table_script_unit_active(unit)) {
        SquadRecord *squad = &g_squad_records[unit->squad_index];
        u32 slot;
        u16 percent = (u16)COMMAND_OPERAND(script);
        for (slot = 0; slot < SQUAD_MEMBER_SLOT_COUNT; slot++) {
            u8 member = squad->members[slot];
            CharacterRecord *record;
            if ((member == 0) | (member >= PLAYER_CHARACTER_TABLE_COUNT)) {
                continue;
            }
            record = &g_player_character_records[member].record;
            record->hp = (record->max_hp * percent) / 100;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

void func_001C3E0C(void)
{
    ScriptCtx *script;

    if (D_80197AFC >= 10) {
        for (;;) {
        }
    }
    if (!(D_80196AEC & 2)) {
        D_80197AE6 = D_80197AFC;
    }
    script = func_001BAAF0(0, (s32)D_8022CF98[D_80197AE6].script, 0);
    if (D_80196AEC & 2) {
        script->pc = D_801971E8;
    }
    func_001BA3EC(D_8022CF98[D_80197AE6].resource_id);
}

static inline void close_selection_panel(void)
{
    Panel *panel = panel_find_by_id(0x5600);
    if (panel)
        panel_destroy(panel);
}

static inline void update_selection_panel(u32 index)
{
    if (index != D_802305C6.index) {
        TablePanel *entry = &D_8022D0C0[index];
        Panel *panel;
        void *data;
        close_selection_panel();
        data = entry->data;
        {
            u16 width = entry->width;
            u16 height = entry->height;
            s16 x = entry->x, y = entry->y;
            panel = panel_create(0x5600, 0x10, func_00052484, x, y, width, height);
        }
        *(void **)(panel->padD4 + 12) = data;
        panel_init_text_content(panel, 0x52057);
        D_802305C6.index = index;
    }
}

void func_001C3EBC(u32 index)
{
    Panel *panel;
    switch (D_802305C4) {
    case 0:
        update_selection_panel(index);
        {
            u16 *flags = &D_800E8100;
            if (*flags & 0x8000) {
                close_selection_panel();

                {
                    u8 *state = &D_802305C4;
                    *state = 1;
                    if (D_80196F58 == 18) {
                        *state = 9;
                        *flags |= 0x8000;
                        break;
                    }
                }
            } else if (*flags & 0x4000) {
                D_802305C4 = 2;
            }
            func_001BA4B0(0xC000);
        }
        break;
    case 1: {
        u16 *flags = &D_800E8100;
        *flags |= 0x8000;
    } break;
    case 2:
    case 3:
        update_selection_panel(index);
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 4:
        panel = func_00051eb0(0x107, 0, func_00052484, 160, 18, 160, 18, 28, 18, 292, 70);
        *(void **)(panel->padD4 + 12) = (void *)g_tutorial_panel_text.endStronghold;
        panel_init_text_content(panel, 0x52057);
        panel->content->field5F4 = 2;
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 5:
        if (g_panel_list->fieldD4 == 0) {
            D_802305C4 = 8;
        } else if (g_panel_list->fieldD4 == 1) {
            D_802305C4 = 6;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 6:
        if (!panel_find_by_id(0x107)) {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 7:
        if ((s16)--s_panelDelay < 0) {
            s_panelDelay = 10;
            D_802305C4 = 0;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 8:
        if (!panel_find_by_id(0x107)) {
            close_selection_panel();
            D_8022A82C = 0x84636384;
            D_802305C4 = 9;
        }
        func_001BA4B0(0xC000);
        mask_panel_inputs(0xFF3F);
        break;
    case 9:
        mask_panel_inputs(0xFF3F);
        break;
    }
    func_001BA4B0(0x1000);
}

void func_001C4298(void)
{
    u32 index;

    switch (D_802305C5) {
    case 0:
        for (index = 0; index < 4; index++) {
            if (D_801F0DE0 == D_8022D124[index].key.mode)
                break;
        }
        if (index < 4 && ((D_801F0DE0 != 40) & (D_801F0DE0 != 37))) {
            void *data = D_8022D124[index].data;
            u16 width = D_8022D124[index].width;
            u16 height = D_8022D124[index].height;
            s16 x = D_8022D124[index].x, y = D_8022D124[index].y;
            Panel *panel = func_00051eb0(0x102, 0, func_00052484, x, y, width, height, x, y,
                                         width, height);
            *(void **)(panel->padD4 + 12) = data;
            panel_init_text_content(panel, 0x52057);
            panel->content->field5F4 = 2;
            func_001BA074(0x102, 1);
        }
        D_802305C5 = 1;
        if (D_801F0DE0 == 36)
            D_8022A821 = 1;
        break;
    case 1:
    case 2:
    case 3:
    case 4:
    case 5: {
        u8 *state = &D_802305C5;
        (*state)++;
    } break;
    case 6:
        if (!panel_find_by_id(0x102)) {
            D_802305C5 = 7;
            if (D_801F0DE0 == 36)
                D_8022A821 = 2;
        }
        break;
    case 7:
        break;
    }
    if (D_802305C5 < 7 && ((D_801F0DE0 != 40) & (D_801F0DE0 != 37))) {
        mask_panel_inputs(0xFF3F);
    }
}

typedef struct {
    u8 field_00, field_01;
    s16 field_02, field_04;
    s16 field_06[4];
    s16 field_0E[4];
    u8 field_16;
} ScriptPanelRecord;

void func_001C44B4(void)
{
    Panel *panel;
    u16 input;
    ScriptPanelRecord *record;

    switch (D_802305C4) {
    case 0:
        D_802305C4 = 2;
        D_802305C5 = 1;
        func_001BA4B0(0xC000);
        break;
    case 1:
        D_8022A82C = 0x89265651;
        D_802305C4 = 10;
        mask_panel_inputs(0xFF3F);
        break;
    case 2:
        D_802305C5 = D_801F0DE0 == 4;
        if (D_802305C8 != D_801F0DE0) {
            D_802305C8 = D_801F0DE0;
            mask_panel_inputs(0xFF3F);
            D_802305C4 = 5;
        } else if (D_802305C8 == 4) {
            input = D_800E8100;
            if (input & 0x8000) {
                mask_panel_inputs(0xFF3F);
                D_802305C4 = 3;
            } else if (input & 0x4000) {
                D_802305C4 = 6;
            }
            func_001BA4B0(0x4000);
        }
        break;
    case 3:
        mask_panel_inputs(0xFF3F);
        if (D_80196F58 == 15) {
            D_802305C5 = 0;
            D_802305C4 = 5;
        } else {
            D_802305C4 = 2;
        }
        {
            u16 *flags = &D_800E8100;
            *flags |= 0x8000;
        }
        break;
    case 5:
        mask_panel_inputs(0xFF3F);
        {
            s16 *counter = &D_802305C6.counter;
            if (++*counter >= 10) {
                *counter = 0;
                D_802305C4 = 2;
            }
        }
        break;
    case 6:
        panel = func_00051eb0(0x106, 0, func_00052484, 160, 18, 160, 18, 28, 18, 292, 60);
        *(void **)(panel->padD4 + 12) = (void *)g_tutorial_panel_text.endUseItem;
        panel_init_text_content(panel, 0x52057);
        panel->content->field5F4 = 2;
        {
            u8 *state = &D_802305C4;
            (*state)++;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 7:
        if (g_panel_list->fieldD4 == 0) {
            D_802305C4 = 8;
        } else if (g_panel_list->fieldD4 == 1) {
            D_802305C4 = 9;
        }
        mask_panel_inputs(0xFF3F);
        break;
    case 8:
        if (!panel_find_by_id(0x106))
            D_802305C4 = 1;
        mask_panel_inputs(0xFF3F);
        D_802305C5 = 0;
        break;
    case 9:
        if (!panel_find_by_id(0x106))
            D_802305C4 = 2;
        mask_panel_inputs(0xFF3F);
        break;
    case 10:
        break;
    }

    if (D_802305C5) {
        if (!*func_001BBFFC(1)) {
            record = (ScriptPanelRecord *)func_001BBFB0(1);
            record->field_00 = 2;
            record->field_02 = 171;
            record->field_04 = 131;
            record->field_16 = 16;
            record->field_06[0] = -24;
            record->field_06[1] = -25;
            record->field_06[2] = 24;
            record->field_06[3] = 25;
            record->field_0E[0] = -17;
            record->field_0E[1] = -18;
            record->field_0E[2] = 17;
            record->field_0E[3] = 18;
        }
    } else if (*func_001BBFFC(1)) {
        *func_001BBFFC(1) = 0;
    }
}

void func_001C48B0(void)
{
    u8 *state = &D_802305C4;

    switch (*state) {
    case 0:
        D_802305C5 = 0;
        *state = 2;
        break;
    case 1:
        D_8022A82C = 0x32993829;
        *state = 3;
        break;
    case 2:
        if (D_802305C5) {
            if (D_80196F58 == 39) {
                D_8022A82C = 0x32993829;
                *state = 3;
                *func_001BBFFC(1) = 0;
                {
                    u16 *flags = &D_800E8100;
                    *flags |= 0x8000;
                }
            } else {
                func_0003fb94(&D_800EB1F0, 9);
            }
            D_802305C5 = 0;
        } else if (D_800E8100 & 0x8000) {
            D_802305C5 = 1;
            mask_panel_inputs(0xFF3F);
        }
        break;
    }
    func_001BA4B0(0x4000);
    func_001BA4FC(0x4000);
    func_001BA548(0x4000);
    func_001BA594(0x4000);
    func_001BA4B0(0x1000);
}

void func_001C4A08(void)
{
    switch (D_802305C4) {
    case 3:
        if (!(D_800E8100 & 0x8000))
            break;
        /* fall through */
    case 0:
    case 1:
    case 2:
    case 4:
    case 5: {
        u8 *state = &D_802305C4;
        (*state)++;
        mask_panel_inputs(0xFF3F);
        break;
    }
    case 6:
        mask_panel_inputs(0xFF3F);
        if (D_80196F58 == 6) {
            u8 *state = &D_802305C4;
            *func_001BBFFC(1) = 0;
            (*state)++;
        } else {
            D_802305C4 = 0;
        }
        D_800E8100 = 0x8000;
        break;
    }
}

static inline s32 wait_for_mode(TableScript *script, int equal)
{
    TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;
    s32 waiting = 1;

    if ((D_801F0DE0 == command->operand) == equal) {
        script->cursor.fetched = (u8 *)(command + 1);
        waiting = 0;
    }
    return waiting;
}

static s32 func_001C4B00(TableScript *script)
{
    return wait_for_mode(script, 1);
}

static s32 func_001C4B2C(TableScript *script)
{
    return wait_for_mode(script, 0);
}

static s32 func_001C4B58(TableScript *script)
{
    if (D_801F0DE0 == COMMAND_OPERAND(script)) {
        script->operand.halves[0] = 1;
    } else {
        script->operand.halves[0] = 0;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4B8C(TableScript *script)
{
    s32 saved;
    s16 next;
    u16 flags;

    if (D_802305A4 >= 4) {
        for (;;) {
        }
    }
    if (!(D_80230594 & 1)) {
        saved = D_801F0DE0;
    } else {
        saved = D_80230598;
    }
    D_802305A8[D_802305A4] = saved;
    next = COMMAND_OPERAND(script);
    flags = D_80230594;
    D_80230598 = next;
    D_802305A4++;
    D_80230594 = flags | 1;
    script->cursor.value += 4;
    return 0;
}

static s32 func_001C4C2C(TableScript *script)
{
    s32 saved;

    if (!D_802305A4) {
        for (;;) {
        }
    }
    saved = D_802305A8[--D_802305A4];
    if (!D_802305A4) {
        D_801F0DE0 = saved;
        D_80230594 &= ~1;
    } else {
        D_80230598 = saved;
        D_80230594 |= 1;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4CA8(TableScript *script)
{
    u16 next = (u16)((volatile TableModeCommand *)script->cursor.fetched)->operand;
    u8 *volatile *cursor = &script->cursor.fetched;

    D_801F0DE0 = next;
    *cursor += 4;
    return 0;
}

static s32 func_001C4CCC(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];

    if (table_script_unit_active(unit)) {
        if (!script->cursor.fetched[1]) {
            unit->flags |= 0x40000000;
        } else {
            unit->flags &= ~0x40000000;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D48(TableScript *script)
{

    D_801F0DE8 = -1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D68(TableScript *script)
{
    D_801F0DE8 = 0;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4D84(TableScript *script)
{
    D_801F365D |= 1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4DAC(TableScript *script)
{
    D_801F365D &= ~1;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4DD4(TableScript *script)
{
    *(u16 *)&D_80230594 = D_80230594 | 2;
    D_8023059C = D_801F0DE8;
    script->cursor.value += 4;
    return 0;
}

static s32 func_001C4E0C(TableScript *script)
{
    D_801F0DE8 = D_8023059C;
    *(u16 *)&D_80230594 = D_80230594 & ~2;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E44(TableScript *script)
{
    *(u16 *)&D_80230594 = D_80230594 | 4;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E6C(TableScript *script)
{
    *(u16 *)&D_80230594 = D_80230594 & ~4;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4E94(TableScript *script)
{
    s32 waiting = 1;
    if (D_801F0DE0 == 26) {
        TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;
        if (D_80214F64 == D_8022CFE8[(u16)command->operand]) {
            waiting = 0;
            script->cursor.fetched = (u8 *)(command + 1);
        }
    }
    return waiting;
}

static s32 func_001C4EE4(TableScript *script)
{
    TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;
    switch (command->selector) {
    case 0:
        script->operand.words[0] = (u16)command->operand;
        break;
    case 1:
        script->operand.words[0] = D_80230590;
        break;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C4F34(TableScript *script)
{
    s32 waiting = 1;
    s32 advance = 0;
    if (D_800E9C16 == 2) {
        if (D_801F0DE0 == 45)
            advance = 1;
    } else if (D_800E9C16 == 1 && D_801F0DE0 == 9) {
        advance = 1;
    }
    if (advance) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}

static s32 func_001C4F98(TableScript *script)
{
    s32 waiting = 1;
    if ((D_800E9C16 == 2 && D_801F0DE0 != 45) || (D_800E9C16 == 1 && D_801F0DE0 != 9)) {
        waiting = 0;
        script->cursor.fetched += 4;
    }
    return waiting;
}

s32 func_001C4FF4(TableScript *script)
{
    TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;

    D_802305A0 = (u16)command->operand;
    D_80230594 |= 8;
    func_001BA860((ScriptCtx *)script);
    return 1;
}

s32 func_001C5034(TableScript *script)
{
    func_0005c060();
    script->cursor.fetched += 4;
    return 0;
}

s32 func_001C5068(TableScript *script)
{
    func_0005c078();
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C509C(TableScript *script)
{
    u8 index = script->cursor.fetched[1];
    u16 value = (u16)COMMAND_OPERAND(script);

    D_802305CD = 1;
    script->cursor.fetched += 4;
    D_802305CC = index;
    D_802305C0 = value;
    return 0;
}

static s32 func_001C50DC(TableScript *script)
{
    script->operand.halves[0] = D_80197AFC == D_80197AE6;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C510C(TableScript *script)
{
    s32 index = COMMAND_OPERAND(script);

    g_stage_site_records[index].flags &= ~6;
    if (script->cursor.fetched[1]) {
        g_stage_site_records[index].flags |= 4;
    } else {
        g_stage_site_records[index].flags |= 2;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5170(TableScript *script)
{
    u16 flags = g_stage_site_records[(u16)COMMAND_OPERAND(script)].flags;

    if (flags & 2) {
        script->operand.halves[0] = 0;
    } else if (flags & 4) {
        script->operand.halves[0] = 1;
    } else {
        for (;;) {
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C51D0(TableScript *script)
{
    u8 *saved_pc = *(u8 **)(script->cursor.fetched + 4);

    D_80196AEC |= 2;
    script->cursor.fetched += 8;
    D_801971E8 = saved_pc;
    return 0;
}

s32 func_001C5208(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[script->operand.words[0]];

    if (table_script_unit_active(unit)) {
        u8 *command = script->cursor.fetched;
        func_00131A14(unit, command[2], command[3]);
    }
    script->cursor.fetched += 4;
    return 0;
}

s32 func_001C5280(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[(u16)COMMAND_OPERAND(script)];

    if (table_script_unit_active(unit)) {
        u8 *entry = (u8 *)func_00147B80((s32)unit);
        if (entry) {
            entry[0xC8] = script->cursor.fetched[1];
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

s32 func_001C530C(TableScript *script)
{
    func_001BDB98();
    func_001BA37C();
    *(u16 *)&D_80230594 = 0;
    D_802305A4 = 0;
    bzero(D_802305A8, sizeof(D_802305A8));
    func_0005c1a8();
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5370(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[(u16)COMMAND_OPERAND(script)];

    if (table_script_unit_active(unit)) {
        D_80197207[unit->squad_index][0] = script->cursor.fetched[1];
    }
    script->cursor.fetched += 4;
    return 0;
}

s32 func_001C53EC(TableScript *script)
{
    MapUnit *unit = g_map_unit_ptrs[(u16)COMMAND_OPERAND(script)];

    if (table_script_unit_active(unit)) {
        func_0010746C(unit);
        unit->words_7c[2] = -1;
        unit->words_7c[1] = -1;
        unit->flags &= ~0x2000;
        unit->dest_pos[0] = unit->pos[0];
        unit->dest_pos[1] = unit->pos[1];
        unit->dest_pos[2] = unit->pos[2];
        unit->home_tile = unit->map_cell;
        {
            float angle = D_8022CFF0[script->cursor.fetched[1]];
            unit->flags |= 2;
            unit->field_20 = 0;
            unit->target_angle = angle;
        }
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C54D0(TableScript *script)
{
    TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;

    D_801F1060[command->selector] = ((100 - (u16)command->operand) * 168) / 100;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5538(TableScript *script)
{
    TableModeCommand *command = (TableModeCommand *)script->cursor.fetched;
    u8 member = command->selector;
    CharacterRecord *record = &g_player_character_records[member].record;
    s32 percent = (u16)command->operand;

    record->hp = (record->max_hp * percent) / 100;
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C559C(TableScript *script)
{
    D_801F105E = (u16)COMMAND_OPERAND(script);
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C55C0(TableScript *script)
{
    script->operand.halves[0] = (D_80196AEC >> 5) & 1;
    script->cursor.fetched += 4;
    return 0;
}

void func_001C55E8(void)
{
    u32 selected = 0;
    u32 index;
    Panel *panel;

    if (D_801F0DE0 == 4) {
        for (index = 0; index < 6; index++) {
            if (D_8022D0C0[index].key.id == D_80196F58) {
                selected = index;
                break;
            }
        }
    }
    if (selected) {
        D_802305C5 = 0;
        func_001C3EBC(selected);
    } else {
        D_802305C4 = 0;
        D_802305C6.index = 0;
        panel = panel_find_by_id(0x5600);
        if (panel) {
            panel_destroy(panel);
        }
        func_001C4298();
    }
}

/* Entry points selected by the resource table. */
static const TableScriptWord D_8022D6B4[107];
static const TableScriptWord D_8022DC10[56];
static const TableScriptWord D_8022E234[35];
static const TableScriptWord D_8022E370[352];
static const TableScriptWord D_8022EE8C[97];
static const TableScriptWord D_8022F0EC[109];
static const TableScriptWord D_8022F484[55];
static const TableScriptWord D_8022F608[294];
static const TableScriptWord D_8022FB50[608];

/* The null first pointer lies in the last word of the text pool row. */
static TableScriptEntry D_8022CF98[] = {
    { 0, -1 },
    { D_8022D6B4, 7 },
    { D_8022DC10, 2 },
    { D_8022E234, 3 },
    { D_8022E370, 4 },
    { D_8022EE8C, 5 },
    { D_8022F0EC, 6 },
    { D_8022F484, 1 },
    { D_8022F608, 8 },
    { D_8022FB50, 9 },
};
static s32 D_8022CFE8[] = { 2, 4 };
static float D_8022CFF0[] = { 0.25f, 0.5f, 0.75f, 0.0f };
static s32 D_8022D000[] = { 45, 9, 30, 20 };

/* The setup record at ROM 0x001C2F94 selects the opcode and panel callbacks. */
TableScriptHandler D_8022D010[] = {
    func_001C4B00, func_001C4B2C, func_001C4B58, func_001C4B8C,
    func_001C4C2C, func_001C4CA8, func_001C4CCC, func_001C4D48,
    func_001C4D68, func_001C4D84, func_001C4DAC, func_001C4DD4,
    func_001C4E0C, func_001C4E44, func_001C4E6C, func_001C4E94,
    func_001C3584, func_001C35E0, func_001C4EE4, func_001C3620,
    func_001C4F34, func_001C4F98, func_001C4FF4, func_001C5034,
    func_001C5068, func_001C509C, func_001C3754, func_001C50DC,
    func_001C510C, func_001C5170, func_001C51D0, func_001C5208,
    func_001C5280, func_001C3864, func_001C530C, func_001C5370,
    func_001C53EC, func_001C3A5C, func_001C3C10, func_001C54D0,
    func_001C5538, func_001C3D14, func_001C559C, func_001C55C0,
};

static TablePanel D_8022D0C0[] = {
    { { .id = -1 }, 0, 0, 0, 0, 0 },
    { { .id = 18 }, (void *)g_tutorial_panel_text.gatherInfo, 27, 18, 293, 58 },
    { { .id = 19 }, (void *)g_tutorial_panel_text.displayReport, 27, 18, 293, 58 },
    { { .id = 20 }, (void *)g_tutorial_panel_text.buyItems, 27, 18, 293, 58 },
    { { .id = 22 }, (void *)g_tutorial_panel_text.reassignCharacter, 27, 18, 293, 58 },
    { { .id = 24 }, (void *)g_tutorial_panel_text.transferItem, 27, 18, 293, 58 },
};

static u16 s_panelDelay = 10;

static TablePanel D_8022D124[] = {
    { { .mode = 38 }, (void *)g_tutorial_panel_text.reportHelp, 27, 18, 292, 60 },
    { { .mode = 36 }, (void *)g_tutorial_panel_text.shopHelp, 28, 182, 292, 224 },
    { { .mode = 40 }, (void *)g_tutorial_panel_text.reassignHelp, 28, 182, 292, 224 },
    { { .mode = 37 }, (void *)g_tutorial_panel_text.transferHelp, 28, 182, 292, 224 },
};

void (*D_8022D164[])(void) = {
    0, func_001C4A08, func_001C55E8, func_001C48B0,
    func_001C44B4,
};
static u32 s_callbackPadding[2] = { 0 };

static const char s_dedasi0[12] = "dedasi_000";

static const char s_dedasi1[12] = "dedasi_001";

static const TableScriptWord s_script_D198[11] = {
    TS_LABEL(s_dedasi0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x28, 0, 0),
    TS_CMD(0x28, 1, 0),
    TS_CMD(0x80, 0, 0),
    TS_CMD(0x83, 0, 44),
    TS_WAIT(30),
    TS_RETURN,
};

static const TableScriptWord s_script_D1C4[12] = {
    TS_LABEL(s_dedasi1),
    TS_CMD(0xA2, 0, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x28, 0, 0),
    TS_CMD(0x28, 1, 0),
    TS_CMD(0x85, 0, 0),
    TS_CMD(0x83, 0, 44),
    TS_WAIT(30),
    TS_RETURN,
};

static const TableScriptWord s_script_D1F4[7] = {
    TS_CMD(0x9B, 0, 0),
    TS_IF_TRUE(s_script_D198),
    TS_JUMP(s_script_D1C4),
};

static const char s_comeHere0[16] = "come here 000";

static const char s_comeHere1[16] = "come here 001";

static const char s_comeHere2[16] = "come here 002";

static const s8 s_bits_D240[28] = {
    1, 2, 3, 4, 7, 9, 10, 11, 12, 13, 14, 15,
    16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 36,
    39, -1,
};

static const s8 s_bits_D25C[28] = {
    1, 2, 3, 4, 7, 9, 11, 12, 13, 14, 15, 16,
    17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 36, 39,
    -1,
};

static const TableScriptWord s_script_D278[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_D290[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_D2A8[6] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_D2C0[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord s_script_D2D8[97] = {
    TS_CMD(0x9A, 1, 0), { .bits = s_bits_D240 },
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x86, 1, 0),
    TS_TEXT(1, 0, 160, 60, 15),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CMD(0x84, 0, 0),
    TS_CALL(s_script_D278),
    TS_WAIT(15),
    TS_CALL(s_script_D2C0),
    TS_WAIT(15),
    TS_CALL(s_script_D278),
    TS_WAIT(15),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_PANEL(0, 27, 24, 293, 58, 9, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CENTER(1, 169, 215),
    TS_EXTENTS(1, 16, 16, 16, 16, 16),
    TS_PANEL(1, 27, 24, 293, 58, 11, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_CLEAR_SLOT(1),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 12, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 1),
    TS_MARK(0),
    TS_MARK(1),
    TS_MARK(2),
    TS_MARK(3),
    TS_MARK(4),
    TS_MARK(5),
    TS_MARK(6),
    TS_MARK(7),
    TS_MARK(8),
    TS_MARK(9),
    TS_MARK(12),
    TS_MARK(10),
    TS_MARK(13),
    TS_MARK(14),
    TS_MARK(15),
    TS_LABEL(s_comeHere0),
    TS_LABEL(s_comeHere1),
    TS_LABEL(s_comeHere2),
};

static const TableScriptWord s_script_D45C[9] = {
    TS_TEXT(2, 0x0A01, 160, 22, 16),
    TS_CMD(0xA6, 0, 0),
    TS_CMD(0x11, 0, 1),
    TS_CMD(0xA6, 1, 0),
    TS_WAIT(1),
    TS_JUMP(s_script_D45C),
};

static const TableScriptWord s_script_D480[7] = {
    TS_CMD(0x11, 0, 0x0101),
    TS_CMD(0x1C, 0, 1),
    TS_CMD(0x28, 1, 0),
    TS_CMD(0x83, 0, 44),
    TS_WAIT(30),
    TS_JUMP(s_script_D2D8),
};

static const TableScriptWord s_script_D49C[134] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x28, 1, 2),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 14),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(15),
    TS_PANEL(1, 27, 188, 293, 222, 10, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_CMD(0x91, 0, 0xFFFF),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x85, 0, 0),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_D2A8),
    TS_WAIT(15),
    TS_CENTER(1, 107, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(60),
    TS_CALL(s_script_D278),
    TS_CLEAR_SLOT(1),
    TS_WAIT(15),
    TS_LOOP(2),
        TS_CALL(s_script_D278),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CALL(s_script_D290),
    TS_WAIT(15),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_START(1, s_script_D45C),
    TS_WAIT(30),
    TS_UNMASK_INPUT(0x8F00),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_D240 },
    TS_CMD(0x80, 0, 4),
    TS_CENTER(1, 134, 131),
    TS_EXTENTS(1, 16, 25, 26, 17, 18),
    TS_CMD(0x27, 0, 1),
    TS_CMD(0x80, 0, 1),
    TS_MASK_INPUT(0x8F00),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x27, 1, 0),
    TS_CENTER(1, 60, 102),
    TS_EXTENTS(1, 16, 26, 26, 18, 18),
    TS_PANEL(0, 27, 188, 293, 222, 8, 0x16),
    TS_UNMASK_INPUT(0x0010),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CLEAR_SLOT(1),
    TS_UNMASK_INPUT(0xCF00),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x9A, 1, 0), { .bits = s_bits_D240 },
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_D25C },
    TS_CMD(0x92, 0, 1),
    TS_CMD(0x93, 0, 1),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(10),
    TS_CMD(0x82, 0, 0),
    TS_IF_TRUE(s_script_D480),
    TS_UNMASK_INPUT(0xCF00),
    TS_WAIT(10),
    TS_CMD(0x94, 0, 0),
    TS_CMD(0x1C, 0, 1),
    TS_CMD(0x95, 0, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x28, 1, 0),
    TS_CMD(0x83, 0, 44),
    TS_WAIT(30),
    TS_JUMP(s_script_D2D8),
};

static const TableScriptWord D_8022D6B4[107] = {
    TS_CALL(s_script_D1F4),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_CMD(0x9E, 0, 0), { .script = s_script_D49C },
    TS_TEXT(1, 0, 160, 60, 13),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_D278),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_D278),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CENTER(1, 134, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_CALL(s_script_D278),
    TS_CLEAR_SLOT(1),
    TS_CENTER(1, 143, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_CALL(s_script_D278),
    TS_CLEAR_SLOT(1),
    TS_WAIT(60),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x20, 0, 0x0A00),
    TS_WAIT(30),
    TS_CMD(0x91, 0, 1),
    TS_CMD(0x90, 0, 24),
    TS_CMD(0x80, 0, 1),
    TS_CMD(0x21, 0, 0x0A00),
    TS_LOOP(2),
        TS_WAIT(15),
        TS_CALL(s_script_D278),
    TS_END_LOOP,
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_CMD(0x28, 1, 2),
    TS_WAIT(120),
    TS_CMD(0x83, 0, 44),
    TS_PANEL(0, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x92, 1, 0),
    TS_CMD(0x86, 0, 0),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x93, 0, 1),
    TS_WAIT(60),
    TS_ENABLE_INPUT(0x8000),
    TS_CMD(0x95, 0, 0),
    TS_WAIT(60),
    TS_WAIT(-1),
};

static const s8 s_bits_D860[12] = {
    0, 1, 2, 3, 4, 35, 36, 25, -1,
};

static const TableScriptWord s_script_D86C[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_D884[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_D89C[6] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_D8B4[6] = {
    TS_CMD(0x22, 0, 0x0200),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0200),
    TS_RETURN,
};

static const TableScriptWord s_script_D8CC[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord s_script_D8E4[6] = {
    TS_CMD(0x22, 0, 0x0800),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0800),
    TS_RETURN,
};

static const TableScriptWord s_script_D8FC[80] = {
    TS_CMD(0x80, 0, 40),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(60),
    TS_ENABLE_INPUT(0x8000),
    TS_WAIT(30),
    TS_PANEL(2, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(30),
    TS_POSITION(0, -30, 120),
    TS_MOVE(0, 20, 65, 120),
    TS_WAIT(60),
    TS_CALL(s_script_D8B4),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(15),
    TS_CALL(s_script_D8B4),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(15),
    TS_CALL(s_script_D89C),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(15),
    TS_CALL(s_script_D89C),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(15),
    TS_PANEL(3, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(10),
    TS_CALL(s_script_D884),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CALL(s_script_D884),
    TS_WAIT(60),
    TS_CALL(s_script_D884),
    TS_MOVE(0, 20, -30, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(15),
    TS_UNMASK_INPUT(0xFF3F),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_JUMP(s_script_D8FC),
};

static const TableScriptWord s_script_DA3C[66] = {
    TS_CMD(0x80, 0, 37),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_D86C),
    TS_WAIT(60),
    TS_CALL(s_script_D86C),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_D8CC),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_CALL(s_script_D86C),
    TS_WAIT(30),
    TS_WAIT(30),
    TS_CALL(s_script_D86C),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_D8E4),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_CALL(s_script_D89C),
    TS_WAIT(15),
    TS_CALL(s_script_D86C),
    TS_WAIT(30),
    TS_WAIT(30),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(15),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_PANEL(0, 27, 188, 293, 222, 8, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(15),
    TS_UNMASK_INPUT(0xFF3F),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_JUMP(s_script_DA3C),
};

static const TableScriptWord s_script_DB44[41] = {
    TS_START(1, s_script_D8FC),
    TS_START(2, s_script_DA3C),
    TS_CMD(0x27, 0, 2),
    TS_WAIT_SIGNAL(0x84636384),
    TS_CMD(0x27, 1, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(4),
    TS_CMD(0x9A, 1, 0), { .bits = s_bits_D860 },
    TS_LOOP(2),
        TS_WAIT(20),
        TS_ENABLE_INPUT(0x4000),
    TS_END_LOOP,
    TS_WAIT(10),
    TS_TEXT(1, 0, 160, 60, 10),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(1, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 2),
};

static const TableScriptWord s_script_DBE8[10] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x80, 0, 4),
    TS_WAIT(8),
    TS_UNMASK_INPUT(0xFF3F),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_JUMP(s_script_DB44),
};

static const TableScriptWord D_8022DC10[56] = {
    TS_CALL(s_script_D1F4),
    TS_CMD(0x9E, 0, 0), { .script = s_script_DBE8 },
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_TEXT(1, 0, 160, 60, 9),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_LOOP(2),
        TS_CALL(s_script_D86C),
        TS_WAIT(30),
    TS_END_LOOP,
    TS_PANEL(0, 27, 24, 293, 58, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_UNMASK_INPUT(0xFF3F),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_D860 },
    TS_CENTER(1, 170, 131),
    TS_EXTENTS(1, 16, 25, 26, 17, 18),
    TS_CMD(0x27, 0, 3),
    TS_WAIT_SIGNAL(0x32993829),
    TS_CMD(0x27, 1, 0),
    TS_JUMP(s_script_DB44),
};

static const s8 s_bits_DCF0[16] = {
    0, 1, 2, 3, 4, 39, 11, 12, 13, 14, 16, 26,
    -1,
};

static const s8 s_bits_DD00[16] = {
    0, 1, 2, 3, 4, 36, 39, 25, 11, 12, 7, 9,
    10, 26, -1,
};

static const TableScriptWord s_script_DD10[5] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_ENABLE_INPUT(0x8000),
    TS_CMD(0x20, 0, 0),
    TS_RETURN,
};

static const TableScriptWord s_script_DD24[5] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_DD38[5] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_DD4C[5] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_DD60[8] = {
    TS_TEXT(2, 0x0A01, 160, 22, 12),
    TS_CMD(0xA6, 0, 0),
    TS_CMD(0x11, 0, 1),
    TS_CMD(0xA6, 1, 0),
    TS_JUMP(s_script_DD60),
};

static const TableScriptWord s_script_DD80[8] = {
    TS_TEXT(2, 0x0A00, 160, 22, 11),
    TS_CMD(0xA6, 0, 0),
    TS_CMD(0x11, 0, 0),
    TS_CMD(0xA6, 1, 0),
    TS_JUMP(s_script_DD80),
};

static const TableScriptWord s_script_DDA0[108] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(15),
    TS_CMD(0xA1, 0, 0), { .pair = { 618, 0 } },
    TS_TEXT(1, 0x0A00, 160, 60, 10),
    TS_PANEL(0, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x11, 0, 0x0100),
    TS_MASK_INPUT(0xFF3F),
    TS_WAIT(10),
    TS_CMD(0x91, 0, 3),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_CMD(0x85, 0, 0),
    TS_CMD(0x83, 0, 44),
    TS_CMD(0xA8, 1, 55),
    TS_CMD(0x9A, 1, 0), { .bits = s_bits_DD00 },
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_DCF0 },
    TS_POSITION(0, 355, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_WAIT(10),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_CALL(s_script_DD10),
    TS_WAIT(30),
    TS_CALL(s_script_DD10),
    TS_WAIT(30),
    TS_CENTER(1, 152, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_LOOP(1),
        TS_CALL(s_script_DD24),
        TS_WAIT(30),
    TS_END_LOOP,
    TS_CALL(s_script_DD10),
    TS_CLEAR_SLOT(1),
    TS_WAIT(30),
    TS_CENTER(1, 171, 131),
    TS_EXTENTS(1, 16, 24, 25, 17, 18),
    TS_MOVE(0, 20, 355, 120),
    TS_WAIT(30),
    TS_CLEAR_SLOT(0),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_UNMASK_INPUT(0x0010),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_UNMASK_INPUT(0xCF10),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x27, 0, 4),
    TS_WAIT_SIGNAL(0x89265651),
    TS_CMD(0x27, 1, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(10),
    TS_LOOP(4),
        TS_WAIT(10),
        TS_ENABLE_INPUT(0x4000),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x92, 0, 1),
    TS_CMD(0x86, 1, 0),
    TS_WAIT(30),
    TS_CMD(0xA8, 1, 100),
    TS_CMD(0x96, 0, 3),
};

static const TableScriptWord s_script_DF50[4] = {
    TS_CMD(0xA5, 0, 0),
    TS_SIGNAL(0x4938128A),
    TS_CMD(0x01, 0, 0),
};

static const TableScriptWord s_script_DF60[6] = {
    TS_MASK_INPUT(0xFF3F),
    TS_WAIT_SIGNAL(0x4938128A),
    TS_WAIT(1),
    TS_JUMP(s_script_DDA0),
};

static const TableScriptWord s_script_DF78[10] = {
    TS_MASK_INPUT(0xFF3F),
    TS_WAIT(30),
    TS_CMD(0x82, 0, 0),
    TS_IF_TRUE(s_script_DF60),
    TS_UNMASK_INPUT(0xC000),
    TS_CMD(0x80, 0, 0),
    TS_JUMP(s_script_DF60),
    TS_WAIT(-1),
};

static const TableScriptWord s_script_DFA0[6] = {
    TS_WAIT(4),
    TS_CMD(0x1C, 0, 1),
    TS_CMD(0x11, 0, 1),
    TS_JUMP(s_script_DF78),
    TS_WAIT(-1),
};

static const TableScriptWord s_script_DFB8[32] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_DD00 },
    TS_START(2, s_script_DF50),
    TS_START(1, s_script_DD60),
    TS_WAIT(1),
    TS_UNMASK_INPUT(0xCF10),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x93, 0, 3),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(30),
    TS_CMD(0x82, 0, 0),
    TS_IF_TRUE(s_script_DFA0),
    TS_CMD(0x94, 0, 0),
    TS_WAIT(4),
    TS_CMD(0x1C, 0, 1),
    TS_UNMASK_INPUT(0xC000),
    TS_CMD(0x95, 0, 0),
    TS_JUMP(s_script_DF78),
    TS_WAIT(-1),
};

static const TableScriptWord s_script_E038[7] = {
    TS_CMD(0x81, 0, 0),
    TS_UNMASK_INPUT(0xC000),
    TS_CMD(0x80, 0, 0),
    TS_MASK_INPUT(0xC000),
    TS_SIGNAL(0x49381289),
    TS_CMD(0x01, 0, 0),
};

static const TableScriptWord s_script_E054[7] = {
    TS_CMD(0xA5, 0, 0),
    TS_IF_FALSE(s_script_E038),
    TS_WAIT(4),
    TS_SIGNAL(0x49381289),
    TS_CMD(0x01, 0, 0),
};

static const TableScriptWord s_script_E070[113] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_START(2, s_script_E054),
    TS_WAIT(1),
    TS_WAIT_SIGNAL(0x49381289),
    TS_CMD(0x83, 0, 44),
    TS_MASK_INPUT(0xFF3F),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_UNMASK_INPUT(0xC000),
    TS_CMD(0xA1, 0, 0), { .pair = { 617, 0 } },
    TS_CMD(0x84, 0, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_TEXT(1, 0x0A00, 160, 60, 9),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0xAA, 0, 0),
    TS_CMD(0x92, 0, 1),
    TS_CMD(0x86, 0, 0),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x86, 1, 0),
    TS_CMD(0xA4, 2, 1),
    TS_WAIT(5),
    TS_CMD(0xA4, 2, 0),
    TS_WAIT(15),
    TS_POSITION(0, 355, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_LOOP(4),
        TS_CALL(s_script_DD10),
        TS_WAIT(30),
    TS_END_LOOP,
    TS_CMD(0x20, 0, 0x0400),
    TS_WAIT(30),
    TS_CMD(0x91, 0, 3),
    TS_CMD(0x90, 0, 24),
    TS_CMD(0x80, 0, 1),
    TS_CMD(0x21, 0, 0x0400),
    TS_WAIT(10),
    TS_CALL(s_script_DD10),
    TS_WAIT(30),
    TS_CENTER(3, 61, 24),
    TS_EXTENTS(3, 16, 46, 19, 46, 19),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_CALL(s_script_DD38),
    TS_WAIT(30),
    TS_CALL(s_script_DD4C),
    TS_WAIT(30),
    TS_CALL(s_script_DD10),
    TS_WAIT(30),
    TS_CLEAR_SLOT(3),
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_LOOP(2),
        TS_CALL(s_script_DD4C),
        TS_WAIT(30),
    TS_END_LOOP,
    TS_MOVE(0, 20, 355, 120),
    TS_WAIT(30),
    TS_CLEAR_SLOT(0),
    TS_START(1, s_script_DD80),
    TS_WAIT(30),
    TS_CMD(0x9A, 0, 0), { .bits = s_bits_DD00 },
    TS_UNMASK_INPUT(0xCF10),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_CMD(0x9E, 0, 0), { .script = s_script_DFB8 },
    TS_CMD(0x80, 0, 17),
    TS_CMD(0x1C, 0, 1),
    TS_CMD(0x11, 0, 0),
    TS_WAIT(-1),
};

static const TableScriptWord D_8022E234[35] = {
    TS_CALL(s_script_D1F4),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x86, 0, 0),
    TS_CMD(0x92, 0, 1),
    TS_CMD(0x86, 0, 0),
    TS_CMD(0x9C, 1, 3),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_WAIT(15),
    TS_CMD(0x28, 1, 2),
    TS_CMD(0x97, 0, 0),
    TS_WAIT(30),
    TS_CMD(0x98, 0, 0),
    TS_WAIT(30),
    TS_CMD(0x80, 0, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_WAIT(30),
    TS_CMD(0xA1, 0, 0), { .pair = { 616, 0 } },
    TS_TEXT(1, 0x0A00, 160, 60, 8),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_CMD(0x85, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_CMD(0x9E, 0, 0), { .script = s_script_E070 },
    TS_CMD(0x80, 0, 17),
    TS_UNMASK_INPUT(0xC000),
    TS_WAIT(-1),
};

static const char s_label_E2C0[4] = "\210\353";

static const char s_label_E2C4[4] = "\223\363";

static const char s_label_E2C8[4] = "\216Q";

static const char s_label_E2CC[16] =
    "\216l\224\324\226\332\202\266\202\341\201`\201I";

static const TableScriptWord s_script_E2DC[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_E2F4[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_E30C[6] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_E324[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord s_script_E33C[6] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const s8 s_bits_E354[28] = {
    0, 1, 2, 3, 4, 7, 9, 10, 11, 12, 13, 14,
    15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 36,
    39, -1,
};

static const TableScriptWord D_8022E370[352] = {
    TS_CALL(s_script_D1F4),
    TS_LABEL(s_label_E2CC),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_CMD(0x9A, 1, 0), { .bits = s_bits_E354 },
    TS_TEXT(1, 0, 160, 60, 21),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 18),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_E33C),
    TS_WAIT(15),
    TS_CENTER(1, 144, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_E30C),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CALL(s_script_E2DC),
    TS_CLEAR_SLOT(1),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_PANEL(0, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 22),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 9, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CMD(0xA7, 0, 100),
    TS_CMD(0xA7, 1, 100),
    TS_CMD(0xA7, 2, 35),
    TS_CMD(0xA7, 3, 65),
    TS_WAIT(30),
    TS_CALL(s_script_E30C),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 10, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CENTER(1, 161, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_CALL(s_script_E2DC),
    TS_MOVE(0, 20, 250, 50),
    TS_CLEAR_SLOT(1),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 11, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_LOOP(4),
        TS_WAIT(30),
        TS_CALL(s_script_E324),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_PANEL(0, 27, 188, 293, 222, 12, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CENTER(1, 209, 147),
    TS_EXTENTS(1, 16, 33, 15, 33, 15),
    TS_WAIT(60),
    TS_PANEL(0, 27, 188, 293, 222, 13, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CLEAR_SLOT(1),
    TS_CENTER(1, 209, 114),
    TS_EXTENTS(1, 16, 33, 15, 33, 15),
    TS_WAIT(60),
    TS_WAIT(60),
    TS_CLEAR_SLOT(1),
    TS_PANEL(0, 27, 188, 293, 222, 14, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 17, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_WAIT(30),
    TS_CALL(s_script_E2F4),
    TS_WAIT(15),
    TS_MOVE(0, 20, 360, 50),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_TEXT(1, 0, 160, 60, 19),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CENTER(1, 197, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_E30C),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CALL(s_script_E2DC),
    TS_CLEAR_SLOT(1),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_CMD(0x8F, 0, 0),
    TS_WAIT(60),
    TS_ENABLE_INPUT(0x8000),
    TS_WAIT(10),
    TS_CMD(0x8F, 0, 1),
    TS_WAIT(60),
    TS_ENABLE_INPUT(0x8000),
    TS_CMD(0x80, 0, 3),
    TS_PANEL(0, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 20),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_E2F4),
    TS_WAIT(15),
    TS_CMD(0x20, 0, 0x0600),
    TS_WAIT(30),
    TS_CMD(0x91, 0, 3),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_CMD(0x21, 0, 0x0600),
    TS_WAIT(5),
    TS_CMD(0x85, 0, 0),
    TS_WAIT(15),
    TS_LOOP(2),
        TS_CALL(s_script_E2DC),
        TS_WAIT(30),
    TS_END_LOOP,
    TS_CENTER(1, 189, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_LOOP(3),
        TS_CALL(s_script_E30C),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CALL(s_script_E2DC),
    TS_CLEAR_SLOT(1),
    TS_WAIT(5),
    TS_MOVE(0, 10, 255, 140),
    TS_WAIT(10),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_LOOP(5),
        TS_CALL(s_script_E30C),
        TS_WAIT(45),
    TS_END_LOOP,
    TS_MOVE(0, 20, 350, 140),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_UNMASK_INPUT(0xFF30),
    TS_CMD(0x80, 0, 4),
    TS_MASK_INPUT(0xFF3F),
    TS_WAIT(10),
    TS_PANEL(0, 27, 24, 293, 58, 8, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 4),
    TS_MARK(0),
    TS_MARK(1),
    TS_MARK(2),
    TS_MARK(3),
    TS_MARK(4),
    TS_MARK(5),
    TS_MARK(6),
    TS_MARK(7),
    TS_MARK(8),
    TS_MARK(18),
    TS_MARK(19),
    TS_MARK(20),
    TS_MARK(21),
    TS_LABEL(s_label_E2C0),
    TS_LABEL(s_label_E2C4),
    TS_LABEL(s_label_E2C8),
    TS_LABEL(s_label_E2CC),
};

static const TableScriptWord s_script_E8F0[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_E908[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_E920[6] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_E938[6] = {
    TS_CMD(0x22, 0, 0x0200),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0200),
    TS_RETURN,
};

static const TableScriptWord s_script_E950[6] = {
    TS_CMD(0x22, 0, 0x0800),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0800),
    TS_RETURN,
};

static const TableScriptWord s_script_E968[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord s_script_E980[108] = {
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0xA3, 0, 1),
    TS_TEXT(1, 0, 160, 60, 25),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_PANEL(3, 27, 188, 293, 222, 12, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_E8F0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_WAIT(20),
    TS_CENTER(3, 152, 131),
    TS_EXTENTS(3, 16, 17, 18, 17, 18),
    TS_CALL(s_script_E920),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(3),
    TS_WAIT(10),
    TS_CENTER(3, 134, 131),
    TS_EXTENTS(3, 16, 17, 18, 17, 18),
    TS_WAIT(60),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(3),
    TS_WAIT(30),
    TS_PANEL(0, 27, 24, 293, 58, 13, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(15),
    TS_CALL(s_script_E968),
    TS_WAIT(15),
    TS_WAIT(15),
    TS_PANEL(1, 27, 24, 293, 58, 14, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(15),
    TS_CALL(s_script_E968),
    TS_WAIT(15),
    TS_WAIT(15),
    TS_PANEL(2, 27, 24, 293, 58, 15, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(15),
    TS_CALL(s_script_E968),
    TS_WAIT(15),
    TS_WAIT(15),
    TS_PANEL(3, 27, 24, 293, 58, 16, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(45),
    TS_WAIT(30),
    TS_PANEL(0, 27, 24, 293, 58, 17, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_E908),
    TS_WAIT(15),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_ENABLE_INPUT(0x4000),
    TS_WAIT(15),
    TS_RETURN,
};

static const TableScriptWord s_script_EB30[106] = {
    TS_WAIT(30),
    TS_TEXT(1, 3, 160, 60, 24),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0103),
    TS_WAIT(30),
    TS_PANEL(3, 27, 24, 293, 58, 8, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_CENTER(2, 152, 131),
    TS_EXTENTS(2, 16, 17, 18, 17, 18),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(2),
    TS_WAIT(30),
    TS_CENTER(1, 189, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_LOOP(2),
        TS_CALL(s_script_E920),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(1),
    TS_WAIT(30),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 9, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_E950),
    TS_WAIT(15),
    TS_CALL(s_script_E920),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_WAIT(15),
    TS_WAIT(30),
    TS_CENTER(2, 32, 48),
    TS_EXTENTS(2, 16, 17, 18, 17, 18),
    TS_PANEL(1, 27, 188, 293, 222, 10, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_E968),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_MOVE(0, 20, 263, 112),
    TS_LOOP(2),
        TS_CALL(s_script_E8F0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CLEAR_SLOT(2),
    TS_WAIT(30),
    TS_PANEL(2, 27, 188, 293, 222, 11, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(30),
    TS_CALL(s_script_E908),
    TS_WAIT(15),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_ENABLE_INPUT(0x4000),
        TS_WAIT(20),
    TS_END_LOOP,
    TS_RETURN,
};

static const TableScriptWord s_script_ECD8[109] = {
    TS_TEXT(1, 0, 160, 60, 23),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(60),
    TS_PANEL(3, 27, 24, 293, 58, 3, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_CENTER(2, 152, 131),
    TS_EXTENTS(2, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(2),
    TS_WAIT(30),
    TS_CENTER(2, 152, 131),
    TS_EXTENTS(2, 16, 17, 18, 17, 18),
    TS_CALL(s_script_E920),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_CLEAR_SLOT(2),
    TS_WAIT(30),
    TS_WAIT(60),
    TS_PANEL(1, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_WAIT(15),
    TS_WAIT(60),
    TS_PANEL(3, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(15),
    TS_CALL(s_script_E950),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_WAIT(15),
    TS_WAIT(60),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(15),
    TS_CALL(s_script_E968),
    TS_WAIT(15),
    TS_CALL(s_script_E938),
    TS_WAIT(15),
    TS_CALL(s_script_E8F0),
    TS_WAIT(15),
    TS_LOOP(2),
        TS_CALL(s_script_E920),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_CALL(s_script_E8F0),
    TS_WAIT(15),
    TS_WAIT(60),
    TS_PANEL(2, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(30),
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(15),
    TS_LOOP(2),
        TS_ENABLE_INPUT(0x4000),
        TS_WAIT(20),
    TS_END_LOOP,
    TS_RETURN,
};

static const TableScriptWord D_8022EE8C[97] = {
    TS_CALL(s_script_D1F4),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_CMD(0x91, 0, 1),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_WAIT(5),
    TS_CMD(0x85, 0, 0),
    TS_WAIT(10),
    TS_WAIT(15),
    TS_TEXT(1, 0, 160, 60, 21),
    TS_WAIT(30),
    TS_PANEL(1, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(1),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_CALL(s_script_E980),
    TS_CALL(s_script_ECD8),
    TS_CALL(s_script_EB30),
    TS_WAIT(60),
    TS_PANEL(3, 27, 188, 293, 222, 20, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 5),
    TS_MARK(0),
    TS_MARK(1),
    TS_MARK(2),
    TS_MARK(3),
    TS_MARK(4),
    TS_MARK(5),
    TS_MARK(6),
    TS_MARK(7),
    TS_MARK(8),
    TS_MARK(9),
    TS_MARK(10),
    TS_MARK(11),
    TS_MARK(12),
    TS_MARK(13),
    TS_MARK(14),
    TS_MARK(15),
    TS_MARK(16),
    TS_MARK(17),
    TS_MARK(18),
    TS_MARK(19),
    TS_MARK(20),
    TS_MARK(21),
    TS_MARK(22),
    TS_MARK(23),
    TS_MARK(24),
    TS_MARK(25),
    TS_MARK(26),
};

static const TableScriptWord s_script_F010[5] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_ENABLE_INPUT(0x8000),
    TS_CMD(0x20, 0, 0),
    TS_RETURN,
};

static const TableScriptWord s_script_F024[5] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_F038[5] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_F04C[5] = {
    TS_CMD(0x22, 0, 0x0200),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0200),
    TS_RETURN,
};

static const TableScriptWord s_script_F060[5] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_F074[5] = {
    TS_CMD(0x22, 0, 0x0020),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0020),
    TS_RETURN,
};

static const TableScriptWord s_script_F088[5] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const char s_comeHere_F09C[16] = "come here 000";

static const TableScriptWord s_script_F0AC[16] = {
    TS_CMD(0x80, 0, 0),
    TS_CMD(0x83, 0, 44),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x16, 0, 0),
    TS_CMD(0x8D, 0, 0),
    TS_WAIT(10),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x92, 0, 0),
    TS_CMD(0x9F, 0, 0),
    TS_CMD(0x96, 0, 6),
};

static const TableScriptWord D_8022F0EC[109] = {
    TS_CALL(s_script_D1F4),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x9E, 0, 0), { .script = s_script_F0AC },
    TS_CMD(0x91, 0, 3),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_CMD(0x85, 0, 0),
    TS_TEXT(1, 0x0A00, 160, 60, 4),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CMD(0x11, 0, 0x0100),
    TS_POSITION(0, 355, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_WAIT(20),
    TS_LOOP(4),
        TS_WAIT(20),
        TS_CALL(s_script_F010),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_CMD(0x91, 0, 4),
    TS_CMD(0x90, 0, 24),
    TS_CMD(0x80, 0, 1),
    TS_LOOP(2),
        TS_WAIT(20),
        TS_CALL(s_script_F010),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_CMD(0x91, 0, 3),
    TS_CMD(0x90, 0, 48),
    TS_CMD(0x80, 0, 44),
    TS_CMD(0x85, 0, 0),
    TS_CMD(0x28, 1, 2),
    TS_WAIT(60),
    TS_CMD(0x85, 0, 44),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x85, 0, 0),
    TS_MOVE(0, 20, 355, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_UNMASK_INPUT(0x0F00),
    TS_CMD(0x17, 0, 0),
    TS_CMD(0x8E, 0, 0),
    TS_WAIT(120),
    TS_CMD(0x99, 0, 51),
    TS_CMD(0x80, 0, 17),
    TS_UNMASK_INPUT(0xC000),
    TS_LABEL(s_comeHere_F09C),
    TS_WAIT(-1),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x00),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x00),
    TS_PANEL(0, 27, 188, 293, 222, 2, 0x00),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x00),
    TS_CALL(s_script_F010),
    TS_CALL(s_script_F024),
    TS_CALL(s_script_F038),
    TS_CALL(s_script_F04C),
    TS_CALL(s_script_F060),
    TS_CALL(s_script_F074),
    TS_CALL(s_script_F088),
    TS_LABEL(s_comeHere_F09C),
};

static const TableScriptWord s_script_F2A0[6] = {
    TS_CMD(0x22, 3, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 3, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_F2B8[6] = {
    TS_CMD(0x22, 3, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 3, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_F2D0[6] = {
    TS_CMD(0x22, 3, 0x0100),
    TS_WAIT(10),
    TS_CMD(0x20, 3, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_F2E8[6] = {
    TS_CMD(0x22, 3, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 3, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_F300[51] = {
    TS_TEXT(1, 0, 160, 60, 8),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(1, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_POSITION(3, 350, 120),
    TS_MOVE(3, 20, 255, 120),
    TS_CENTER(0, 216, 131),
    TS_EXTENTS(0, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_F2D0),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_CALL(s_script_F2A0),
    TS_CLEAR_SLOT(0),
    TS_WAIT(15),
    TS_WAIT(30),
    TS_PANEL(2, 27, 24, 293, 58, 4, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(15),
    TS_CALL(s_script_F2B8),
    TS_WAIT(15),
    TS_CALL(s_script_F2B8),
    TS_WAIT(45),
    TS_MOVE(3, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(3),
    TS_RETURN,
};

static const TableScriptWord s_script_F3CC[46] = {
    TS_WAIT(30),
    TS_TEXT(1, 2, 160, 60, 7),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0102),
    TS_PANEL(3, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_POSITION(3, 350, 120),
    TS_MOVE(3, 20, 255, 120),
    TS_WAIT(30),
    TS_CALL(s_script_F2E8),
    TS_CENTER(0, 179, 131),
    TS_EXTENTS(0, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_LOOP(4),
        TS_CALL(s_script_F2D0),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_WAIT(15),
    TS_PANEL(2, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(2),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_MOVE(3, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(3),
    TS_WAIT(30),
    TS_RETURN,
};

static const TableScriptWord D_8022F484[55] = {
    TS_CALL(s_script_D1F4),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x87, 0, 0),
    TS_WAIT(5),
    TS_CMD(0x85, 0, 0),
    TS_CMD(0x89, 0, 0),
    TS_WAIT(10),
    TS_TEXT(1, 0, 160, 60, 6),
    TS_WAIT(15),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_CMD(0x11, 0, 0x0100),
    TS_CALL(s_script_F3CC),
    TS_CALL(s_script_F300),
    TS_WAIT(30),
    TS_PANEL(3, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 7),
    TS_MARK(0),
    TS_MARK(1),
    TS_MARK(2),
    TS_MARK(3),
    TS_MARK(4),
    TS_MARK(5),
    TS_MARK(6),
    TS_MARK(7),
    TS_MARK(8),
};

static const char s_label_F560[4] = "\210\353";

static const char s_label_F564[4] = "\223\363";

static const char s_label_F568[4] = "\216Q";

static const TableScriptWord s_script_F56C[9] = {
    TS_PANEL(0, 27, 188, 293, 222, 11, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 8),
    TS_RETURN,
};

static const TableScriptWord s_script_F590[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_F5A8[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_F5C0[6] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_F5D8[6] = {
    TS_CMD(0x22, 0, 0x0020),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0020),
    TS_RETURN,
};

static const TableScriptWord s_script_F5F0[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord D_8022F608[294] = {
    TS_CALL(s_script_D1F4),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_TEXT(1, 0, 160, 60, 13),
    TS_WAIT(30),
    TS_PANEL(1, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(1),
    TS_CMD(0x11, 0, 0x0100),
    TS_WAIT(30),
    TS_PANEL(2, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(30),
    TS_TEXT(1, 3, 160, 60, 14),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0103),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_F5D8),
    TS_WAIT(15),
    TS_PANEL(3, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(3),
    TS_WAIT(30),
    TS_LOOP(3),
        TS_CALL(s_script_F5D8),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_WAIT(30),
    TS_LOOP(3),
        TS_CALL(s_script_F5C0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_F590),
    TS_WAIT(15),
    TS_CENTER(1, 134, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_CALL(s_script_F590),
    TS_CLEAR_SLOT(1),
    TS_WAIT(15),
    TS_CENTER(1, 143, 131),
    TS_EXTENTS(1, 10, 17, 18, 17, 18),
    TS_WAIT(45),
    TS_CALL(s_script_F590),
    TS_CLEAR_SLOT(1),
    TS_WAIT(15),
    TS_CALL(s_script_F5D8),
    TS_WAIT(30),
    TS_CALL(s_script_F5C0),
    TS_WAIT(15),
    TS_CALL(s_script_F5F0),
    TS_WAIT(15),
    TS_CALL(s_script_F590),
    TS_WAIT(15),
    TS_PANEL(1, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(1),
    TS_WAIT(30),
    TS_LOOP(4),
        TS_CALL(s_script_F5A8),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_PANEL(2, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(2),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 15),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 16),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_POSITION(0, -30, 120),
    TS_MOVE(0, 20, 65, 120),
    TS_WAIT(60),
    TS_LOOP(2),
        TS_CMD(0x22, 0, 0x0004),
        TS_WAIT(16),
        TS_CMD(0x20, 0, 0),
        TS_ENABLE_INPUT(0x0004),
    TS_END_LOOP,
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CMD(0x22, 0, 0x0008),
        TS_WAIT(16),
        TS_CMD(0x20, 0, 0),
        TS_ENABLE_INPUT(0x0008),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_PANEL(0, 27, 188, 293, 222, 8, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 17),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 9, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_MOVE(0, 15, 65, 75),
    TS_WAIT(30),
    TS_CMD(0x20, 0, 2),
    TS_WAIT(30),
    TS_CMD(0x19, 0, 0x0002),
    TS_CMD(0x20, 0, 0x0402),
    TS_WAIT(5),
    TS_CMD(0x19, 0, 0x0402),
    TS_WAIT(25),
    TS_CMD(0x21, 0, 0x0400),
    TS_CMD(0x1A, 0, 0x0400),
    TS_CMD(0x20, 0, 0x0202),
    TS_WAIT(5),
    TS_CMD(0x19, 0, 0x0202),
    TS_WAIT(40),
    TS_CMD(0x21, 0, 0x0200),
    TS_CMD(0x1A, 0, 0x0200),
    TS_CMD(0x20, 0, 0x0802),
    TS_WAIT(5),
    TS_CMD(0x19, 0, 0x0802),
    TS_WAIT(25),
    TS_CMD(0x21, 0, 0x0800),
    TS_CMD(0x1A, 0, 0x0800),
    TS_CMD(0x20, 0, 0x0102),
    TS_WAIT(5),
    TS_CMD(0x19, 0, 0x0102),
    TS_WAIT(40),
    TS_CMD(0x21, 0, 0x0100),
    TS_CMD(0x1A, 0, 0x0100),
    TS_CMD(0x21, 0, 2),
    TS_CMD(0x1A, 0, 0x0002),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 18),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 10, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CMD(0x22, 0, 0x0001),
        TS_WAIT(16),
        TS_CMD(0x20, 0, 0),
        TS_WAIT(15),
        TS_ENABLE_INPUT(0x0001),
        TS_WAIT(70),
    TS_END_LOOP,
    TS_MOVE(0, 20, -35, 75),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_CMD(0x9B, 0, 0),
    TS_IF_TRUE(s_script_F56C),
    TS_PANEL(0, 27, 188, 293, 222, 12, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 8),
    TS_MARK(0),
    TS_MARK(1),
    TS_MARK(2),
    TS_MARK(3),
    TS_MARK(4),
    TS_MARK(5),
    TS_MARK(6),
    TS_MARK(7),
    TS_MARK(8),
    TS_MARK(9),
    TS_MARK(10),
    TS_MARK(11),
    TS_MARK(13),
    TS_MARK(14),
    TS_MARK(15),
    TS_MARK(16),
    TS_MARK(17),
    TS_LABEL(s_label_F560),
    TS_LABEL(s_label_F564),
    TS_LABEL(s_label_F568),
};

static const TableScriptWord s_script_FAA0[6] = {
    TS_CMD(0x22, 0, 0x8000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x8000),
    TS_RETURN,
};

static const TableScriptWord s_script_FAB8[6] = {
    TS_CMD(0x22, 0, 0x4000),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x4000),
    TS_RETURN,
};

static const TableScriptWord s_script_FAD0[6] = {
    TS_CMD(0x22, 0, 0x0100),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0100),
    TS_RETURN,
};

static const TableScriptWord s_script_FAE8[6] = {
    TS_CMD(0x22, 0, 0x0200),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0200),
    TS_RETURN,
};

static const TableScriptWord s_script_FB00[6] = {
    TS_CMD(0x22, 0, 0x0010),
    TS_WAIT(16),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0010),
    TS_RETURN,
};

static const TableScriptWord s_script_FB18[6] = {
    TS_CMD(0x22, 0, 0x0400),
    TS_WAIT(10),
    TS_CMD(0x20, 0, 0),
    TS_WAIT(15),
    TS_ENABLE_INPUT(0x0400),
    TS_RETURN,
};

static const TableScriptWord s_script_FB30[8] = {
    TS_PANEL(0, 27, 188, 293, 222, 32, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 9),
};

static const TableScriptWord D_8022FB50[608] = {
    TS_CALL(s_script_D1F4),
    TS_MASK_INPUT(0xFF3F),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x8C, 0, 0),
    TS_CMD(0x88, 0, 0),
    TS_TEXT(1, 0, 160, 60, 33),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 0, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 1, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_MASK_INPUT(0xFF3F),
    TS_POSITION(0, -30, 152),
    TS_MOVE(0, 20, 65, 152),
    TS_WAIT(60),
    TS_CALL(s_script_FB00),
    TS_WAIT(15),
    TS_LOOP(3),
        TS_CALL(s_script_FAA0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CALL(s_script_FAB8),
    TS_WAIT(15),
    TS_CMD(0x28, 1, 2),
    TS_MOVE(0, 20, -30, 152),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(60),
    TS_CMD(0x28, 1, 1),
    TS_CENTER(0, 161, 85),
    TS_EXTENTS(0, 16, 14, 16, 14, 16),
    TS_PANEL(0, 27, 188, 293, 222, 2, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 3, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 4, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_FAA0),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 5, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_FB18),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_WAIT(5),
    TS_MOVE(0, 20, 65, 70),
    TS_WAIT(60),
    TS_LOOP(2),
        TS_CALL(s_script_FAA0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_CMD(0x20, 0, 0x0A00),
    TS_WAIT(30),
    TS_CMD(0x91, 0, 1),
    TS_CMD(0x90, 0, 24),
    TS_CMD(0x80, 0, 1),
    TS_CMD(0x21, 0, 0x0A00),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_FAA0),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_MOVE(0, 20, -35, 70),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_CMD(0x28, 1, 2),
    TS_WAIT(150),
    TS_CMD(0x83, 0, 44),
    TS_PANEL(0, 27, 188, 293, 222, 16, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x84, 0, 0),
    TS_CMD(0x92, 1, 0),
    TS_CMD(0x93, 0, 1),
    TS_WAIT(60),
    TS_ENABLE_INPUT(0x8000),
    TS_CMD(0x95, 0, 0),
    TS_CMD(0x28, 1, 1),
    TS_WAIT(90),
    TS_PANEL(0, 27, 188, 293, 222, 17, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 34),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 18, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_WAIT(15),
        TS_CALL(s_script_FAA0),
    TS_END_LOOP,
    TS_WAIT(5),
    TS_MOVE(0, 20, 65, 120),
    TS_WAIT(20),
    TS_CENTER(1, 161, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_LOOP(2),
        TS_CALL(s_script_FAD0),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_PANEL(0, 27, 188, 293, 222, 19, 0x16),
    TS_WAIT_PANEL(0),
    TS_CLEAR_SLOT(1),
    TS_WAIT(30),
    TS_CALL(s_script_FAA0),
    TS_CENTER(1, 152, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 20, 0x16),
    TS_WAIT_PANEL(0),
    TS_CLEAR_SLOT(1),
    TS_PANEL(0, 27, 188, 293, 222, 6, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CALL(s_script_FAA0),
    TS_MOVE(0, 20, 65, 88),
    TS_WAIT(15),
    TS_CENTER(1, 98, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 7, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 116, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 8, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 134, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 9, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 152, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 10, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 170, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 11, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 188, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 12, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 206, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 13, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAD0),
    TS_CENTER(1, 224, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 14, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(10),
    TS_CLEAR_SLOT(1),
    TS_LOOP(3),
        TS_CALL(s_script_FAE8),
    TS_END_LOOP,
    TS_CENTER(1, 170, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_PANEL(0, 27, 188, 293, 222, 15, 0x16),
    TS_WAIT_PANEL(0),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAA0),
    TS_LOOP(2),
        TS_CALL(s_script_FAB8),
    TS_END_LOOP,
    TS_WAIT(5),
    TS_MOVE(0, 20, -30, 88),
    TS_WAIT(30),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_POSITION(0, 350, 120),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(30),
    TS_LOOP(2),
        TS_CALL(s_script_FAA0),
    TS_END_LOOP,
    TS_LOOP(2),
        TS_CALL(s_script_FAD0),
    TS_END_LOOP,
    TS_CALL(s_script_FAA0),
    TS_CENTER(1, 170, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_WAIT(30),
    TS_CALL(s_script_FAD0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 21, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(60),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAA0),
    TS_MOVE(0, 20, 160, 105),
    TS_WAIT(60),
    TS_WAIT(60),
    TS_CALL(s_script_FB18),
    TS_WAIT(15),
    TS_CALL(s_script_FB18),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_WAIT(15),
    TS_CALL(s_script_FAD0),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_WAIT(15),
    TS_CALL(s_script_FAB8),
    TS_WAIT(15),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_FAB8),
    TS_WAIT(15),
    TS_CALL(s_script_FAD0),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_CENTER(1, 206, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_CALL(s_script_FAE8),
    TS_WAIT(15),
    TS_PANEL(0, 27, 188, 293, 222, 22, 0x16),
    TS_WAIT_PANEL(0),
    TS_CLEAR_SLOT(1),
    TS_CALL(s_script_FAA0),
    TS_MOVE(0, 20, 160, 105),
    TS_WAIT(60),
    TS_CALL(s_script_FB18),
    TS_WAIT(15),
    TS_CALL(s_script_FB18),
    TS_WAIT(15),
    TS_CALL(s_script_FAD0),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_WAIT(15),
    TS_CALL(s_script_FAA0),
    TS_WAIT(15),
    TS_CALL(s_script_FAB8),
    TS_WAIT(15),
    TS_MOVE(0, 20, 255, 120),
    TS_WAIT(60),
    TS_CALL(s_script_FAB8),
    TS_PANEL(0, 27, 188, 293, 222, 23, 0x16),
    TS_CMD(0x0E, 0, 0x0100),
    TS_WAIT(60),
    TS_CALL(s_script_FAA0),
    TS_CENTER(1, 170, 131),
    TS_EXTENTS(1, 16, 17, 18, 17, 18),
    TS_LOOP(2),
        TS_CALL(s_script_FAE8),
        TS_WAIT(5),
    TS_END_LOOP,
    TS_CMD(0x0F, 0, 0x0100),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CLEAR_SLOT(1),
    TS_LOOP(2),
        TS_CALL(s_script_FAB8),
        TS_WAIT(15),
    TS_END_LOOP,
    TS_MOVE(0, 20, 350, 120),
    TS_WAIT(20),
    TS_CLEAR_SLOT(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 35),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 24, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 25, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 26, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_PANEL(0, 27, 188, 293, 222, 27, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 36),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 28, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CENTER(1, 191, 85),
    TS_EXTENTS(1, 16, 14, 16, 14, 16),
    TS_WAIT(60),
    TS_CMD(0xA0, 1, 5),
    TS_WAIT(60),
    TS_WAIT(30),
    TS_CMD(0xA0, 0, 5),
    TS_WAIT(30),
    TS_CLEAR_SLOT(1),
    TS_WAIT(30),
    TS_TEXT(1, 0, 160, 60, 37),
    TS_WAIT(60),
    TS_CMD(0x11, 0, 0x0100),
    TS_PANEL(0, 27, 188, 293, 222, 29, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0xA0, 1, 1),
    TS_WAIT(30),
    TS_CMD(0xA0, 1, 2),
    TS_WAIT(15),
    TS_CMD(0xA0, 1, 3),
    TS_WAIT(15),
    TS_CMD(0xA0, 1, 5),
    TS_WAIT(15),
    TS_CMD(0xA0, 1, 7),
    TS_WAIT(60),
    TS_CMD(0xA0, 0, 1),
    TS_CMD(0xA0, 0, 2),
    TS_CMD(0xA0, 0, 3),
    TS_CMD(0xA0, 0, 5),
    TS_CMD(0xA0, 0, 7),
    TS_WAIT(60),
    TS_CMD(0xAB, 0, 0),
    TS_IF_TRUE(s_script_FB30),
    TS_PANEL(0, 27, 188, 293, 222, 30, 0x16),
    TS_WAIT_PANEL(0),
    TS_WAIT(30),
    TS_CMD(0x96, 0, 9),
};
