#include "overlays/descriptor_18_script_text.h"
#include "game/sound_loader_calls.h"

extern SoundChannel D_800EB1F0;
extern void func_0003fb94(SoundChannel *, s32);

extern void func_001BA074(u16, u8);
extern void func_00052284(Panel *);

static __inline__ void update_state(ScriptResource *record, s32 result) {
    switch (result) {
    case 2: record->state = 2; break;
    case 3: record->state = 4; break;
    case 4: record->state = 12; break;
    }
}

static __inline__ Panel *selection_panel(u8 id, s16 x, s16 y, u8 mode) {
    s16 x0 = x, y0 = y, x1 = x - 4, y1 = y + 4;
    s16 x2 = x - 60, y2 = y, x3 = x, y3 = y + 40;
    PanelCallback callback;
    u8 flags;
    if (mode) {
        callback = func_001C2CA8;
        flags = 3;
    } else {
        flags = 0;
        callback = func_001BF2E0;
    }
    return func_00051eb0(id | 0x5300, flags, callback, x0, y0, x1, y1, x2, y2, x3, y3);
}

void func_001BFF9C(ScriptResource *record) {
    s32 result;
    u32 line;
    switch (record->state) {
    case 0:
        if (!(record->flags & 2) || !record->panel->field26) record->state = 1;
        break;
    case 1:
        if (record->flags & 2) {
            if (D_8022A4D8 & 0x8000) {
                do { result = func_001BF674(record); } while (!result);
                update_state(record, result);
            } else if (record->delay) record->delay--;
            else if (++record->tick >= record->interval) {
                record->tick = 0;
                update_state(record, func_001BF674(record));
                func_0003fb94(&D_800EB1F0, 26);
            }
        } else {
            do { result = func_001BF674(record); } while (result < 2);
            update_state(record, result);
        }
        break;
    case 2:
    case 4:
        record->state++;
        break;
    case 6:
        if (!record->text[record->cursor]) record->state = 17;
        else {
            record->line = 0;
            record->used = 0;
            for (line = 0; line < 4; line++) record->rows[line] = 0;
            record->state++;
        }
        break;
    case 7:
        record->state = 1;
        break;
    case 12:
        if (!record->panel->field26) {
            record->selection_panel = selection_panel(record->index, record->panel->field34, record->panel->field38 - 8, !(record->flags & 0x20));
            if (record->order) func_001BA074(record->index | 0x5300, record->order + 1);
            record->state++;
        }
        break;
    case 13:
        if (!record->selection_panel->field26) record->state++;
        break;
    case 15:
        record->previous_selection = record->selection;
        D_8022A838 = record->selection;
        func_00052284(record->selection_panel);
        record->state++;
        break;
    case 16:
        if (!panel_find_by_id(record->index | 0x5300)) record->state = 17;
        break;
    case 17:
        if (record->flags & 4) func_00052284(record->panel);
        else panel_destroy(record->panel);
        record->state++;
        break;
    case 18: break;
    }
}
