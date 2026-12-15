/*
 * Panel input, text expansion, drawing and transitions
 *
 * g_panel_list points to a PanelList head. Its first Panel is at link04,
 * its tick at +0xD0 and its last input result at +0xD4. An inhibit byte
 * at +0xD2 stops the input state machine, drawing and motion. List order
 * matters because drawing starts at the head and input starts at the tail.
 *
 * PanelContent +0x5F0 controls paging and selection. Panel +0x28 controls
 * motion and callback changes. To edit a choice, check the text key and
 * row markers in panel_init_text_content, then the signed selection and
 * cancel values in func_00055454. To change reveal speed, keep the tick
 * divisor nonzero and check the partial row buffer in panel_copy_text_row_pairs.
 *
 * Movement uses four independent edges. Adjust the move and fade counters
 * together in func_0005a0f4, including the tests that start a move partway
 * through a fade.
 */

#include "common/bcopy.h"
#include "game/panel_prompts.h"
#include "game/panel_display_values.h"
#include "common/types.h"
#include "game/army_org.h"
#include "game/army_org_list_cursor.h"
#include "game/boot_display_frame_buffers.h"
#include "game/character_record.h"
#include "game/class_field_lookups.h"
#include "game/combat_draw_commands.h"
#include "game/cutscene_panels.h"
#include "game/indexed_record_lookup.h"
#include "game/sound_channel_services.h"

/* === Panel views and text sources === */

typedef struct TextRecordSelection {
    u8 pool;
    u8 index;
} TextRecordSelection;

typedef struct TextBanks { s32 key[21]; } TextBanks;

/* The shared sheet pointers occupy list offsets 0xC8 and 0xCC. */
typedef struct { u8 pad[0xC8]; u8 *image, *palette; } PanelSheet;

typedef struct {
    s32 left, top, right, bottom;
} ClipRect;

/*
 * Overlay the callback and motion fields of Panel. The float edges start
 * at +0x5C, their increments at +0x6C and the clip rectangle at +0x7C.
 */
typedef struct {
    u8 pad00[8];
    PanelCallback draw, pending, alternate;
    u8 pad14[6];
    s16 second_alpha, alpha_step;
    u16 move_time, fade_time;
    u8 pad22[0x5C - 0x22];
    float left, top, right, bottom;
    float dx0, dy0, dx1, dy1;
    ClipRect clip;
} PanelMotion;

extern u8 D_801936E0;
extern u8 D_80196AEC;
extern SoundChannel D_800EB1F0;
extern u16 D_800C4B28;
extern TextRecordSelection D_801939D3;
extern u8 D_801939D4;
extern u8 D_801939D5;
extern u8 D_801939D6;
extern u8 D_801939D8;

/* Substitutions 01 to 03 save a row selector here for substitution 10. */
u8 D_801939E8;

extern s32 D_8019391C[];
extern s32 D_801939E4;
extern u16 D_801939DE;
extern u8 D_80193A90[];

/*
 * Packed keys address banks 0 to 15. Slots 16 through 19 are zero.
 * The kind 1 path can select bank 20 explicitly.
 */
static TextBanks D_80190E4C = {{
    0x01DE0090, 0x01DE267E, 0x01DE5EDC, 0x01DE31CA,
    0x01DE39DA, 0x01DE45D4, 0x01DE7414, 0x01DE80EC,
    0x01DE7EB0, 0x01DE8054, 0x01DE845A, 0x01DE88CA,
    0x01DE91B2, 0x01DE93E6, 0x01DE98AA, 0x01DE67C2,
    0, 0, 0, 0,
    0x01DE97DC,
}};

extern const char D_80193A78[];
extern s32 D_801939DC[];
extern u8 g_high_res_mode;
extern u16 D_800E79E0;

void func_001BA464(void);
void func_00052284(Panel *panel);
void func_00055014(Panel *panel);
void *resource_load_decompressed(u32 key);
void *resource_free(void *pointer);
u8 class_get_front_row_attack_id(int primary_class_id, int secondary_class_id);
u8 class_get_leadership(int primary_class_id, int secondary_class_id);
int class_get_row_attack_id(int primary_class_id, int secondary_class_id, int mode);
u8 attack_get_effective_element(int action, int item0, int item1, int item2, u16 item3);
u8 attack_resolve_effective_category(u8 *action, int primary_class_id, int secondary_class_id,
                      int action_id, u8 element, u16 item0, u16 item1, u16 item2, u16 item3);
u8 item_get_category(s32 item);
s8 *equipment_get_name(s32 item);
u8 equipment_get_category(s32 item);
u8 *strcpy_0002c950(u8 *destination, const u8 *source);
s32 strlen(const s8 *text);
void *resource_alloc(u32 bytes);
int sprintf(char *destination, const char *format, ...);
void func_0004ef18(void);
void func_00051a50(void *, u16, u16, s32, s32, s32, s32);

static s32 func_00055454(Panel *panel);
static void func_000564d0(u8 *destination, s32 bank, s32 entry, s32 option);
static void func_00058478(u16 selector, s32 left, s32 top, s32 right, s32 bottom);

#define SHEET ((PanelSheet *)g_panel_list)
#define SYNC() COMBAT_DRAW_PAIR(0xE7000000, 0)

/* === Input target selection === */

/* Follow next links to the last panel, returning null for an absent or empty list. */
static inline Panel *panel_list_tail(void) {
    Panel *n;
    if (g_panel_list == 0) {
        return 0;
    }
    n = g_panel_list->link04;
    if (n != 0 && n->link04 != 0) {
        do {
            n = n->link04;
        } while (n->link04 != 0);
    }
    return n;
}

/*
 * Walk back from the tail past panels with flag 0x10. A single first
 * panel can qualify when examined as the tail.
 */
static inline Panel *func_00055308(void) {
    Panel *n;
    if (g_panel_list == 0) {
        return 0;
    }
    if (g_panel_list->link04 == 0) {
        return 0;
    }
    n = panel_list_tail();
    while (n != 0) {
        if (!(n->flags & 0x10)) {
            return n;
        }
        n = n->link00;
        /*
         * Reaching the first panel by stepping back ends the search
         * without testing that panel again.
         */
        if (n == g_panel_list->link04) {
            n = 0;
        }
    }
    return n;
}

/*
 * Run the optional func_001BA464 call before checking list availability
 * or inhibition. Return the selected panel's input result.
 */
int panel_list_update_input(void) {
    if (D_801936E0 && (D_80196AEC & 0x80)) {
        func_001BA464();
    }
    return func_00055454(func_00055308());
}

/*
 * Return the last matching panel or null. For kinds 4 and 0x100 the high
 * byte takes precedence over the low byte whenever it is nonzero.
 */
static __inline__ Panel *last_panel_of_kind(u16 kind)
{
    Panel *panel;
    Panel *found;

    panel = g_panel_list->link04;
    found = 0;
    if (panel) {
        do {
            s32 tag = panel->field16;
            if (!(tag & 0xff00) && (tag & 0xff) == kind) {
                found = panel;
            } else if ((panel->field16 & 0xff00) == kind) {
                found = panel;
            }
            panel = panel->link04;
        } while (panel);
    }
    return found;
}

/* === Paging, scrollback and choices === */

/*
 * Step the input state on the text owner. Return -1 for no result, -2
 * for a plain dismissal, or the signed choice byte on confirm or cancel.
 * The normal exit also writes PanelList.fieldD4. Early returns leave
 * the previous stored result intact.
 *
 * D_800E8100 gives new presses and D_800E79B0 gives held buttons.
 * D_800C4B28 supplies the scrollback press. D_800E8700 includes
 * directional repeats for scrolling and cursor movement.
 */
