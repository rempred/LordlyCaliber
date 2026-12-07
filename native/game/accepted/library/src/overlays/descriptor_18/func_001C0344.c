#include "overlays/descriptor_18_script_text.h"
#include "game/sound_loader_calls.h"

extern SoundChannel D_800EB1F0;
extern void func_0003fb94(SoundChannel *, s32);

void func_001C0344(ScriptResource *record) {
    s32 moved;
    if (record->state >= 17 || (record->options & 1) || record->panel->field26) return;
    record->scroll_active = 0;
    switch (record->state) {
    case 8:
        if (!(D_8022A4DE & 0x10)) {
            record->state = 10;
            break;
        }
        moved = 0;
        if (D_8022A4DE & 0x800) {
            if (record->scroll) {
                record->scroll--;
                moved = 1;
            }
        } else if (D_8022A4DE & 0x400) {
            if (record->scroll + record->lines < record->total_lines) {
                record->scroll++;
                moved = 1;
            }
        }
        if (moved) {
            func_0003fb94(&D_800EB1F0, 2);
            func_001BFB2C(record);
            record->repeat = 0;
            record->state++;
        }
        record->scroll_active = 1;
        break;
    case 9:
        if (!(D_8022A4DE & 0x10)) {
            record->state = 10;
            break;
        }
        if (++record->repeat >= 3) record->state--;
        record->scroll_active = 1;
        break;
    case 10:
        if (D_8022A4DE & 0x10) record->state = 8;
        else if (record->scroll + record->lines < record->total_lines) {
            func_0003fb94(&D_800EB1F0, 2);
            record->scroll++;
            func_001BFB2C(record);
            record->state++;
        } else record->state = record->saved_state;
        break;
    case 11:
        record->state--;
        break;
    case 3:
    case 5:
        if (D_8022A4D8 & 0x8000) {
            if (record->state != 5 || !(*(volatile u8 *)&record->flags & 0x80)) record->state = 6;
        } else {
            u8 total = record->total_lines;
            u8 visible = record->lines;
            if (visible < total && !(record->flags & 0x40) && (D_8022A4DE & 0x10)) {
                record->scroll = total - visible;
                record->saved_state = record->state;
                record->state = 8;
            }
        }
        break;
    case 14:
        if (D_8022A4DA & 0x8000) record->state = 15;
        else if (D_8022A4DA & 0x4000) { record->selection = 1; record->state = 15; }
        else if (D_8022A4DA & 0x800) record->selection++;
        else if (D_8022A4DA & 0x400) record->selection--;
        record->selection &= 1;
        break;
    }
}
