#include "common/types.h"
#include "game/army_records.h"
#include "game/character_record.h"
/* Keep the typed character records and isolate the unused byte view. */
#define g_player_character_records ovl14_character_record_bytes
#include "game/ovl14_names.h"
#undef g_player_character_records
#include "game/ovl18_map_lookup.h"
#include "game/ovl18_table_panels.h"
#include "game/ovl18_table_script.h"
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
extern u16 *D_801AB850;
extern s32 D_8022CF98[][2];
extern ScriptSettings D_800E9C08;
extern ScriptSettings D_800ABD80;
extern u8 D_802305CD;
extern void *D_8018F58C;
extern volatile s32 D_801F0DF8;
extern float D_801F3A38;
extern const double D_802304D0;
extern u8 D_80197AE7[];
extern void *volatile D_8018F500;
extern u16 D_8022A830;
extern u16 D_8022A822;
extern u8 D_801976E8;
extern u8 D_80213780;
extern u8 D_80213783;

/* The first entry of D_8022CF98 begins one word before this row. */
static s32 tableTailCF9C[] = {
    -1,
    0x8022D6B4, 7,
    0x8022DC10, 2,
    0x8022E234, 3,
    0x8022E370, 4,
    0x8022EE8C, 5,
    0x8022F0EC, 6,
    0x8022F484, 1,
    0x8022F608, 8,
    0x8022FB50, 9,
};
static s32 D_8022CFE8[] = { 2, 4 };
static float D_8022CFF0[] = { 0.25f, 0.5f, 0.75f, 0.0f };
static s32 D_8022D000[] = { 45, 9, 30, 20 };

extern u8 D_80197AFC;
extern u8 D_80196AEC;
extern u8 *D_801971E8;
extern u8 D_8022CD08[];
extern s32 D_8022A82C;
extern u16 D_8022D120;
extern TablePanel D_8022D124[];
extern u8 D_8022A821;
extern u8 D_8022CF58[];
extern SoundChannel D_800EB1F0;
extern u8 D_800E9C16;
extern u8 D_801F365D;
extern s32 D_80214F64;
extern u8 D_802305CC;
extern u16 D_802305C0;
extern StageSiteRecord D_801951CC[];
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
            func_001BAAF0(0, D_8022CF98[D_80197AE6][0], 0);
            func_001BA3EC(D_8022CF98[D_80197AE6][1]);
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
    memset_00023780(D_802305A8, sizeof(D_802305A8));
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
        D_8018F500 = map_unit_get_squad_leader_or_first_member(unit);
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
        script->operand.words[0] = D_801976E8;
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
    script = func_001BAAF0(0, D_8022CF98[D_80197AE6][0], 0);
    if (D_80196AEC & 2) {
        script->pc = D_801971E8;
    }
    func_001BA3EC(D_8022CF98[D_80197AE6][1]);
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
        *(void **)(panel->padD4 + 12) = D_8022CD08;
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
        if ((s16)--D_8022D120 < 0) {
            D_8022D120 = 10;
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
        *(void **)(panel->padD4 + 12) = D_8022CF58;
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

    D_801951CC[index].flags &= ~6;
    if (script->cursor.fetched[1]) {
        D_801951CC[index].flags |= 4;
    } else {
        D_801951CC[index].flags |= 2;
    }
    script->cursor.fetched += 4;
    return 0;
}

static s32 func_001C5170(TableScript *script)
{
    u16 flags = D_801951CC[(u16)COMMAND_OPERAND(script)].flags;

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
    memset_00023780(D_802305A8, sizeof(D_802305A8));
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