static s32 func_00055454(Panel *panel)
{
    PanelContent *content;
    Panel *selection;
    s32 linked;
    s32 result = -1;
    /* The retail stack frame reserves sixteen bytes below the saved registers. */
    u32 frame_slots[4];

    if (!panel || !g_panel_list || !g_panel_list->link04) {
        return result;
    }
    if (g_panel_list->fieldD2) {
        return -1;
    }
    /*
     * Mask 0x04 in the kind selects linked input. The last 0x100 panel
     * owns the page state and the last kind 4 panel holds the choice.
     * Keep both present since only the owner gets a null check below.
     */
    if (panel->field16 & 4) {
        panel = last_panel_of_kind(0x100);
        selection = last_panel_of_kind(4);
        linked = 1;
    } else {
        selection = panel;
        linked = 0;
    }
    if (!panel) {
        return result;
    }
    content = panel->content;
    if (!content) {
        return result;
    }

    switch (content->field5F0) {
    /* State 0 reveals the current page and handles advancing or closing. */
    case 0:
        /*
         * Panel flag 0x04 enables partial rows. Count one byte pair
         * on each divisible tick and move to the next row at the threshold.
         */
        if ((panel->flags & 4) && content->field5FC < content->field5F4) {
            if (g_panel_list->fieldD0 % content->field5FE == 0) {
                content->field5FD++;
            }
            if (content->field5FD >= content->field5F3) {
                content->field5FD = 0;
                content->field5FC++;
            }
        }
        /* Scrollback takes priority over advancing, even on the last page. */
        if (content->field5F1 && (D_800C4B28 & 0x10)) {
            content->field5F0 = 1;
        } else if (content->field5F1 + content->field5F4 < content->field5F5) {
            /*
             * At least one row remains beyond this page. Only a new
             * 0x8000 press advances by the full visible row count.
             */
            if (D_800E8100 & 0x8000) {
                func_0003fb94(&D_800EB1F0, 3);
                content->field5F1 += content->field5F4;
                /* Reset the reveal row but retain the partial pair count. */
                content->field5FC = 0;
            }
        } else if (content->field5F7) {
            /* The choice marker opens a separate box on the next input step. */
            content->field5F0 = 5;
        } else if (D_800E8100 & 0xc000) {
            u8 busy = 0;
            /*
             * Either press in 0xC000 can dismiss the last page.
             * Check for motion on tags 0x100, 0x200 and 0x1000.
             * The high byte mask makes the literal case 4 unreachable.
             */
            switch (panel->field16 & 0xff00) {
            case 4: case 0x100: case 0x200: case 0x1000:
                if (*(u16 *)&panel->field28) busy++;
                break;
            }
            if (!busy) {
                func_0003fb94(&D_800EB1F0, 25);
                content->field5F0 = 3;
                result = -2;
            }
        }
        /* Remember the furthest page start as the scrollback limit. */
        if (content->field5F2 < content->field5F1) {
            content->field5F2 = content->field5F1;
        }
        break;
    /*
     * State 1 scrolls one row while 0x10 is held. Clamp to the visited
     * range and give 0x800 priority when both directions are present.
     */
    case 1:
        if (D_800E79B0 & 0x10) {
            u8 previous = content->field5F1;
            if (D_800E8700 & 0x800) {
                content->field5F1 = previous - 1 > 0 ? previous - 1 : 0;
            } else if (D_800E8700 & 0x400) {
                content->field5F1 = previous + 1 <= content->field5F2 ? previous + 1 : previous;
            }
            if (previous != content->field5F1) {
                func_0003fb94(&D_800EB1F0, 2);
            }
        } else {
            content->field5F0 = 2;
        }
        break;
    /*
     * State 2 returns one row per odd list tick. A fresh 0x10 press
     * interrupts the return and gives control back to the reader.
     */
    case 2:
        if (D_800C4B28 & 0x10) {
            content->field5F0 = 1;
        } else if (content->field5F1 < content->field5F2) {
            if (g_panel_list->fieldD0 & 1) {
                func_0003fb94(&D_800EB1F0, 2);
                content->field5F1++;
            }
        } else {
            content->field5F0 = 0;
        }
        break;
    /*
     * State 3 starts closing motion and advances to 4. State 4 has
     * no input case, so the motion pass can finish the close.
     */
    case 3:
        func_00052284(panel);
        content->field5F0++;
        break;
    /*
     * State 5 creates a two choice box with the owner's index and
     * cancel value 1. A kind 2 text key starts directly in state 6.
     */
    case 5:
        func_00055014(panel);
        content->field5F0++;
        break;
    /*
     * State 6 waits for the text owner's transition, then checks
     * confirm, cancel, scrollback and directions in that order.
     */
    case 6:
        if (*(u16 *)&panel->field28) break;
        if (D_800E8100 & 0x8000) {
            /*
             * Sound 1 requires a linked, nonzero selection. All other
             * confirmed choices use sound 6.
             */
            if (linked && *(s8 *)&selection->field22) {
                func_0003fb94(&D_800EB1F0, 1);
            } else {
                func_0003fb94(&D_800EB1F0, 6);
            }
            func_00052284(selection);
            result = *(s8 *)&selection->field22;
            content->field5F0 = 3;
        } else if (D_800E8100 & 0x4000) {
            /*
             * Cancel value -1 disables cancellation. This press still
             * takes precedence over scrollback and movement.
             */
            if (selection->field24 != -1) {
                func_0003fb94(&D_800EB1F0, 1);
                result = (s8)(selection->field22 = selection->field24);
                func_00052284(selection);
                content->field5F0 = 3;
            }
        } else if (content->field5F1 && (D_800C4B28 & 0x10)) {
            /*
             * Save the index on the owner before closing the choice box.
             * The next linked box copies it back when the reader returns.
             */
            panel->field22 = selection->field22;
            func_00052284(selection);
            content->field5F0 = 1;
        } else {
            s32 previous;
            u16 buttons = D_800E8700;
            s8 value;

            /* Valid selections stop at either end. Neither direction wraps. */
            if (buttons & 0x800) {
                s32 index = *(s8 *)&selection->field22;
                previous = (s8)index;
                value = index ? previous - 1 : 0;
                selection->field22 = value;
                previous = (u8)previous;
            } else if (buttons & 0x400) {
                s32 index = *(s8 *)&selection->field22;
                /*
                 * Reuse linked for the signed choice count. Add one only
                 * if the proposed next index is still below that count.
                 */
                linked = (s8)selection->field25;
                previous = (s8)index;
                index = *(s8 *)&selection->field22 + 1;
                value = (index < linked) + previous;
                previous = (u8)previous;
                selection->field22 = value;
            } else {
                break;
            }
            if (previous != (s8)value) {
                func_0003fb94(&D_800EB1F0, 2);
            }
        }
        break;
    }
    return g_panel_list->fieldD4 = result;
}

/* === Text bank records === */

/*
 * Decompress the resource at text_table_offset and copy entry into
 * destination, counting from zero by CRLF boundaries. Return the address
 * of the output CRLF so another fragment can overwrite it.
 */
static u8 *func_000559f8(u8 *destination, s32 text_table_offset, s32 entry)
{
    u8 *table = resource_load_decompressed(text_table_offset);
    s32 remaining;
    u8 *output = destination;
    u8 *cursor = table;

    remaining = entry;
    /* Skip complete lines. A zero byte does not terminate a record. */
    while (remaining != 0) {
        s32 lead = cursor[0];
        u8 next = cursor[1];
        u32 first = (u16)lead;
        /*
         * Single bytes span 0x00 to 0x80, 0xA0 to 0xDF and 0xFD to 0xFF.
         * Other leads consume the following byte as part of the same unit.
         */
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '\r') & (next == '\n')) {
                remaining--;
                cursor += 2;
            } else {
                cursor++;
            }
        } else {
            cursor += 2;
        }
    }
    for (;;) {
        u8 byte = cursor[0];
        u8 next = cursor[1];
        s32 lead = byte & 0xff;
        u32 first = (u16)lead;
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '\r') & (next == '\n')) {
                break;
            }
            cursor++;
            *output++ = byte;
        } else {
            cursor++;
            *output++ = byte;
            *output++ = *cursor++;
        }
    }
    output[0] = '\r';
    output[1] = '\n';
    resource_free(table);
    return output;
}

/* === Embedded text controls === */

/* Expand embedded substitutions in a text line, returning the substitution count. */

s32 panel_expand_text_substitutions(u8 *source, u8 *destination, const u8 *supplied_text)
{
    CharacterRecord *record;
    u8 *input;
    u8 *output;
    s32 substitutions = 0;
    /* Read the index and then the adjacent pool byte from one base. */
    u8 *selection = (u8 *)&D_801939D3 + 1;
    u32 selected_index = *selection--;
    u8 pool = *selection;

    /*
     * Keep indices below 100 and map all others to record zero.
     * Pool zero selects player records, any other pool selects scenario.
     */
    selected_index &= -(selected_index < 100);
    if (pool == 0) {
        record = &g_player_character_records[selected_index].record;
    } else {
        record = &g_scenario_character_records[(u8)selected_index];
    }

    /*
     * Read source through CRLF and finish destination with CRLF. Only
     * 0x8196 tokens count toward a further expansion pass. Code 18 needs
     * a valid supplied_text pointer.
     */
    input = source;
    output = destination;

    for (;;) {
        u8 byte = input[0];
        u8 second = input[1];
        s32 lead = byte & 0xFF;
        u32 first = lead & 0xFFFF;
        s32 control;
        const u8 *text;
        u16 equipment[4];
        u8 action;
        s32 action_id;

        if ((first == '\r') & (second == '\n')) {
            break;
        }
        if (first <= 0x80 || (((u32)(lead - 0xA0) < 0x40) | (first >= 0xFD))) {
            *output = byte;
            ++input;
            ++output;
            continue;
        }
        control = second | (lead << 8);
        /*
         * 0x8194 consumes two argument bytes. Only the first indexes
         * D_8019391C. Numeric output does not request a further pass.
         */
        if (control == 0x8194) {
            s32 started = 0;
            s32 value;
            s32 divisor;
            input += 2;
            value = D_8019391C[*input];
            input += 2;
            divisor = 10000;
            if (value < 0) {
                *output++ = '-';
                /* The most negative s32 remains negative when cast back. */
                value = (s32)(0u - (u32)value);
            }
            if (value > 99999) {
                value = 99999;
            }
            /* Start at ten thousands and always emit the units digit. */
            do {
                if (!started) {
                    if (divisor == 1 || value / divisor > 0) {
                        started = 1;
                    }
                }
                if (started) {
                    s32 digit = value / divisor;
                    digit %= 10;
                    *output = digit + '0';
                    ++output;
                    value -= digit * divisor;
                }
                divisor /= 10;
            } while (divisor > 0);
        } else if (control == 0x8196) {
            s32 code;
            /*
             * Count even an unknown code or one that emits no text.
             * The next two ASCII bytes form the code, high byte first.
             */
            ++substitutions;
            input += 2;
            code = input[1] | (input[0] << 8);
            input += 2;
            switch (code) {
            /*
             * 01 to 03 save selectors 0 to 2. Bank 15 uses the action
             * byte written through the pointer after class, element
             * and all four equipment slots have been considered.
             */
            case 0x3031: {
                D_801939E8 = 0;
                action_id = class_get_front_row_attack_id(record->primary_class_id, record->secondary_class_id);
                attack_resolve_effective_category(&action, record->primary_class_id, record->secondary_class_id, (u8)action_id,
                            record->element, record->equipment_slot_0, record->equipment_slot_1,
                            record->equipment_slot_2, record->equipment_slot_3);
                output = func_000559f8(output, 0x01DE67C2, action);
                break;
            }
            case 0x3032: {
                D_801939E8 = 1;
                action_id = class_get_row_attack_id(record->primary_class_id, record->secondary_class_id, 1);
                attack_resolve_effective_category(&action, record->primary_class_id, record->secondary_class_id, (u8)action_id,
                            record->element, record->equipment_slot_0, record->equipment_slot_1,
                            record->equipment_slot_2, record->equipment_slot_3);
                output = func_000559f8(output, 0x01DE67C2, action);
                break;
            }
            case 0x3033: {
                D_801939E8 = 2;
                action_id = class_get_row_attack_id(record->primary_class_id, record->secondary_class_id, 2);
                attack_resolve_effective_category(&action, record->primary_class_id, record->secondary_class_id, (u8)action_id,
                            record->element, record->equipment_slot_0, record->equipment_slot_1,
                            record->equipment_slot_2, record->equipment_slot_3);
                output = func_000559f8(output, 0x01DE67C2, action);
                break;
            }
            /* 04 emits nothing. 05 indexes bank 2 from the element. */
            case 0x3034:
                break;
            case 0x3035:
                output = func_000559f8(output, 0x01DE5EDC, record->element + 19);
                break;
            /* 06 tests player record 1 regardless of the selected pool. */
            case 0x3036:
                if (class_get_leadership(g_player_character_records[1].record.primary_class_id,
                               g_player_character_records[1].record.secondary_class_id) == 2) {
                    output = func_000559f8(output, 0x01DE5EDC, 86);
                    break;
                }
                break;
            /*
             * 07 to 09 index bank 2 from army organization rows.
             * The shifted base makes squads[0] refer to squad D_801939D5
             * and legions[0] to legion D_801939D6 in their respective paths.
             */
            case 0x3037: {
                u8 *menu = g_army_org_workspace;
                ArmyOrgWorkspace *menu_row = (ArmyOrgWorkspace *)(menu + D_801939D5 * (s32)sizeof(ArmyOrgSquad));
                output = func_000559f8(output, 0x01DE5EDC, menu_row->squads[0].field_1D - 1);
                break;
            }
            case 0x3038: {
                u8 *menu = g_army_org_workspace;
                ArmyOrgWorkspace *menu_row = (ArmyOrgWorkspace *)(menu + D_801939D6 * (s32)sizeof(ArmyOrgLegion));
                output = func_000559f8(output, 0x01DE5EDC, menu_row->legions[0].field_07 + 6);
                break;
            }
            case 0x3039: {
                u8 *menu = g_army_org_workspace;
                ArmyOrgWorkspace *menu_row = (ArmyOrgWorkspace *)(menu + D_801939D6 * (s32)sizeof(ArmyOrgLegion));
                output = func_000559f8(output, 0x01DE5EDC, menu_row->legions[0].field_0A - 1);
                break;
            }
            /*
             * 10 reuses the last row selector. Put the intended 01, 02
             * or 03 before it to choose that row explicitly.
             */
            case 0x3130: {
                s32 slot;
                u16 *item;
                const EquipmentSelector *fallback;

                action_id = class_get_row_attack_id(record->primary_class_id, record->secondary_class_id, D_801939E8);
                /*
                 * Fill empty slots in a local copy with class defaults.
                 * The character's equipped items remain unchanged.
                 */
                equipment[0] = record->equipment_slot_0;
                equipment[1] = record->equipment_slot_1;
                equipment[2] = record->equipment_slot_2;
                equipment[3] = record->equipment_slot_3;
                slot = 0;
                item = equipment;
                fallback = g_class_default_equipment_getters;

                /* The explicit back edge preserves the compiler's saved-register allocation. */
next_equipment_slot:
                if (*item == 0) {
                    *item = (*fallback)(record->primary_class_id, record->secondary_class_id);
                }
                ++item;
                ++slot;
                ++fallback;
                if (slot < 4) {
                    goto next_equipment_slot;
                }
                attack_resolve_effective_category(&action, record->primary_class_id, record->secondary_class_id, (u8)action_id,
                           record->element, equipment[0], equipment[1], equipment[2], equipment[3]);
                /*
                 * Apply the second lookup to the resolved action and
                 * the same four slots. Its bank 2 range starts at 24.
                 */
                output = func_000559f8(output, 0x01DE5EDC,
                                     attack_get_effective_element(action, equipment[0], equipment[1], equipment[2], equipment[3]) + 24);
                break;
            }
            /* 11 to 14 select entries 0 to 3 of bank 6. */
            case 0x3131:
                output = func_000559f8(output, 0x01DE7414, 0);
                break;
            case 0x3132:
                output = func_000559f8(output, 0x01DE7414, 1);
                break;
            case 0x3133:
                output = func_000559f8(output, 0x01DE7414, 2);
                break;
            case 0x3134:
                output = func_000559f8(output, 0x01DE7414, 3);
                break;
            /*
             * 15 uses the raw player index, bypassing the pool and
             * index check at the start of this pass.
             */
            case 0x3135:
                text = g_player_character_records[D_801939D4].record.name;
                strcpy_0002c950(output, text);
                output += strlen((const s8 *)text);
                break;
            /* 16 selects a bank 2 entry using workspace byte +0x9D. */
            case 0x3136:
                output = func_000559f8(output, 0x01DE5EDC, g_army_org_workspace[0x9D] + 83);
                break;
            /* 17 uses player record 1. 18 copies the caller's string. */
            case 0x3137:
                text = g_player_character_records[1].record.name;
                goto append_text;
            case 0x3138:
                strcpy_0002c950(output, supplied_text);
                output += strlen((const s8 *)supplied_text);
                break;
            case 0x3139: {
                /* 19 reads a class ID from workspace halfword +0x5E8. */
                u16 class_id = *(u16 *)(g_army_org_workspace + 0x5E8);
                text = g_class_records[class_id].name_ptr;
                goto append_text;
            }
            /* 20 copies the string at D_80193A90. */
            case 0x3230:
                text = D_80193A90;
                goto append_text;
            /*
             * 21 and 24 append strings selected by D_801939DE. Codes
             * 22 and 25 use that same halfword to form bank 4 indices.
             */
            case 0x3231:
                text = (const u8 *)item_get_name(D_801939DE);
                goto append_text;
            case 0x3232:
                output = func_000559f8(output, 0x01DE39DA, item_get_category(D_801939DE) + 103);
                break;
            /* 23 and 26 use the same word index in banks 3 and 0. */
            case 0x3233:
                output = func_000559f8(output, 0x01DE31CA, D_801939DC[0]);
                break;
            case 0x3234:
                text = (const u8 *)equipment_get_name(D_801939DE);
append_text:
                strcpy_0002c950(output, text);
                output += strlen((const s8 *)text);
                break;
            case 0x3235:
                output = func_000559f8(output, 0x01DE39DA, equipment_get_category(D_801939DE) + 76);
                break;
            case 0x3236:
                output = func_000559f8(output, 0x01DE0090, D_801939DC[0]);
                break;
            /* 27 uses D_801939E4 directly as the bank 4 index. */
            case 0x3237:
                output = func_000559f8(output, 0x01DE39DA, D_801939E4);
                break;
            /* 28 consumes two extra bytes even when D_801939D8 is zero. */
            case 0x3238: {
                s32 high = input[0];
                s32 low = input[1];
                s32 digits = low + (high << 8);
                input += 2;
                if (D_801939D8 != 0) {
                    /*
                     * Only the high byte loses '0'. With ASCII digits
                     * the low byte adds 48, giving bank 5 entry 200
                     * plus the two digit number.
                     */
                    output = func_000559f8(output, 0x01DE45D4,
                                         ((((u32)(digits & 0xFF00) >> 8) - '0') * 10 + 152) + (digits & 0xFF));
                    break;
                }
                break;
            }
            /* 29 adds 15 to the first parameter for a bank 2 lookup. */
            case 0x3239:
                output = func_000559f8(output, 0x01DE5EDC, D_801939DC[0] + 15);
                break;
            }
        } else {
            ++input;
            /* Copy other two byte sequences intact, including row markers. */
            *output++ = byte;
            *output++ = *input++;
        }
        continue;
    }

    output[0] = '\r';
    output[1] = '\n';
    return substitutions;
}

/* === Expansion, wrapping and row layout === */

/*
 * Load zero based item from bank mode into buffer. This entry passes
 * no string for substitution 18.
 */
void panel_load_text_bank_entry(u8 *buffer, s32 mode, s32 item)
{
    func_000564d0(buffer, mode, item, 0);
}

/*
 * Expand one bank entry, then wrap it into a zero terminated destination.
 * The option word supplies the string pointer for token 18. Keep each
 * pass within 0x500 bytes and avoid cyclic references. Neither the number
 * of passes nor the number of bytes emitted is checked here.
 */
static void func_000564d0(u8 *destination, s32 bank, s32 entry, s32 option)
{
    TextBanks banks = D_80190E4C;
    u8 *original = resource_alloc(0x500);
    u8 *scratch = resource_alloc(0x500);
    u8 *cursor;
    s32 replacements;
    s32 column;
    u8 *output;
    u8 *expanded;

    expanded = scratch;
    func_000559f8(original, banks.key[bank], entry);
    cursor = original;
    /* An inserted bank entry can itself contain substitutions. */
    do {
        replacements = panel_expand_text_substitutions(cursor, expanded, (u8 *)option);
        /* This project's bcopy takes the source first. Copy scratch back. */
        bcopy(expanded, cursor, 0x500);
    } while (replacements);
    resource_free(scratch);
    output = destination;
    column = 0;
    for (;;) {
        u8 byte = cursor[0];
        u8 next = cursor[1];
        s32 lead = byte & 0xff;
        u32 first = (u16)lead;
        s32 pair;
        if ((first == '\r') & (next == '\n')) {
            break;
        }
        /* Each single byte or multibyte unit counts as one column. */
        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '@') & (next == 'n')) {
                /*
                 * Reset on '@'. The following 'n' is counted on the next pass
                 * through the loop, unlike the single unit 0x8197 below.
                 */
                column = -1;
            }
            *output++ = *cursor++;
        } else {
            if ((first == 0x81) & (next == 0x97)) {
                column = -1;
            }
            *output++ = *cursor++;
            *output++ = *cursor++;
        }
        lead = cursor[0];
        column++;
        next = cursor[1];
        /*
         * At 128 columns, insert a row break unless CRLF or a binary
         * row break already follows. The ASCII marker is not tested here.
         */
        if (column >= 128) {
            pair = next | (lead << 8);
            if ((pair != 0x0d0a) & (pair != 0x8197)) {
                *output++ = 0x81;
                *output++ = 0x97;
                column = 0;
            }
        }
    }
    *output = 0;
    resource_free(original);
}

/*
 * Allocate content and split the text for panel into at most 48 rows.
 * The key packs kind in the high halfword, bank in bits 12 to 15 and
 * entry in bits 0 to 11. For example, 0x52057 selects kind 5, bank 2
 * and entry 0x57. Some kinds override the encoded bank.
 */
void panel_init_text_content(Panel *panel, u32 key)
{
    u8 buffer[0x500];
    u32 bank = (key >> 12) & 15;
    u32 kind, entry;
    PanelContent *content;
    u8 *cursor;
    s32 rows;
    s32 consumed;

    kind = key >> 16;
    entry = key & 0xfff;
    panel->content = resource_alloc(sizeof(PanelContent));
    bzero(buffer, sizeof(buffer));
    content = panel->content;
    content->key = key;
    content->field5F0 = 0;
    /*
     * Default to a threshold of 128 pairs, three visible rows (two
     * for bank 11), row spacing 15 and one pair every two ticks.
     * A caller using partial rows must also check its copy capacity.
     */
    content->field5F3 = 128;
    content->field5F4 = bank != 11 ? 3 : 2;
    content->field5F6 = 15;
    content->field5FE = 2;
    /* Clear the signed horizontal and vertical text offsets. */
    *(s16 *)(content->pad5F8) = 0;
    *(s16 *)(content->pad5F8 + 2) = 0;
    /*
     * Save three parameter words at +0xD4. The fourth word at +0xE0
     * is a separate string pointer used by kinds 3, 4 and 5.
     */
    for (rows = 0; rows < 3; rows++) {
        ((s32 *)panel->padD4)[rows] = D_801939DC[rows];
    }
    switch (kind << 16) {
    case 0x30000:
    case 0x40000:
    case 0x50000:
        func_000564d0(buffer, bank, entry, *(s32 *)(panel->padD4 + 12));
        break;
    /*
     * Kind 1 leaves entry 0 blank and formats 1 and 2 locally.
     * Entries 3 to 99 use bank 20. Entry 100 starts bank 7 at zero.
     */
    case 0x10000:
        switch (entry) {
        case 0:
            break;
        case 1:
            sprintf((char *)buffer, D_8018FDC4, D_80193A78);
            break;
        case 2:
            sprintf((char *)buffer, D_8018FDE4);
            break;
        default:
            if (entry >= 100) {
                func_000564d0(buffer, 7, entry - 100, 0);
            } else {
                func_000564d0(buffer, 20, entry, 0);
            }
            break;
        }
        break;
    /*
     * Kind 2 uses bank 9 and goes straight to selection. Its row
     * spacing is 16 and all parsed choices are visible together.
     */
    case 0x20000:
        func_000564d0(buffer, 9, entry, 0);
        content->field5F0 = 6;
        content->field5F6 = 16;
        break;
    }

    /* Copy the full padded buffer into the first field of PanelContent. */
    bcopy(buffer, content, sizeof(buffer));
    cursor = content->text;
    rows = 1;
    consumed = 0;
    content->rows[0] = cursor;
    content->field5F7 = 0;
    panel->field25 = 1;

    /*
     * Scan through zero padding. Both row break encodings terminate
     * the current row and start another. Stop after installing row 48.
     */
    while (consumed < 0x500) {
        s32 second = cursor[1];
        s32 lead = cursor[0];
        u32 first = (u16)lead;

        if (first <= 0x80 || (((u32)(lead - 0xa0) < 0x40) | (first >= 0xfd))) {
            if ((first == '@') & ((u16)second == 'n')) {
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                panel->field25++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = 0x500;
                }
            } else if ((first == '@') & ((u16)second == 0x5c)) {
                /*
                 * The pair 0x405C ends the string and marks a choice.
                 * It resets selection without adding another row pointer.
                 */
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
            } else {
                cursor++;
                consumed++;
            }
        } else {
            switch (second | (lead << 8)) {
            /* Binary equivalent of the two ASCII bytes in @n. */
            case 0x8197:
                *cursor = 0;
                cursor += 2;
                content->rows[rows] = cursor;
                rows++;
                panel->field25++;
                consumed += 2;
                if (rows >= 48) {
                    consumed = 0x500;
                }
                break;
            /* Binary choice marker, handled like 0x405C. */
            case 0x818f:
                *cursor = 0;
                cursor += 2;
                consumed += 2;
                content->field5F7 = 1;
                panel->field22 = 0;
                break;
            default:
                cursor += 2;
                consumed += 2;
                break;
            }
        }
    }
    if ((kind << 16) == 0x20000) {
        content->field5F4 = panel->field25;
    }
    content->field5F5 = rows;
    /* Start on the first page with no partial row and no scrollback. */
    content->field5F1 = 0;
    content->field5FC = 0;
    content->field5FD = 0;
    content->field5F2 = 0;
}

/* === Panel drawing === */

/* Build four vertices about (160, 120) with texture extents scaled by 64. */
void panel_set_rect_vertices(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 cx = 160;
    s32 cy = 120;
    s16 sw = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 sh = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;
    panel->vertices[0].x = cx - x1;
    panel->vertices[0].y = cy - y1;
    panel->vertices[0].u = 0;
    panel->vertices[0].v = sh << 6;
    panel->vertices[1].x = cx - x1;
    panel->vertices[1].y = cy - y0;
    panel->vertices[1].u = 0;
    panel->vertices[1].v = 0;
    panel->vertices[2].x = cx - x0;
    panel->vertices[2].y = cy - y0;
    panel->vertices[2].u = sw << 6;
    panel->vertices[2].v = 0;
    panel->vertices[3].x = cx - x0;
    panel->vertices[3].y = cy - y1;
    panel->vertices[3].u = sw << 6;
    panel->vertices[3].v = sh << 6;
}

#define SCISSOR(bounds) { SYNC(); COMBAT_DRAW_PAIR(0xED000000, bounds); SYNC(); }
#define PANEL_MOTION(p) ((PanelMotion *)(p))
#define PANEL_CLIP(p) (&PANEL_MOTION(p)->clip)
#define SET_EDGE(field, value, limit, bias) { \
    if ((value) < 0) PANEL_CLIP(panel)->field = 0; \
    else if ((value) >= (limit)) PANEL_CLIP(panel)->field = (limit); \
    else PANEL_CLIP(panel)->field = (value) + (bias); \
}

#define FIX(v) ((u32)(s32)((float)(v)*4.0f) & 0xfff)
#define SCISSOR_MIN(v) FIX((v)<0 ? 0 : (v))
#define SCISSOR_MAX(v, limit) FIX((v)==(limit) ? (limit)-1 : (v))
#define PANEL_SCISSOR(scale) { \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xED000000 | (SCISSOR_MIN(PANEL_CLIP(panel)->left*(scale))<<12) | SCISSOR_MIN(PANEL_CLIP(panel)->top*(scale)), \
         (SCISSOR_MAX(PANEL_CLIP(panel)->right*(scale), 320)<<12) | SCISSOR_MAX(PANEL_CLIP(panel)->bottom*(scale), 240)); \
    SYNC(); \
}

/* Load the shared sheet palette and synchronize the draw commands. */
static __inline__ void load_panel_palette(u8 *palette)
{
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    SYNC();
}

/*
 * Draw enabled panels in list order. Flag 0x80 permits drawing, 0x08
 * selects the combine command, 0x02 omits the sheet and 0x01 omits
 * the border. A panel can still draw its content without either layer.
 */
void panel_list_draw(void)
{
    Panel *panel;
    if (!g_panel_list || g_panel_list->fieldD2) {
        return;
    }
    func_0004ef18();
    if (g_high_res_mode) {
        SYNC();
        COMBAT_DRAW_PAIR(0xDC080008, (u32)D_8018FE20);
        SCISSOR(0xA00780);
    }
    panel = g_panel_list->link04;
    COMBAT_DRAW_PAIR(0xDA380007, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x08));
    COMBAT_DRAW_PAIR(0xDA380005, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x48));
    COMBAT_DRAW_PAIR(0xDA380003, (u32)g_panel_list + (PANEL_KSEG0_BASE + 0x88));
    for (; panel; panel = panel->link04) {
        if (!(panel->flags & 0x80)) {
            continue;
        }
        SYNC();
        SYNC();
        COMBAT_DRAW_PAIR(0xE3000A01, 0);
        SYNC();
        COMBAT_DRAW_PAIR(0xD9000000, 0);
        COMBAT_DRAW_PAIR(0xD9FFFFFF, 0x200404);
        COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A4000);
        COMBAT_DRAW_PAIR(0xF2000000, 0);
        if (panel->flags & 8) {
            COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
        } else {
            COMBAT_DRAW_PAIR(0xFC121824, 0xFF33FFFF);
        }
        COMBAT_DRAW_PAIR(0xE3000F00, 0);
        COMBAT_DRAW_PAIR(0xE3000C00, 0x80000);
        COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
        COMBAT_DRAW_PAIR(0xE3001201, 0);
        COMBAT_DRAW_PAIR(0xE3001402, 0xC00);
        SYNC();
        if (!(panel->flags & 2)) {
            load_panel_palette(SHEET->palette);
            COMBAT_DRAW_PAIR(0xD7000002, PANEL_TEXTURE_SCALE);
            func_00051a50(SHEET->image, 64, 64, 0, 0, 6, 6);
            bcopy(panel->vertices, (CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0, 64);
            COMBAT_DRAW_PAIR(0x01004008, (u32)((CombatDrawVertex *)g_active_frame_buffers->slot4 + D_800E79E0));
            COMBAT_DRAW_PAIR(0x06000204, 0x406);
            SYNC();
            D_800E79E0 += 4;
        }
        if (!(panel->flags & 1)) {
            func_00058478(panel->field16, panel->field2C, panel->field30, panel->field34, panel->field38);
        }
        /*
         * Clip callbacks to the panel. Interior edges use a one pixel
         * inset at left and top and two pixels at right and bottom.
         */
        if (PANEL_MOTION(panel)->draw) {
            SET_EDGE(left, panel->field2C, 320, 1);
            SET_EDGE(right, panel->field34, 320, -2);
            SET_EDGE(top, panel->field30, 240, 1);
            SET_EDGE(bottom, panel->field38, 240, -2);
            if (g_high_res_mode) { PANEL_SCISSOR(2); }
            else { PANEL_SCISSOR(1); }
            /* Only a primary callback can be followed by the alternate pass. */
            PANEL_MOTION(panel)->draw(panel, 0);
            if (PANEL_MOTION(panel)->alternate) {
                PANEL_MOTION(panel)->alternate(panel, 1);
            }
            if (g_high_res_mode) { SCISSOR(0xA00780); }
            else { SCISSOR(0x4FC3BC); }
        }
    }
}

/* === Full and partial text rows === */

/*
 * Return the selected row pointer as a signed word. The caller supplies
 * a panel with content and an existing zero based row.
 */
s32 panel_get_text_row_address(u8 *record, s32 row) {
    Panel *panel = (Panel *)record;

    return (s32)panel->content->rows[row];
}

/*
 * Copy exactly 2 * count bytes from row into dst and append a zero.
 * This does not measure the source or stop at a row terminator. The
 * partial row caller uses PanelContent.pad500, whose 0x30 bytes hold
 * at most 23 pairs and a terminator. Check both lengths when setting
 * the reveal threshold.
 */
void panel_copy_text_row_pairs(u8 *record, s32 row, u8 *dst, u8 count) {
    Panel *panel = (Panel *)record;
    u8 *src = panel->content->rows[row];
    s32 i;

    for (i = 0; i < count; i++) {
        *dst++ = *src++;
        *dst++ = *src++;
    }
    *dst = 0;
}

/* === Panel decorations and option controls === */

#define TITLE_POS(q) ((s16)(q) > 0 ? (s16)(q) : 0)
#define TITLE_SAMPLE(q, d) (((s16)(q) * (s16)(d)) >> 7)
#define TITLE_CLIP(q, d) ((s16)(d) < 0 ? \
    (TITLE_SAMPLE(q, d) > 0 ? TITLE_SAMPLE(q, d) : 0) : \
    (TITLE_SAMPLE(q, d) < 0 ? TITLE_SAMPLE(q, d) : 0))
#define TITLE_Q(p, shift) ((s32)((u32)(p) << (shift)))

/* The S test narrows the coordinate to a halfword, while T tests the whole word. */
#define TITLE_RECT(left, top, right, bottom, s, shift, step) { \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
    COMBAT_DRAW_PAIR(0xE4000000 | COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(right, shift)), 12, 12) | \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(bottom, shift)), 0, 12), \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(left, shift)), 12, 12) | \
               COMBAT_DRAW_FIELD(TITLE_POS(TITLE_Q(top, shift)), 0, 12)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
               COMBAT_DRAW_FIELD(((s) << 5) - ((s16)TITLE_Q(left, shift) < 0 ? \
                   TITLE_CLIP(TITLE_Q(left, shift), 1 << (step)) : 0), 16, 16) | \
               COMBAT_DRAW_FIELD(TITLE_Q(top, shift) < 0 ? \
                   -TITLE_CLIP(TITLE_Q(top, shift), 1 << (step)) : 0, 0, 16)); \
    COMBAT_DRAW_PAIR(0xF1000000, COMBAT_DRAW_FIELD(1 << (step), 16, 16) | COMBAT_DRAW_FIELD(1 << (step), 0, 16)); \
    COMBAT_DRAW_PAIR(0xE7000000, 0); \
}

/* Draw a strip from x to x1 starting at y with a height of eight pixels. */
void panel_draw_horizontal_strip(s32 x, s32 y, s32 x1) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    if (g_high_res_mode) {
        step = 9;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    load_panel_palette(SHEET->palette + 0x1A0);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0x1460, 16, 8, 0, 0, 0, 0);
    TITLE_RECT(x, y, x1, y + 8, 0, shift, step);
    COMBAT_DRAW_PAIR(0xE7000000, 0);
}

/* Draw the 16 by 12 selection cursor three pixels to the right of x. */
void panel_draw_selection_cursor(s32 x, s32 y) {
    s32 step = 10;
    s32 shift = (g_high_res_mode ? 3 : 0) | 2;
    if (g_high_res_mode) {
        step = 9;
    }
    COMBAT_DRAW_PAIR(0xE7000000, 0);
    load_panel_palette(SHEET->palette + 0x80);
    COMBAT_DRAW_PAIR(0xE3001001, 0x8000);
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0xAC0, 16, 12, 1, 0, 4, 0);
    TITLE_RECT(x + 3, y, x + 19, y + 12, 16, shift, step);
}

#define MAX_ZERO(x) ((x) > 0 ? (x) : 0)
#define MIN_ZERO(x) ((x) < 0 ? (x) : 0)
#define POS(n) ((u32)MAX_ZERO((s16)((u32)(n) << shift)) & 0xfff)
#define QUARTER(n) ((s32)((u32)(n) << shift))
#define STEP (1 << stepShift)
#define SAMPLE(n) (((s16)QUARTER(n) * (s16)STEP) >> 7)
#define CLIP(n) ((s16)STEP < 0 ? MAX_ZERO(SAMPLE(n)) : MIN_ZERO(SAMPLE(n)))
#define RECT(left,top,right,bottom,s) { \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xE4000000 | (POS(right)<<12) | POS(bottom), (POS(left)<<12) | POS(top)); \
    COMBAT_DRAW_PAIR(0xE1000000, ((u32)((s) - ((s16)QUARTER(left) < 0 ? CLIP(left) : 0))<<16) | \
         (u16)(0 - (QUARTER(top) < 0 ? CLIP(top) : 0))); \
    COMBAT_DRAW_PAIR(0xF1000000, ((u32)(u16)STEP << 16) | (u16)STEP); \
    SYNC(); \
}

/* Draw count ticks and a six pixel marker at zero based index selected. */
void panel_draw_discrete_slider(s32 left, s32 y, s32 right, s32 selected, s32 count)
{
    s32 shift = 2;
    s32 stepShift = 10;
    s32 spacing, index, offset, extent;
    SYNC();
    load_panel_palette(SHEET->palette + 0x1E0);
    COMBAT_DRAW_PAIR(0xE3001001,0x8000);
    g_display_list_cursor->first = 0xD7000002;
    g_display_list_cursor->second = PANEL_TEXTURE_SCALE;
    g_display_list_cursor++;
    func_00051a50(SHEET->image + 0x14A0, 16, 12, 2, 0, 4, 0);
    RECT(left, y + 4, right - 1, y + 9, 12 * 32);
    RECT(right - 2, y + 4, right, y + 9, 9 * 32);
    /*
     * Use at least two values. Integer division splits the available
     * width into count minus one gaps. Each tick starts two pixels
     * to the right of the corresponding marker origin.
     */
    spacing = (right - left - 5) / (count - 1);
    for (index = 0; index < count; index++) {
        offset = index * spacing + 2;
        RECT(left + offset, y + 10, left + offset + 2, y + 15, 7 * 32);
    }
    offset = selected * spacing;
    extent = offset + 6;
    RECT(left + offset, y, left + extent, y + 12, 0);
}

#define LOAD_TILE(address, flags) { \
    COMBAT_DRAW_PAIR(0xFD500000, (u32)(address)); \
    COMBAT_DRAW_PAIR(0xF5500000, 0x07000000 | (flags)); \
    COMBAT_DRAW_PAIR(0xE6000000, 0); \
    COMBAT_DRAW_PAIR(0xF3000000, 0x0701F800); \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xF5400200, (flags)); \
    COMBAT_DRAW_PAIR(0xF2000000, 0x0003C01C); \
}

#define SCALED(pixel) ((s32)((u32)(pixel) << coord_shift))
#define NONNEGATIVE(value) ((value) > 0 ? (value) : 0)
#define NONPOSITIVE(value) ((value) < 0 ? (value) : 0)
#define CLIPPED(pixel) ((u32)NONNEGATIVE((s16)SCALED(pixel)) & 0xFFF)
#define DELTA (1 << step_shift)

/* Clipping advances the texture origin in units of 1/32 texel. */

#define ADJUST(pixel) (((s16)SCALED(pixel) * (s16)DELTA) >> 7)
#define CORRECTION(pixel) ((s16)DELTA < 0 ? NONNEGATIVE(ADJUST(pixel)) : NONPOSITIVE(ADJUST(pixel)))

/* The texture S test uses a signed halfword. The T test uses the full shifted coordinate. */

#define DRAW_RECT(left, top, right, bottom, texture_s) { \
    SYNC(); \
    COMBAT_DRAW_PAIR(0xE4000000 | (CLIPPED(right) << 12) | CLIPPED(bottom), \
         (CLIPPED(left) << 12) | CLIPPED(top)); \
    COMBAT_DRAW_PAIR(0xE1000000, \
         ((u32)((texture_s) - ((s16)SCALED(left) < 0 ? CORRECTION(left) : 0)) << 16) | \
         (u16)(SCALED(top) < 0 ? -CORRECTION(top) : 0)); \
    COMBAT_DRAW_PAIR(0xF1000000, ((u32)(u16)DELTA << 16) | (u16)DELTA); \
    SYNC(); \
}

/* Select a sheet region by panel kind and draw one of two border layouts. */
static void func_00058478(u16 selector, s32 left, s32 top, s32 right, s32 bottom)
{
    u8 *image;
    u8 *palette;
    s32 style;
    s32 step_shift = 10;
    s32 coord_shift = (g_high_res_mode ? 3 : 0) | 2;

    if (g_high_res_mode) {
        step_shift = 9;
    }
    if (selector & 0xFF00) {
        selector &= 0xFF00;
    }
    switch (selector) {
    case 4:
    case 0x100:
    case 0x200:
    case 0x1000:
        image = SHEET->image + 0x900;
        palette = SHEET->palette + 0x40;
        style = 1;
        break;
    case 0x400:
    case 0x800:
        image = SHEET->image + 0xA00;
        palette = SHEET->palette + 0x60;
        style = 2;
        break;
    case 0x2000:
        image = SHEET->image + 0x1360;
        palette = SHEET->palette + 0x160;
        style = 1;
        break;
    case 0x3000:
        image = SHEET->image + 0x1500;
        palette = SHEET->palette + 0x200;
        style = 1;
        break;
    default:
        image = SHEET->image + 0x800;
        palette = SHEET->palette + 0x20;
        style = 1;
        break;
    }

    SYNC();
    COMBAT_DRAW_PAIR(0xE200001C, 0x0F0A7008);
    COMBAT_DRAW_PAIR(0xFCFFFFFF, 0xFFFCF279);
    COMBAT_DRAW_PAIR(0xE3000C00, 0);
    COMBAT_DRAW_PAIR(0xFD100000, (u32)palette);
    COMBAT_DRAW_PAIR(0xE8000000, 0);
    COMBAT_DRAW_PAIR(0xF5000100, 0x07000000);
    COMBAT_DRAW_PAIR(0xE6000000, 0);
    COMBAT_DRAW_PAIR(0xF0000000, 0x0703C000);
    SYNC();

    switch (style) {
    case 1:
        func_00051a50(image, 16, 8, 2, 2, 4, 3);
        DRAW_RECT(left - 4u, top - 4u, right, top + 4u, 256);
        DRAW_RECT(left - 4u, top - 4u, left + 4u, bottom, 256);
        func_00051a50(image + 0x40, 16, 8, 2, 2, 4, 3);
        DRAW_RECT(right - 4u, top - 4u, right + 4u, bottom, 256);
        LOAD_TILE(image + 0xC0, 0x8C240);
        DRAW_RECT(left - 4u, bottom - 4u, right, bottom + 4u, 256);
        LOAD_TILE(image + 0x80, 0x8C240);
        DRAW_RECT(right - 4u, bottom - 4u, right + 4u, bottom + 4u, 256);
        break;
    case 2:
        LOAD_TILE(image, 0xC000);
        DRAW_RECT(left - 4u, top, left + 4u, bottom, 0);
        DRAW_RECT(right - 4u, top, right + 4u, bottom, 256);
        LOAD_TILE(image + 0x40, 0x240);
        DRAW_RECT(left - 4u, bottom - 4u, right, bottom + 4u, 256);
        DRAW_RECT(right - 4u, bottom - 4u, right + 4u, bottom + 4u, 0);
        LOAD_TILE(image + 0x80, 0x240);
        DRAW_RECT(left - 4u, top - 4u, right, top + 4u, 256);
        DRAW_RECT(right - 4u, top - 4u, right + 4u, top + 4u, 0);
        break;
    }
    SYNC();
}

/* === Rectangle interpolation and panel lifetime === */

/*
 * Initialize the motion fields of a panel at state. Supply a nonzero
 * duration at +0x1E. Each edge moves by (target - current) / duration
 * per step. No position or countdown advances in this setup call.
 */
void panel_init_rect_motion(void *state) {
    unsigned char *base = (unsigned char *)state;
    float duration = (float)*(unsigned short *)(base + 0x1E);

    /* Copy the current integer rectangle at +0x2C to float edges at +0x5C. */
    *(float *)(base + 0x5C) = (float)*(int *)(base + 0x2C);
    *(float *)(base + 0x60) = (float)*(int *)(base + 0x30);
    *(float *)(base + 0x64) = (float)*(int *)(base + 0x34);
    *(float *)(base + 0x68) = (float)*(int *)(base + 0x38);
    /* The target starts at +0x3C and the four deltas at +0x6C. */
    *(float *)(base + 0x6C) = (float)(*(int *)(base + 0x3C) - *(int *)(base + 0x2C)) / duration;
    *(float *)(base + 0x70) = (float)(*(int *)(base + 0x40) - *(int *)(base + 0x30)) / duration;
    *(float *)(base + 0x74) = (float)(*(int *)(base + 0x44) - *(int *)(base + 0x34)) / duration;
    *(float *)(base + 0x78) = (float)(*(int *)(base + 0x48) - *(int *)(base + 0x38)) / duration;
}

#define MOTION PANEL_MOTION(panel)

/* Return the increased alpha capped at 255. */
static __inline__ s16 increaseAlpha(s16 level, s16 step)
{
    if (level + step <= 255) {
        return level + step;
    }
    return 255;
}

/* Return the decreased alpha with a floor of zero. */
static __inline__ s16 decreaseAlpha(s16 level, s16 step)
{
    if (level - step >= 0) {
        return level - step;
    }
    return 0;
}

/* Seed the same four float edges and deltas as panel_init_rect_motion. */
static __inline__ void beginMotion(Panel *panel)
{
    float frames = MOTION->move_time;
    MOTION->left = panel->field2C;
    MOTION->top = panel->field30;
    MOTION->right = panel->field34;
    MOTION->bottom = panel->field38;
    MOTION->dx0 = (panel->field3C - panel->field2C) / frames;
    MOTION->dy0 = (panel->field40 - panel->field30) / frames;
    MOTION->dx1 = (panel->field44 - panel->field34) / frames;
    MOTION->dy1 = (panel->field48 - panel->field38) / frames;
}

/* Rebuild the four panel vertices from the current integer edges. */
static __inline__ void updateVertices(Panel *panel, s16 x0, s16 y0, s16 x1, s16 y1) {
    s32 cx = 160;
    s32 cy = 120;
    s16 sw = (x1 - x0 > 0 ? x1 - x0 : x0 - x1) - 1;
    s16 sh = (y1 - y0 > 0 ? y1 - y0 : y0 - y1) - 1;
    panel->vertices[0].x = cx - x1;
    panel->vertices[0].y = cy - y1;
    panel->vertices[0].u = 0;
    panel->vertices[0].v = (u32)(s32)sh << 6;
    panel->vertices[1].x = cx - x1;
    panel->vertices[1].y = cy - y0;
    panel->vertices[1].u = 0;
    panel->vertices[1].v = 0;
    panel->vertices[2].x = cx - x0;
    panel->vertices[2].y = cy - y0;
    panel->vertices[2].u = (u32)(s32)sw << 6;
    panel->vertices[2].v = 0;
    panel->vertices[3].x = cx - x0;
    panel->vertices[3].y = cy - y1;
    panel->vertices[3].u = (u32)(s32)sw << 6;
    panel->vertices[3].v = (u32)(s32)sh << 6;
}

/*
 * Free the content, repair both links and the list head, then decrement
 * the count and release the node. Callers must save the next link first.
 */
static __inline__ void removePanel(Panel *n) {
    Panel *next;
    Panel *prev;
    /* Keep the pointer to release across unlinking the node. */
    Panel *removed = n;
    if (n->content != 0) {
        resource_free(n->content);
    }
    next = n->link04;
    prev = n->link00;
    if (next != 0) {
        next->link00 = prev;
    }
    if (g_panel_list->link04 == n) {
        g_panel_list->link04 = next;
    } else {
        prev->link04 = n->link04;
    }
    g_panel_list->count--;
    if (removed != 0) {
        resource_free(removed);
    }
}

/* === Transition timing and removal === */

/*
 * Advance each panel once, then increment the list tick used by input.
 * A missing or inhibited list skips the tick too. field28 selects the
 * transition and mask 0x8000 in field26 initializes its counters. The
 * switch runs before edge motion, so a newly set move bit applies now.
 */
void func_0005a0f4(void)
{
    Panel *panel, *next;
    if (!g_panel_list || g_panel_list->fieldD2) {
        return;
    }
    panel = g_panel_list->link04;
    while (panel) {
        /* The current node may be unlinked and freed before the next iteration. */
        next = panel->link04;
        switch ((u16)panel->field28) {
        /*
         * 1 moves immediately. Fade the primary alpha in once fewer
         * than four move counts remain, then finish at 255.
         */
        case 1:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 0;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 8;
                panel->field26 |= 1;
            }
            if (MOTION->move_time < 4) {
                if (MOTION->fade_time) {
                    panel->field18 = increaseAlpha(panel->field18, MOTION->alpha_step);
                } else {
                    panel->field18 = 255;
                    panel->field28 = 0;
                }
                MOTION->fade_time--;
            }
            break;

        /*
         * 2 fades out first. At fade count 4, start moving and request
         * removal together. This branch keeps the current move counter.
         */
        case 2:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 255;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 8;
            }
            if (MOTION->fade_time) {
                if (MOTION->fade_time == 4) {
                    panel->field26 |= 0x4001;
                }
                panel->field18 = decreaseAlpha(panel->field18, MOTION->alpha_step);
            } else {
                panel->field18 = 0;
            }
            /* The unsigned fade counter also decrements on the zero path. */
            MOTION->fade_time--;
            break;

        /*
         * 3 lowers primary alpha. At fade count 10, restart movement
         * with a count of 8 and begin raising the alternate alpha.
         */
        case 3:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 255;
                MOTION->second_alpha = 0;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 14;
            }
            if (MOTION->fade_time) {
                if (MOTION->fade_time == 10) {
                    MOTION->move_time = 8;
                    panel->field26 |= 1;
                }
                panel->field18 = decreaseAlpha(panel->field18, MOTION->alpha_step);
                if (MOTION->fade_time <= 10) {
                    MOTION->second_alpha = increaseAlpha(MOTION->second_alpha, MOTION->alpha_step);
                }
            } else {
                /* At zero the alternate becomes the primary draw callback. */
                MOTION->draw = MOTION->alternate;
                MOTION->alternate = 0;
                panel->field18 = 255;
                panel->field28 = 0;
            }
            MOTION->fade_time--;
            break;

        /*
         * 4 moves immediately and raises the secondary alpha once
         * move_time falls below 4. At zero install pending as draw.
         */
        case 4:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 255;
                MOTION->second_alpha = 0;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 8;
                panel->field26 |= 1;
            }
            if (MOTION->move_time < 4) {
                if (MOTION->fade_time) {
                    MOTION->second_alpha = increaseAlpha(MOTION->second_alpha, MOTION->alpha_step);
                } else {
                    MOTION->draw = MOTION->pending;
                    MOTION->alternate = 0;
                    MOTION->pending = 0;
                    panel->field28 = 0;
                }
                MOTION->fade_time--;
            }
            break;

        /*
         * 5 keeps primary alpha at 255, lowers the secondary alpha
         * and starts moving at fade count 10. Drop the alternate at zero.
         */
        case 5:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 255;
                MOTION->second_alpha = 255;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 14;
            }
            if (MOTION->fade_time) {
                if (MOTION->fade_time == 10) {
                    MOTION->move_time = 8;
                    panel->field26 |= 1;
                }
                MOTION->second_alpha = decreaseAlpha(MOTION->second_alpha, MOTION->alpha_step);
            } else {
                MOTION->alternate = 0;
                panel->field28 = 0;
            }
            MOTION->fade_time--;
            break;

        /*
         * 6 starts with only the secondary alpha at 255. Movement
         * begins at count 10 and the primary fade starts later.
         */
        case 6:
            if (panel->field26 & 0x8000) {
                MOTION->move_time = 8;
                beginMotion(panel);
                panel->field18 = 0;
                MOTION->second_alpha = 255;
                MOTION->alpha_step = 32;
                MOTION->fade_time = 14;
            }
            if (MOTION->fade_time) {
                if (MOTION->fade_time == 10) {
                    MOTION->move_time = 8;
                    panel->field26 |= 1;
                }
                MOTION->second_alpha = decreaseAlpha(MOTION->second_alpha, MOTION->alpha_step);
                /*
                 * Only counts 7 through 1 add 32. From zero that reaches
                 * 224 and the completion path does not force 255.
                 */
                if (MOTION->fade_time < 8) {
                    panel->field18 = increaseAlpha(panel->field18, MOTION->alpha_step);
                }
            } else {
                MOTION->alternate = 0;
                panel->field28 = 0;
                panel->field26 &= ~2;
            }
            MOTION->fade_time--;
            break;
        }

        if (panel->field26) {
            /* Move mask 0x01 takes priority over a single refresh (0x04). */
            if (panel->field26 & 1) {
                if (MOTION->move_time) {
                    MOTION->left += MOTION->dx0;
                    MOTION->top += MOTION->dy0;
                    MOTION->right += MOTION->dx1;
                    MOTION->bottom += MOTION->dy1;
                    /* Truncate for display while retaining fractional progress. */
                    panel->field2C = MOTION->left;
                    panel->field30 = MOTION->top;
                    panel->field34 = MOTION->right;
                    panel->field38 = MOTION->bottom;
                } else {
                    /*
                     * A zero count snaps all edges to their targets, clearing
                     * the move bit before the removal test below.
                     */
                    panel->field2C = panel->field3C;
                    panel->field30 = panel->field40;
                    panel->field34 = panel->field44;
                    panel->field38 = panel->field48;
                    panel->field26 &= ~1;
                }
                updateVertices(panel, panel->field2C, panel->field30, panel->field34, panel->field38);
            } else if (panel->field26 & 4) {
                updateVertices(panel, panel->field2C, panel->field30, panel->field34, panel->field38);
                panel->field26 &= ~4;
            }
            /* Consume the initialization bit even if movement has yet to start. */
            if (panel->field26 & 0x8000) {
                panel->field26 &= ~0x8000;
            }
            /*
             * Any nonzero field26 on entry to this block allows a
             * countdown step, even if the move bit was clear.
             */
            if (MOTION->move_time) {
                MOTION->move_time--;
            }
            /*
             * Removal requires exactly 0x4000. Any other remaining bit
             * keeps the node linked for now.
             */
            if (panel->field26 == 0x4000) {
                removePanel(panel);
            }
        }
        panel = next;
    }
    g_panel_list->fieldD0++;
}
